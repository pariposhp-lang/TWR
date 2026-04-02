#include "VideoStreamer.hpp"
#include <sstream>
#include <netinet/in.h>
#include <unistd.h>
#include <pthread.h>
#include <cstdio>
#include <cmath>
#include <vector>

namespace {
	float niceStepM(float fullRangeM, int maxLabels = 10) {
		if (fullRangeM <= 0.0f) return 1.0f;
		float raw  = fullRangeM / std::max(1, maxLabels);
		float p10  = std::pow(10.0f, std::floor(std::log10(raw)));
		float base = raw / p10; 
		float nice = (base <= 0.2f) ? 0.2f :
					 (base <= 0.5f) ? 0.5f :
					 (base <= 1.0f) ? 1.0f :
					 (base <= 2.0f) ? 2.0f :
					 (base <= 5.0f) ? 5.0f : 10.0f;
		return nice * p10;
	}
}

VideoStreamer::VideoStreamer(int w, int h, std::string title)
    : width(w), height(h), serverPort(0), serverSock(-1), clientSock(-1), cpuCore(0),
      running(false), displayEnabled(false), streamEnabled(false), hasOverlay(false),
      windowTitle(std::move(title)),
      physDownCm(400.f), physCrossCm(300.f), stepDownCm(50.f), stepCrossCm(10.f)
{
    baseImage    = cv::Mat::zeros(height, width, CV_32FC1);
    overlayImage = cv::Mat::zeros(height, width, CV_32FC1);
}

VideoStreamer::~VideoStreamer() { stop(); }

int VideoStreamer::start(int coreId, int port)
{
    if (running) return EXIT_SUCCESS;
    running = true;
    serverPort = port;
    workerThread = std::thread(&VideoStreamer::mainLoop, this);

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(coreId, &cpuset);
    pthread_setaffinity_np(workerThread.native_handle(), sizeof(cpuset), &cpuset);
    return EXIT_SUCCESS;
}

void VideoStreamer::stop()
{
    if (!running) return;
    running = false;
    if (workerThread.joinable()) workerThread.join();
    closeAllSockets();
}

void VideoStreamer::enableDisplay(bool enable)
{
    displayEnabled = enable;
    if (enable) cv::namedWindow(windowTitle, cv::WINDOW_NORMAL);
    else        cv::destroyAllWindows();
}

void VideoStreamer::enableStreaming(bool enable)
{
    streamEnabled = enable;
    if (enable && serverSock < 0) {
        serverSock = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSock < 0) return;

        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port        = htons(serverPort);

        int reuse = 1;
        setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

        if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            close(serverSock);
            serverSock = -1;
            return;
        }
        listen(serverSock, SOMAXCONN);
    } else if (!enable) {
        closeAllSockets();
    }
}

void VideoStreamer::updateFrame(const float* data)
{
    if (!running) return;
    std::lock_guard<std::mutex> lock(frameMutex);
    memcpy(baseImage.data, data, width * height * sizeof(float));
}

void VideoStreamer::updateOverlayFrame(const float* data)
{
    if (!running) return;
    std::lock_guard<std::mutex> lock(frameMutex);
    memcpy(overlayImage.data, data, width * height * sizeof(float));
    hasOverlay = true;
}

void VideoStreamer::setPhysicalGrid(float down_cm, float cross_cm,
                                    float step_down_cm, float step_cross_cm)
{
    std::lock_guard<std::mutex> lock(frameMutex);
    physDownCm  = down_cm;
    physCrossCm = cross_cm;
    stepDownCm  = step_down_cm;
    stepCrossCm = step_cross_cm;
}

void VideoStreamer::mainLoop()
{
    auto nextTime = std::chrono::steady_clock::now();

    while (running) {
        nextTime += std::chrono::milliseconds(100);

        cv::Mat base32, overlay32;
        bool overlayValid = false;
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            baseImage.copyTo(base32);
            if (hasOverlay) {
                overlayImage.copyTo(overlay32);
                overlayValid = true;
                hasOverlay = false;
            }
        }

        // === base -> color ===
        cv::Mat baseNorm32, base8, frame;
        if (!base32.empty()) {
            cv::normalize(base32, baseNorm32, 0.0, 255.0, cv::NORM_MINMAX, CV_32F);
            baseNorm32.convertTo(base8, CV_8U);
            cv::applyColorMap(base8, frame, cv::COLORMAP_JET);
        } else {
            frame = cv::Mat(height, width, CV_8UC3, cv::Scalar(128, 0, 0));
        }

        // === overlay blend (red) ===
        if (overlayValid && !overlay32.empty()) {
            cv::Mat ovNorm32, ov8, mask;
            cv::normalize(overlay32, ovNorm32, 0.0, 255.0, cv::NORM_MINMAX, CV_32F);
            ovNorm32.convertTo(ov8, CV_8U);
            cv::threshold(ov8, mask, 0, 255, cv::THRESH_BINARY);

            cv::Mat redLayer = cv::Mat::zeros(frame.size(), frame.type());
            std::vector<cv::Mat> ch(3); cv::split(redLayer, ch);
            ch[2] = ov8; ch[0] = cv::Mat::zeros(ov8.size(), CV_8U); ch[1] = ch[0];
            cv::merge(ch, redLayer);

            cv::Mat redMasked; redLayer.copyTo(redMasked, mask);
            cv::Mat blended = frame.clone();
            cv::addWeighted(frame, 0.7, redMasked, 0.3, 0.0, blended);
            blended.copyTo(frame, mask);
        }

        // === Axes + grid on a padded canvas ===
        // Plot area: [L..L+W-1]x[T..T+H-1]; 
        const int L = 80, T = 22, R = 40, B = 64;

        cv::Mat canvas;
        cv::copyMakeBorder(frame, canvas, T, B, L, R, cv::BORDER_CONSTANT, cv::Scalar(0,0,0));

        // snapshot physicals
        float downTotalCM, crossTotalCM, gridDownCM, gridCrossCM;
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            downTotalCM  = std::max(1.f, physDownCm);
            crossTotalCM = std::max(1.f, physCrossCm);
            gridDownCM   = std::max(1.f, stepDownCm);
            gridCrossCM  = std::max(1.f, stepCrossCm);
        }

        const int H = frame.rows; // data area size
        const int W = frame.cols;
        const double pixPerCM_V = static_cast<double>(H) / static_cast<double>(downTotalCM);
        const double pixPerCM_H = static_cast<double>(W) / static_cast<double>(crossTotalCM);

        const cv::Scalar gridColor(60,60,90);
        const cv::Scalar axisColor(170,170,210);

        const int font = cv::FONT_HERSHEY_SIMPLEX;
        const double fontScale = 0.46;
        const int textThickness = 1;

        auto putTextOutlined = [&](cv::Mat& img, const std::string& s, cv::Point p) {
            cv::putText(img, s, p + cv::Point(1,1), font, fontScale, cv::Scalar(0,0,0),
                        textThickness+1, cv::LINE_AA);
            cv::putText(img, s, p,                 font, fontScale, axisColor,
                        textThickness,   cv::LINE_AA);
        };
        auto putTextCenteredBottomEdgeAware = [&](cv::Mat& img, const std::string& s, int cx) {
            int baseline = 0;
            cv::Size sz = cv::getTextSize(s, font, fontScale, textThickness, &baseline);
            int leftLimit  = L + 2;
            int rightLimit = L + W - 2;
            int y = T + H + 26;

            int xLeft  = cx - sz.width/2;
            int xRight = cx + sz.width/2;
            int drawX  = xLeft;
            if (xLeft < leftLimit)        drawX = leftLimit;           // left-align
            else if (xRight > rightLimit) drawX = rightLimit - sz.width; // right-align

            putTextOutlined(img, s, {drawX, y});
        };
        auto putTextRightAligned = [&](cv::Mat& img, const std::string& s, int cy) {
            int baseline = 0;
            cv::Size sz = cv::getTextSize(s, font, fontScale, textThickness, &baseline);
            int x = L - 10 - sz.width;
            int y = T + cy + sz.height/2 - 2;
            putTextOutlined(img, s, {x, y});
        };

        const int insetX = 1, insetY = 1;

        // horizontal grid 
        if (gridDownCM > 0.f) {
            for (double cm = 0.0; cm < static_cast<double>(downTotalCM) - 0.5; cm += static_cast<double>(gridDownCM)) {
                int y = H - static_cast<int>(std::lround(cm * pixPerCM_V));
                if (y <= 0) y = 1; if (y >= H) y = H-1;
                cv::line(canvas, {L, T + y}, {L + W, T + y}, gridColor, 1);
            }
        }
        // vertical grid (cross-range −C/2..+C/2)
        if (gridCrossCM > 0.f) {
            double halfCM = 0.5 * static_cast<double>(crossTotalCM);
            for (double cm = -halfCM; cm < halfCM - 0.5; cm += static_cast<double>(gridCrossCM)) {
                int x = static_cast<int>(std::lround(W/2.0 + cm * pixPerCM_H));
                if (x <= 0) x = 1; if (x >= W) x = W-1;
                cv::line(canvas, {L + x, T}, {L + x, T + H}, gridColor, 1);
            }
        }

        // axis rectangle
        cv::rectangle(canvas, {L, T}, {L + W, T + H}, axisColor, 1);

        // adaptive label spacing (≤ ~10 labels)
        double downM  = static_cast<double>(downTotalCM)  / 100.0;
        double crossM = static_cast<double>(crossTotalCM) / 100.0;
        double lblStepDownM  = niceStepM(static_cast<float>(downM),  10);
        double lblStepCrossM = niceStepM(static_cast<float>(crossM), 10);

        // Y labels (0..downM)
        for (double m = 0.0; m <= downM + 1e-6; m += lblStepDownM) {
            double yF = static_cast<double>(H) - (m * 100.0) * pixPerCM_V;
            // clamp & inset
            int y = static_cast<int>(std::lround(std::max(0.0, std::min(yF, static_cast<double>(H - 1)))));
            if (y <= 0) y = 1;
            if (y >= H) y = H - 2;

            // tick
            cv::line(canvas, {L - 4, T + y}, {L, T + y}, axisColor, 1);

            char buf[32]; std::snprintf(buf, sizeof(buf), "%.1f", m);
            putTextRightAligned(canvas, buf, y);
        }

        // X labels (−cross/2..+cross/2)
        {
            double halfM = 0.5 * crossM;
            for (double m = -halfM; m <= halfM + 1e-6; m += lblStepCrossM) {
                double xF = W/2.0 + (m * 100.0) * pixPerCM_H;
                // clamp & inset
                int x = static_cast<int>(std::lround(std::max(0.0, std::min(xF, static_cast<double>(W - 1)))));
                if (x <= 0) x = 1 + insetX;
                if (x >= W-1) x = (W - 2) - insetX;

                // tick
                cv::line(canvas, {L + x, T + H}, {L + x, T + H + 4}, axisColor, 1);

                char buf[32]; std::snprintf(buf, sizeof(buf), "%.1f", m);
                putTextCenteredBottomEdgeAware(canvas, buf, L + x);
            }
        }

        // units (draw once)
        putTextOutlined(canvas, "m", {12, T + 18});               // Y units
        putTextOutlined(canvas, "m", {L + W + 10, T + H + 28});   // X units

        // show / stream
        if (displayEnabled) { cv::imshow(windowTitle, canvas); cv::waitKey(1); }
        if (streamEnabled)  { sendHttpFrame(canvas); }

        std::this_thread::sleep_until(nextTime);
    }
}

// ========== Networking ==========
void VideoStreamer::sendHttpFrame(const cv::Mat& frame)
{
    if (serverSock < 0) return;

    if (clientSock < 0) {
        sockaddr_in clientAddr{};
        socklen_t len = sizeof(clientAddr);
        clientSock = accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &len);
        if (clientSock < 0) return;

        std::ostringstream header;
        header << "HTTP/1.0 200 OK\r\n"
               << "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
        send(clientSock, header.str().c_str(), header.str().size(), 0);
    }

    std::vector<uchar> buffer;
    cv::imencode(".jpg", frame, buffer);

    std::ostringstream part;
    part << "--frame\r\n"
         << "Content-Type: image/jpeg\r\n"
         << "Content-Length: " << buffer.size() << "\r\n\r\n";

    if (send(clientSock, part.str().c_str(), part.str().size(), 0) <= 0 ||
        send(clientSock, reinterpret_cast<const char*>(buffer.data()), buffer.size(), 0) <= 0) {
        close(clientSock);
        clientSock = -1;
    }
}

void VideoStreamer::closeAllSockets()
{
    if (clientSock >= 0) { close(clientSock); clientSock = -1; }
    if (serverSock >= 0) { close(serverSock); serverSock = -1; }
    cv::destroyAllWindows();
}
