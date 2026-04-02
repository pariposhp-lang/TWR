#ifndef VIDEOSTREAMER_H
#define VIDEOSTREAMER_H

#pragma once

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <thread>
#include <mutex>
#include <atomic>

#include <vector>
#include <string>

class VideoStreamer {
public:
    VideoStreamer(int w, int h, std::string title);
    ~VideoStreamer();

    int start(int coreId, int port);
    void stop();

    void enableDisplay(bool enable);
    void enableStreaming(bool enable);

    void updateFrame(const float* data);
    void updateOverlayFrame(const float* data);

    void setPhysicalGrid(float down_cm, float cross_cm,
                         float step_down_cm, float step_cross_cm);

private:
    void mainLoop();
    void sendHttpFrame(const cv::Mat& frame);
    void closeAllSockets();

    int width, height;
    int serverPort;
    int serverSock, clientSock;
    int cpuCore;
    bool running;
    bool displayEnabled;
    bool streamEnabled;
    bool hasOverlay;

    std::string windowTitle;
    std::thread workerThread;
    std::mutex frameMutex;

    cv::Mat baseImage;
    cv::Mat overlayImage;

    // NEW: physical grid parameters
    float physDownCm, physCrossCm;
    float stepDownCm, stepCrossCm;
};

#endif // VIDEOSTREAMER_H
