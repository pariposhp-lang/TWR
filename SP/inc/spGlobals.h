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

/**
 *  \file  spGlobal.h
 * 	\brief Variables(extern variables, pointers, Status flags) that need to be shared 
 *  across multiple SP source files 
 *  Created on: 11-Jul-2025
 *  \author Sindhu & lokesh
 */
 
#ifndef SPGLOBAL_H_
#define SPGLOBAL_H_

#ifdef __cplusplus
 extern "C" {
#endif

/*=====================
 * includes
 *=====================*/
#include <pthread.h>
#include <semaphore.h>
#include <cufft.h>
#include <stdint.h> 

#include "spDefines.h"
#include "VideoStreamer_API.h"

#include "spTypedef.h"
#include <mainExtern.h> // FOR RadarMode & RadarRange



/*=====================
 * Structures
 *=====================*/
 
// 1. SharedImageBuffer : It is used by Core 1 & Core 4 for ping-pong buffer exchange.

typedef struct {
    float *ping_image;
    float *pong_image;
    int current_index;
    pthread_mutex_t lock;
    sem_t sem_image_ready;
    RadarMode mode;
} SharedImageBuffer;

// 2. SharedDataBuffer : It is used by Core 5 to write IQ and Core 4 to read it.
typedef struct {
    //float *input_IQ_buffer_real;   
    //float *input_IQ_buffer_imag; 
	float2 *input_IQ_buffer;
    pthread_mutex_t lock;
    sem_t sem_data_ready;
} SharedDataBuffer;

// ****SHARED BUFFERS :
extern SharedImageBuffer render_buffer;
extern SharedDataBuffer shared_rx_buffer;

/*=====================
 * Extern Pointers
 *=====================*/
extern float2 *d_IQRecvData;
/**< Received IQ data stored on device memory for kernel input*/

/*============ Pointers used in Actual Image Generation :============*/
extern Complex* d_BP_IQ_Data;         
/**< Backprojection complex output	*/
extern float* d_BP_MagData; 
/**< Magnitude output of Backprojection complex output	*/      
extern float* d_Thresholded_Image;    
/**< Output of Global Thresholding & sub-sequentially of in-place Moving average	*/ 

/*============ Pointers used in Background Subtraction :============*/
// BS buffers (device)
extern float   *d_bs_ring;     
extern float   *d_bs_sum;      
extern float   *d_bs_sumsq;    
extern uint8_t *d_bs_mask;     

// Host control
extern int h_bs_head;     // 0..SP_BS_FRAME_CNT-1
extern int h_bs_frames;   // number of frames seen, clamp to SP_BS_FRAME_CNT
extern int h_bs_enabled;  // 0/1

/*============ Pointers used in Doppler Mode :============*/
extern float *d_input_mag_frames;
/**< extracted NUM_PATCH_FRAMES of moving average output for patch extraction input */

extern cufftComplex* d_Doppler_Frame_Buffer;
/**< Complex Back projection outputs as input to Doppler FFT */

extern uint8_t* d_patch_mask;
extern cufftComplex* d_pixel_series;
extern float* d_magnitude_output; 
extern int *d_valid_lin;
extern cufftComplex *d_doppler_output;
/**< Doppler FFT Complex output data */

extern int *d_pixel_count;

extern float *d_scr_resp, *d_scr_heart;
extern float *d_peak_resp, *d_peak_heart;
extern int   *d_bin_resp,  *d_bin_heart;
extern float *d_xy_human;
extern float *d_row_reduce;   /* optional */
extern float *d_win;          /* Hann window (NUM_DOPPLER_FRAMES) */

extern float *h_DR_flag_mask; /* Doppler Output Flag Mask */
// **** Pointer used for data Display :
extern float *Image_data; // for future use
/**< Float pointer for final image used by core 1 (Display)*/

/*============ For VS :============*/
 
extern StreamerHandle hBP;
extern StreamerHandle hActual;
extern StreamerHandle hMode;



/*=====================
 * Configuration variables - for target synthesis
 *=====================*/
 
extern float SP_TARGET_RANGES[MAX_TARGETS];
extern float SP_TARGET_ANGLES[MAX_TARGETS];
extern float SP_TARGET_ELE_ANGLES[MAX_TARGETS];
extern int SP_NUM_TARGETS;
extern volatile int SP_TERMINATE_FLAG; // Set 1 to stop SP Code

// from spGlobal of lokesh files
extern const AntennaPosition antennaConfig;
extern const RangeModeData rangeModes[TWR_RANGE_MODES]; 
// semaphores :
extern sem_t sem_start_Rx;
extern sem_t sem_Rx_next;
// Global variables initialization :
uint16_t init_globals(void);
extern void destroy_streamers(void);

void destroy_globals(void);
#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */


#endif /* SPGLOBAL_H_ */
