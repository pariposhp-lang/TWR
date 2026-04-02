
#ifdef STANDALONE
#include "VideoStreamer_API.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <time.h>
#include <math.h>

#define WIDTH 400
#define HEIGHT 300

int kbhit(void) {
    struct termios oldt, newt;
    int ch;
    int oldf;

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);

    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }

    return 0;
}

int main() {
    StreamerHandle streamer = vs_create(WIDTH, HEIGHT);
    vs_start(streamer, 4, 8080);

    float* baseData = (float*)malloc(WIDTH * HEIGHT * sizeof(float));
    float* overlayData = (float*)malloc(WIDTH * HEIGHT * sizeof(float));
    int frameCount = 0;

    printf("Press d to toggle display, s to toggle stream, q to quit\n");

    while (1) {

        // Fill baseData with a moving gradient
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                baseData[y * WIDTH + x] = sinf((x + frameCount) * 0.1f) * 0.5f + 0.5f;
            }
        }

        // Update overlay every 50 frames
        // if (frameCount % 50 == 0) 
        {
            float cx = WIDTH / 2.0f;
            float cy = HEIGHT / 2.0f;
            float radius = 100.0f;
            for (int y = 0; y < HEIGHT; ++y) {
                for (int x = 0; x < WIDTH; ++x) {
                    float dx = x - cx;
                    float dy = y - cy;
                    float dist = sqrt(dx*dx + dy*dy);
                    overlayData[y * WIDTH + x] = (dist < radius) ? 1.0f : 0.0f;
                }
            }
            vs_update_overlay_frame(streamer, overlayData);
        }
        vs_update_frame(streamer, baseData);

        if (kbhit()) {
            char c = getchar();
            if (c == 'q') break;
            else if (c == 'd') {
                static int disp = 0;
                disp = !disp;
                vs_enable_display(streamer, disp);
                printf("Display: %s\n", disp ? "ON" : "OFF");
            } else if (c == 's') {
                static int stream = 0;
                stream = !stream;
                vs_enable_streaming(streamer, stream);
                printf("Streaming: %s\n", stream ? "ON" : "OFF");
            }
        }

        frameCount++;
        usleep(100000); // 10 fps
    }

    vs_stop(streamer);
    vs_destroy(streamer);
    free(baseData);
    free(overlayData);
    return 0;
}

#endif