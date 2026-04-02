#include "VideoStreamer_API.h"
#include "VideoStreamer.hpp"
#include <cstring>

extern "C" {

StreamerHandle vs_create(int height, int width, const char* title) {
    return new VideoStreamer(width, height, title ? title : "RADAR");
}

int vs_start(StreamerHandle handle, int coreId, int port) {
    if (handle) {
        return static_cast<VideoStreamer*>(handle)->start(coreId, port);
    }
    return EXIT_FAILURE;
}

void vs_stop(StreamerHandle handle) {
    if (handle) {
        static_cast<VideoStreamer*>(handle)->stop();
    }
}

void vs_enable_display(StreamerHandle handle, int enable) {
    if (handle) {
        static_cast<VideoStreamer*>(handle)->enableDisplay(enable != 0);
    }
}

void vs_enable_streaming(StreamerHandle handle, int enable) {
    if (handle) {
        static_cast<VideoStreamer*>(handle)->enableStreaming(enable != 0);
    }
}

void vs_update_frame(StreamerHandle handle, const float* frame_data) {
    if (handle && frame_data) {
        static_cast<VideoStreamer*>(handle)->updateFrame(frame_data);
    }
}

void vs_update_overlay_frame(StreamerHandle handle, const float* frame_data) {
    if (handle && frame_data) {
        static_cast<VideoStreamer*>(handle)->updateOverlayFrame(frame_data);
    }
}

void vs_destroy(StreamerHandle handle) {
    if (handle) {
        delete static_cast<VideoStreamer*>(handle);
    }
}

// NEW: set grid parameters from MAIN_API
void vs_set_physical_grid_cm(StreamerHandle handle,
                             float down_cm, float cross_cm,
                             float step_down_cm, float step_cross_cm) {
    auto* h = reinterpret_cast<VideoStreamer*>(handle);
    if (h) h->setPhysicalGrid(down_cm, cross_cm, step_down_cm, step_cross_cm);
}

} // extern "C"
