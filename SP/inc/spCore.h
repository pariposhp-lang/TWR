#ifndef SP_CORE_H
#define SP_CORE_H
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "mainExtern.h"   /* for RadarMode, RadarRange, and extern gu32RCPOpStatus */
#include "VideoStreamer_API.h" 

/* =========================
 * Public APIs from spCore.c
 * ========================= */
void stream_current_view(StreamerHandle hStream);
/**
 * @brief Runs per-frame magnitude, thresholding, and moving-average filter.
 * @return SP_SUCCESS on success, or an SP_ERR_* code.
 */
uint16_t Actual_img_gen(void);

/**
 * @brief Dispatches processing for the given mode (NORMAL/TRACKING/DOPPLER/STANDBY).
 * @param mode Radar operating mode.
 * @return SP_SUCCESS on success, or an SP_ERR_* code.
 */
uint16_t process_mode(RadarMode mode);

/**
 * @brief Hands the produced image buffer to the display/render pathway.
 * @param image_data Device (or host) pointer to image data to render.
 * @param mode       Mode the image corresponds to (for routing/overlays).
 */
void send_to_display(float *image_data, RadarMode mode);

/**
 * @brief Signal Processing core thread entry (Core 4).
 *        Waits for semaphores, runs SP APIs, and notifies display.
 */
void *spCore_Task(void *arg);


/* Output of global thresholding*/
extern float d_thresh_out;



#ifdef __cplusplus
} // extern "C"
#endif

#endif /* SP_CORE_H */
