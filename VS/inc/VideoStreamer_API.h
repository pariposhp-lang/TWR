#ifndef VIDEOSTREAMER_API_H
#define VIDEOSTREAMER_API_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void* StreamerHandle;

StreamerHandle vs_create(int width, int height, const char* title);
int vs_start(StreamerHandle handle, int coreId, int port);
void vs_stop(StreamerHandle handle);
void vs_enable_display(StreamerHandle handle, int enable);
void vs_enable_streaming(StreamerHandle handle, int enable);
void vs_update_frame(StreamerHandle handle, const float* frame_data);
void vs_update_overlay_frame(StreamerHandle handle, const float* frame_data);
void vs_destroy(StreamerHandle handle);

// NEW : 22/09/2025
void vs_set_physical_grid_cm(StreamerHandle h,
                             float down_cm_total,  float cross_cm_total,
                             float step_down_cm,   float step_cross_cm);
							 
#ifdef __cplusplus
}
#endif

#endif // VIDEOSTREAMER_API_H
