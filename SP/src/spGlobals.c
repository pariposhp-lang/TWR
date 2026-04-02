/*****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|             Copyright 2025 Mistral Solutions Pvt Ltd.                  |**
**|                       ALL RIGHTS RESERVED.                             |**
**|                                                                        |**
**| This software is protected by copyright law, international 	agreement  |**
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
 * \file    spGlobal.h
 *
 * \brief   SP module global variables.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a,27 June,2025,lb  Created
 * modified by Sindhuja on 22/07/2025
 */
/* Notes by PS: 
Centralized place to define shared buffers, config, and semaphores.
This is to avoid redundant declarations and maintain global access across files in a modular design.
 */
 
/*
 *====================
 * Includes
 *====================
 */
#include "math.h"
#include "stdlib.h"
#include <sys/mman.h>
#include <semaphore.h>
#include <string.h>
#include <cufft.h>
#include <stdint.h> 

#include "spGlobals.h"
#include "spDefines.h"
#include "spTypedef.h"
#include "spError.h" // for extern structures & semaphores
#include "mainExtern.h" 
#include "rcpError.h"
#include "VideoStreamer_API.h"

#include "mainDebugMsg.h"
#define MAIN_DBG_STATUS_PRINT

float2 *d_IQRecvData = NULL;

Complex* d_BP_IQ_Data = NULL;
float* d_BP_MagData = NULL; 
float* d_Thresholded_Image = NULL; // Global threshold output

cufftComplex* d_Doppler_Frame_Buffer = NULL;
cufftComplex *d_doppler_output = NULL;

float   *d_bs_ring   = NULL;
float   *d_bs_sum    = NULL;
float   *d_bs_sumsq  = NULL;
uint8_t *d_bs_mask   = NULL;

int h_bs_head    = 0;
int h_bs_frames  = 0;
int h_bs_enabled = 0;

StreamerHandle hBP = NULL;
StreamerHandle hActual = NULL;
StreamerHandle hMode = NULL;

RadarConfig config = {MODE_STANDBY, RANGE_8M, 1}; // initialized default values globally. It ensures that Core 4 reads initial mode/range once at startup (even if unchanged)

float SP_TARGET_RANGES[MAX_TARGETS] = {0};
float SP_TARGET_ANGLES[MAX_TARGETS] = {0};
float SP_TARGET_ELE_ANGLES[MAX_TARGETS] = {0};
int SP_NUM_TARGETS = 2; // Default Value

sem_t sem_start_Rx;
sem_t sem_Rx_next;
volatile int SP_TERMINATE_FLAG = 0; // Set by MAIN_RC to 1 for terminating the SP Loop

SharedImageBuffer render_buffer;
SharedDataBuffer shared_rx_buffer ;

pthread_mutex_t config_mutex = PTHREAD_MUTEX_INITIALIZER;

#define SP_MODE_0_RESOLUTION_X     (SP_MODE_0_RANGE_CM/SP_GRID_PIXELS_X)
#define SP_MODE_0_RESOLUTION_Y     (SP_MODE_0_CROSS_RANGE_CM/SP_GRID_PIXELS_Y)
#define SP_MODE_0_RESOLUTION_Z     (SP_MODE_0_HEIGHT_CM/SP_GRID_PIXELS_Z)

#define SP_MODE_1_RESOLUTION_X     (SP_MODE_1_RANGE_CM/SP_GRID_PIXELS_X)
#define SP_MODE_1_RESOLUTION_Y     (SP_MODE_1_CROSS_RANGE_CM/SP_GRID_PIXELS_Y)
#define SP_MODE_1_RESOLUTION_Z     (SP_MODE_1_HEIGHT_CM/SP_GRID_PIXELS_Z)

#define SP_MODE_2_RESOLUTION_X     (SP_MODE_2_RANGE_CM/SP_GRID_PIXELS_X)
#define SP_MODE_2_RESOLUTION_Y     (SP_MODE_2_CROSS_RANGE_CM/SP_GRID_PIXELS_Y)
#define SP_MODE_2_RESOLUTION_Z     (SP_MODE_2_HEIGHT_CM/SP_GRID_PIXELS_Z)

/*
 *  Antennas position coordinates in cm w.r.t center of radar device.
 */
const AntennaPosition antennaConfig = 
{
    .tx = {
        {  0, -15, 12},
        {  0, -10, 12},
        {  0,  -5, 12},
        {  0,   0, 12},
        {  0,   5, 12},
        {  0,  10, 12},
        {  0,  15, 12}
    },

    .rx = {
        {  0, -15, -12},
        {  0,  -7, -12},
        {  0,  -3, -12},
        {  0,   0, -12},
        {  0,   3, -12},
        {  0,   7, -12},
        {  0,  15, -12}
    },
	 // Tx and Rx count (added here by PS)
	.numTx = SP_ANTENNAS_TX,
    .numRx = SP_ANTENNAS_RX
};

/*
 *  Antennas position coordinates in cm w.r.t center of radar device.
 */
const RangeModeData rangeModes[TWR_RANGE_MODES] =
{
    {
        { 
            SP_MODE_0_RESOLUTION_X, 
            SP_MODE_0_RESOLUTION_Y, 
            SP_MODE_0_RESOLUTION_Z
        },{ 
            SP_MODE_0_START_POS_X, 
            SP_MODE_0_START_POS_Y, 
            SP_MODE_0_START_POS_Z
        },{
            SP_MODE_0_END_POS_X,
            SP_MODE_0_END_POS_Y,
            SP_MODE_0_END_POS_Z
        }
    },{
        { 
            SP_MODE_1_RESOLUTION_X, 
            SP_MODE_1_RESOLUTION_Y, 
            SP_MODE_1_RESOLUTION_Z
        },{ 
            SP_MODE_1_START_POS_X, 
            SP_MODE_1_START_POS_Y, 
            SP_MODE_1_START_POS_Z
        },{
            SP_MODE_1_END_POS_X,
            SP_MODE_1_END_POS_Y,
            SP_MODE_1_END_POS_Z
        }
    },{
        { 
            SP_MODE_2_RESOLUTION_X, 
            SP_MODE_2_RESOLUTION_Y, 
            SP_MODE_2_RESOLUTION_Z
        },{ 
            SP_MODE_2_START_POS_X, 
            SP_MODE_2_START_POS_Y, 
            SP_MODE_2_START_POS_Z
        },{
            SP_MODE_2_END_POS_X,
            SP_MODE_2_END_POS_Y,
            SP_MODE_2_END_POS_Z
        }
    }
};

// initialization of variables defined in spGlobals.c & is from MAIN_RC
void destroy_streamers(void) {
    if (hBP) {
        vs_stop(hBP);
        vs_destroy(hBP);
        hBP = NULL;
    }
    if (hActual) {
        vs_stop(hActual);
        vs_destroy(hActual);
        hActual = NULL;
    }
    if (hMode) {
        vs_stop(hMode);
        vs_destroy(hMode);
        hMode = NULL;
    }
}


uint16_t init_globals() {
	uint16_t u16Status = RCP_SUCCESS;
	//1. Target parameters

	SP_TARGET_RANGES[0]     = 300.0f;   // cm
	SP_TARGET_ANGLES[0]     = -45.0f;  // deg (az)
	SP_TARGET_ELE_ANGLES[0] = 0.0f;   // deg (el)

	SP_TARGET_RANGES[1]     = 600.0f;   // cm
	SP_TARGET_ANGLES[1]     = 10.0f; // deg (az)
	SP_TARGET_ELE_ANGLES[1] = 0.0f;   // deg (el)

	// Default to 2 active targets
	SP_NUM_TARGETS = 2;
		
	// 2. Initialize shared buffer pointers
	
	// 2a. Host IQ buffer to receive PCIe / tgt_synthesis data : 
	size_t PCIe_data_size = SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT * sizeof(float2); // IN REAL CASE CHANGE TO sizeof(int); & need to convert from fixed point to floating point
	
	int ret = posix_memalign((void**)&shared_rx_buffer.input_IQ_buffer, 128, PCIe_data_size);	
	if (ret !=0) {
		perror("Memory allocation failed for PCIe Receiver IQ_buffer");
		exit(1);
	}
	memset(shared_rx_buffer.input_IQ_buffer, 0, PCIe_data_size);

	sem_init(&shared_rx_buffer.sem_data_ready, 0, 0);
	pthread_mutex_init(&shared_rx_buffer.lock, NULL);

	// 2b. Initialize device IQ buffer to transfer PCIe data to kernel
	if (cudaMalloc((void**)&d_IQRecvData, SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT * sizeof(float2)) != cudaSuccess)
        {
            u16Status = RCP_ERR_MEMORY_ALLOC;
        }
		else {
			cudaMemset(d_IQRecvData, 0, SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT * sizeof(float2));
		}
	
    // 2c. Initialize ping-pong buffer 
	
	size_t img_size = SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y * 1 * sizeof(float); // -- later decide do i need RGB of Gray scale. If RGB take * 3 in image size

	ret = posix_memalign((void**)&render_buffer.ping_image, 128, img_size);
	if (ret != 0) {
		perror("Memory allocation failed for ping buffer");
		exit(1);
	}
	
	ret = posix_memalign((void**)&render_buffer.pong_image, 128, img_size);
	if (ret != 0) {
		perror("Memory allocation failed for pong buffer");
		exit(1);
	}
	
	mlock(render_buffer.ping_image, img_size);
	mlock(render_buffer.pong_image, img_size);
	pthread_mutex_init(&render_buffer.lock, NULL);
	
	if (sem_init(&render_buffer.sem_image_ready, 0, 0)!= 0) {
		u16Status = SP_ERR_SEM_CREATE;
		perror("sem_start_Rx init failed");
		return u16Status;
	}
    render_buffer.current_index = 0;
	
	if (sem_init(&sem_start_Rx, 0, 0) != 0) {
		u16Status = SP_ERR_SEM_CREATE;
		perror("sem_start_Rx init failed");
		return u16Status;
	}
	
	if (sem_init(&sem_Rx_next, 0, 0) != 0) {
		u16Status = SP_ERR_SEM_CREATE;
		perror("sem_start_Rx init failed");
		return u16Status;
	}	
		
 return u16Status;
}

void destroy_globals() {
	static int destroyed = 0;
	if( __atomic_exchange_n(&destroyed, 1, __ATOMIC_ACQ_REL)) return; // Gaurding destroy_globals
	free(render_buffer.ping_image);
	
    free(render_buffer.pong_image);
	
	free(shared_rx_buffer.input_IQ_buffer);
	
	cudaFree(d_IQRecvData);
	
	sem_destroy(&render_buffer.sem_image_ready);
	
	sem_destroy(&sem_start_Rx);
	
	sem_destroy(&sem_Rx_next);
	
	
	pthread_mutex_destroy(&shared_rx_buffer.lock);
	
	pthread_mutex_destroy(&render_buffer.lock);
	
	destroy_streamers();

}







