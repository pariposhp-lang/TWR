/*****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|                Copyright 2025 Mistral Solutions Pvt Ltd.               |**
**|                          ALL RIGHTS RESERVED.                          |**
**|                                                                        |**
**| This software is protected by copyright law, international agreement   |**
**| and other intellectual property rights. This software may be used only |**
**| in accordance with the terms of such license and with the inclusion of |**
**| the above copyright notice.                                            |**
**|                                                                        |**
**| This software or any other copies thereof are not be provided or       |**
**| otherwise made available to any other person. No title to and/or       |**
**| ownership of the software is hereby transferred.                       |**
**|                                                                        |**
**+------------------------------------------------------------------------+**
*****************************************************************************/

/*
Notes :

	Allocate memory required for signal processing operation

	Waits for semaphores, runs appropriate mode specific API calls

	Uses pthread_mutex to fetch config updates atomically

	Uses send_to_display() to pass data to GUI (Core 1)

	NORMAL mode: get data from core5 (SP_API_COMPUTE_MAGNITUDE → SP_API_GLOBAL_THRESHOLDING → SP_API_MOV_AVG_FILTER), then copies the Moving avg images to host buffers and forwards them to the display path.
	DOPPLER mode: keeps a doppler_frame_id, pushes each frame’s thresholded magnitude and complex BP IQ into Doppler ring buffers, and when NUM_DOPPLER_FRAMES is reached, runs run_doppler_api().

	spCore consumes input frames by waiting on shared_rx_buffer.sem_data_ready, then posts sem_Rx_next after finishing a frame.
 */

#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>

#include "spCore.h"
#include "mainError.h"
#include "mainDebugMsg.h"
#include "rcpError.h"
#include "mainExtern.h" // added for radar config

#include "spAPI.h"
#include "DR_API.h"
#include "spGlobals.h"
#include "spDefines.h"
#include "spTypedef.h"
#include "spError.h"
// #include "core1_processor.h"
#include "core5_processor.h"

#include "VideoStreamer_API.h"
#include <cuda_runtime.h>
#include "dataLog.h"

// #define SP_DEBUG_VERBOSE
// #define MAIN_DBG_STATUS_PRINT
#define save_interim_outputs
/*
 *====================
 * Global variables
 *====================
 */
float d_thresh_out = 0.0f;
float *d_input_mag_frames = NULL;
uint16_t gu32RCPOpStatus = 0; // in mainExtern.h
static int doppler_frame_id = 0;

// Declare g_h_actual_debug for debugging purpose in MAIN_API_NEW.c
float g_h_actual_debug[SP_GRID_SIZE]; // to store actual image for debugging in MAIN

#define CHECK_SP_API_STATUS(Status, msg, err_code)         \
	if ((Status) != SP_SUCCESS)                            \
	{                                                      \
		MAIN_PRINT_DBG_MSG(msg " failed: 0x%x\n", Status); \
		return err_code;                                   \
	}
#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif
/*
 *=========================
 * Function implementations
 *=========================
 */

uint16_t Actual_img_gen()
{

	CHECK_SP_API_STATUS(SP_API_COMPUTE_MAGNITUDE(), "Back Projection Magnitude", SP_ERR_BACKPROJECTION_FAILED);
#ifdef save_interim_outputs
	static const size_t bpMagDataSize = SP_GRID_SIZE * sizeof(float);
	float *h_bp = (float *)malloc(bpMagDataSize);
	cudaMemcpy(h_bp, d_BP_MagData, bpMagDataSize, cudaMemcpyDeviceToHost);
	vs_update_frame(hBP, h_bp);
	saveImage("/home/orin/codes/SAR2D/RC_Ver2f/test/BP_Img", h_bp, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, 1);
	free(h_bp);
#endif

	CHECK_SP_API_STATUS(SP_API_GLOBAL_THRESHOLDING(&d_thresh_out), "Global Thresholding", SP_ERR_THRESHOLDING_FAILED);

	CHECK_SP_API_STATUS(SP_API_MOV_AVG_FILTER(), "Moving Average", SP_ERR_MOV_AVG_FAILED);

	return SP_SUCCESS;
}

/* wait_sem_or_terminate : Wait on a semaphore but wake periodically to check SP_TERMINATE_FLAG.
   Returns 0 on semaphore acquired,
	  1 if terminate requested,
	 -1 on other error (prints perror).
*/

static int wait_sem_or_terminate(sem_t *sem, volatile int *term_flag, int timeout_ms)
{
	while (1)
	{
		if (*term_flag)
			return 1;

		struct timespec ts;
		if (clock_gettime(CLOCK_REALTIME, &ts) != 0)
		{
			perror("clock_gettime");
			return -1;
		}
		long nsec = ts.tv_nsec + (long)timeout_ms * 1000000L;
		ts.tv_sec += nsec / 1000000000L;
		ts.tv_nsec = nsec % 1000000000L;

		if (sem_timedwait(sem, &ts) == 0)
			return 0;
		if (errno == ETIMEDOUT || errno == EINTR)
		{
			// loop again so we can re-check *term_flag
			continue;
		}
		perror("sem_timedwait");
		return -1;
	}
}

// Mode-specific API calls :
uint16_t process_mode(RadarMode mode)
{
	uint16_t Status = SP_SUCCESS;
	switch (mode)
	{
	case MODE_NORMAL:
		Status = Actual_img_gen();
		if (Status != SP_SUCCESS)
			return Status;

#ifdef save_interim_outputs
		float *h_actual = (float *)malloc(SP_GRID_SIZE * sizeof(float));
		cudaMemcpy(h_actual, d_Thresholded_Image, SP_GRID_SIZE * sizeof(float), cudaMemcpyDeviceToHost);
		vs_update_frame(hActual, h_actual);

		// print h_actual
		// for (int i = 0; i < 10; i++)
		// {
		// 	printf("h_actual[%d]: %f\n", i, h_actual[i]);
		// }

		// Save h_actual in a global variable for MAIN_API_NEW.c debugging purpose
		memcpy(g_h_actual_debug, h_actual, SP_GRID_SIZE * sizeof(float));
cudaMemcpy(g_h_actual_debug, d_Thresholded_Image, SP_GRID_SIZE * sizeof(float), cudaMemcpyDeviceToHost);
		

		saveImage("/home/orin/codes/SAR2D/RC_Ver2f/test/Moving_avg_Img", h_actual, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, 1);
		free(h_actual);
#endif

		Status = Normal_API(); // BACKGROUND SUBTRACTION, GLOBAL & MOVING AVG
		if (Status != SP_SUCCESS)
			return Status;
		MAIN_PRINT_DBG_MSG("Normal Mode - SUCCESS \n ");

#ifdef save_interim_outputs
		uint8_t *h_mask_u8 = (uint8_t *)malloc(SP_GRID_SIZE * sizeof(uint8_t));
		float *h_mask_f = (float *)malloc(SP_GRID_SIZE * sizeof(float));
		cudaMemcpy(h_mask_u8, d_bs_mask, SP_GRID_SIZE * sizeof(uint8_t), cudaMemcpyDeviceToHost);
		for (size_t i = 0; i < SP_GRID_SIZE; ++i)
			h_mask_f[i] = h_mask_u8[i] ? 1.0f : 0.0f;
		vs_update_frame(hMode, h_mask_f);

		// Save h_actual in a global variable for MAIN_API_NEW.c debugging purpose
		memcpy(g_h_actual_debug, h_mask_f, SP_GRID_SIZE * sizeof(float));

		free(h_mask_u8);
		free(h_mask_f);
#endif

		return Status;

	case MODE_TRACKING:
		// Tracking_API(); // NOT YET DONE.. FIRST CALL NORMAL_MODE_API THEN TGT_LABEL TO REST OF TRACK LOOP
		MAIN_PRINT_DBG_MSG("[SP] Tracking mode logic\n");
		/*#ifdef save_interim_outputs
				vs_update_frame(hMode, Track_output);
			#endif*/
		return Status;

	case MODE_DOPPLER:
		Status = Actual_img_gen();
		if (Status != SP_SUCCESS)
			return Status;

#ifdef save_interim_outputs
		float *h_actual_DR = (float *)malloc(SP_GRID_SIZE * sizeof(float));
		cudaMemcpy(h_actual_DR, d_Thresholded_Image, SP_GRID_SIZE * sizeof(float), cudaMemcpyDeviceToHost);
		vs_update_frame(hActual, h_actual_DR);
		saveImage("/home/orin/codes/SAR2D/RC_Ver2f/test/Moving_avg_Img", h_actual_DR, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, 1);
		free(h_actual_DR);
#endif

		MAIN_PRINT_DBG_MSG("Received frame %d from Core5\n", doppler_frame_id);
		// NUM_PATCH_FRAMES is for pixel extraction
		if (doppler_frame_id < NUM_PATCH_FRAMES)
		{
			// printf("Receiving NUM_Patch_Frames");
			if (Actual_img_gen() != SP_SUCCESS)
				return SP_FAILURE;

			cudaMemcpy(d_input_mag_frames + doppler_frame_id * SP_GRID_SIZE, d_Thresholded_Image, SP_GRID_SIZE * sizeof(float), cudaMemcpyDeviceToDevice);

			cudaCheckErrors("cudaMemcpy for d_input_mag_frames", SP_ERR_DOPPLER_COPY);
		}

		// Store d_BP_IQ_Data into d_Doppler_Frame_Buffer
		cudaMemcpy(d_Doppler_Frame_Buffer + doppler_frame_id * SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y, d_BP_IQ_Data, SP_GRID_SIZE * sizeof(cufftComplex), cudaMemcpyDeviceToDevice);

		cudaCheckErrors("cudaMemcpy for d_Doppler_Frame_Buffer", SP_ERR_DOPPLER_COPY);

		doppler_frame_id++;

		if (doppler_frame_id >= NUM_DOPPLER_FRAMES)
		{
			// printf("NUM_DOPPLER_FRAMES received & entered doppler loop ");
			doppler_frame_id = 0;
			int valid_pixel_cnt = 0;
			Status = run_doppler_api(&valid_pixel_cnt);
			if (Status != SP_SUCCESS)
			{
				printf("[SP] Doppler API failed: error %d\n", Status);
				MAIN_PRINT_DBG_MSG("[SP] Doppler API failed \n");
				return Status;
			}
			MAIN_PRINT_DBG_MSG("[SP] Doppler Processing Completed \n");
			// printf("Done doppler loop ");

			// Save h_actual in a global variable for MAIN_API_NEW.c debugging purpose
			memcpy(g_h_actual_debug, h_DR_flag_mask, SP_GRID_SIZE * sizeof(float));

#ifdef save_interim_outputs
			vs_update_frame(hMode, h_DR_flag_mask);
#endif
		}
		return Status;

	case MODE_STANDBY:
		MAIN_PRINT_DBG_MSG("Standby Mode \n");
		return SP_SUCCESS;

	default:
		return SP_ERR_INVALID_MODE;
	}
}

/* UNCOMMENT LATER
void send_to_display(float *image_data, RadarMode mode) {// NEED TO MODIFY
	//pointer sharing logic
	if (mode == MODE_DOPPLER) {
	//render_overlay_and_display(image_data, mode); // pass pointer directly
	}
	else if (mode == MODE_NORMAL) {
	// pass doppler mode output data pointer which is on device to core 1
	}
	else if (mode == MODE_TRACKING) {
	// pass tracker mode output data pointer which is on device to core 1
	}
}
 */
// MainCore loop
void *spCore_Task(void *arg)
{
	(void)arg;
	int Status = SP_SUCCESS;
	static int standby_logged = 0; // to ensure STANDBY_MODE message is printed only once

	RadarMode current_mode = config.mode;
	RadarRange current_range = config.range;
	RadarMode prev_mode = config.mode;

	while (!SP_TERMINATE_FLAG)
	{

		pthread_mutex_lock(&config_mutex);
		if (config.updated)
		{
			current_mode = config.mode;
			current_range = config.range;
			config.updated = 0; // CLEARING ONCE UPDATED
			printf("[SP] Mode Updated from HMI : Mode = %d, Range = %d\n", current_mode, current_range);
		}
		pthread_mutex_unlock(&config_mutex);

		if (current_mode != prev_mode && current_mode == MODE_DOPPLER)
		{
			doppler_frame_id = 0; // reset when entering doppler newly
		}
		prev_mode = current_mode;
		// Run SP only if standby is not selected
		if (current_mode != MODE_STANDBY)
		{
			standby_logged = 0;

			if (SP_TERMINATE_FLAG)
			{
				return NULL;
			}

			// Fetch input buffer from Core5
			/* while (sem_wait(&shared_rx_buffer.sem_data_ready) == -1) {
				if (errno == EINTR) {
					if (SP_TERMINATE_FLAG) break;
					continue;
				}
				break;
			}
			if (SP_TERMINATE_FLAG) break; */
			// sem_wait(&shared_rx_buffer.sem_data_ready);
			int wr = wait_sem_or_terminate(&shared_rx_buffer.sem_data_ready,
										   &SP_TERMINATE_FLAG, 200);
			if (wr != 0)
				break; // terminate or error

#ifdef IQ_DATA_DEBUG
			{
				// printing mid freq, 1st Tx & 7 Rx data to console
				const int NRX = antennaConfig.numRx;
				const int tx = 0, k = SP_FREQ_STEP_COUNT / 2;
				size_t plane = (size_t)NRX * SP_FREQ_STEP_COUNT;
				// Copy only tx=0 plane (first plane) from d_IQRecvData (float2 array)
				float *tmp = (float *)malloc(plane * 2 * sizeof(float));
				cudaMemcpy(tmp, d_IQRecvData, plane * 2 * sizeof(float), cudaMemcpyDeviceToHost);
				for (int rx = 0; rx < NRX; ++rx)
				{
					size_t idx = ((size_t)tx * NRX + rx) * SP_FREQ_STEP_COUNT + k;
					float re = tmp[2 * idx + 0], im = tmp[2 * idx + 1];
					printf("[spCore/IQ] tx=%d rx=%d k=%d re=% .6g im=% .6g |mag|=% .6g\n",
						   tx, rx, k, re, im, hypotf(re, im));
				}
				free(tmp);
			}
#endif

			Status = SP_API_FASTBACKPROJ(current_range, 2000);
			// Status = SP_API_BACKPROJ(current_range);

			if (Status != SP_SUCCESS)
			{
				MAIN_PRINT_DBG_MSG("BackProjection failed: 0x%x\n", Status);
				// gu32RCPOpStatus |= RCP_MAIN_OPSTATUS_SP_ERR;
				break;
			}

			/*// saving Complex BP output to csv :
			#ifdef save_interim_outputs
				FILE* fp = fopen("/home/orin/codes/SAR2D/RC_Ver2f/test/DR/BP_mag.csv", "w");
				Complex *h_BP_IQ_Data = (Complex *)malloc(SP_GRID_SIZE * sizeof(Complex));
				for (int x=0; x<SP_GRID_PIXELS_X; ++x) {
					for (int y=0; y<SP_GRID_PIXELS_Y; ++y) {
						cudaMemcpy(h_BP_IQ_Data, d_BP_IQ_Data, SP_GRID_SIZE * sizeof(Complex), cudaMemcpyDeviceToHost);
						float I = h_BP_IQ_Data[(size_t)x*SP_GRID_PIXELS_Y + y].x, Q = h_BP_IQ_Data[(size_t)x*SP_GRID_PIXELS_Y + y].y;
						float mag = sqrtf(I*I + Q*Q);
						//float ph  = atan2f(Q, I);
						fprintf(fp, "%.6g\n", mag);
					}
					fputc('\n', fp);
				}
				free(h_BP_IQ_Data);
				fclose(fp);
			#endif*/
			Status = process_mode(current_mode);
			if (Status != SP_SUCCESS)
			{
				MAIN_PRINT_DBG_MSG("Processing failed for mode %d\n", current_mode);
				// gu32RCPOpStatus |= RCP_MAIN_OPSTATUS_SP_ERR;
				return NULL;
			}
			// if (current_mode != MODE_DOPPLER || render_buffer.current_index >= 128) {
			// send_to_display(Image_data, current_mode);
			// sem_post(&render_buffer.sem_image_ready);
			//}

			// ******************* GET NEXT FRAME ************************//
			sem_post(&sem_Rx_next); // My Comment : LATER decide whether GUI delay in rendering needs to be considered before receiving next fram or not.. It all depends on whether rendering/display time is negligible compared to frame interval or significant enough to cause timing issues with PCIe reception. So Profile the rendering delay using clock_gettime() or gettimeofday(). If it's too long or variable, move sem_post(&sem_Rx_next) into render_overlay_and_display()
		}
		else
		{
			if (!standby_logged)
			{
				printf("[SP] Entered Standby... sleeping to save power\n\n");
				standby_logged = 1;
			}
			usleep(100000);
			continue;
		}
	}
	return NULL;
}
