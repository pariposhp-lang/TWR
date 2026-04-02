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
 * \file    SP_API.cu
 *
 * \brief   Signal processing module API source file
 *
 * This file contains the SP_API.h definitions of Back Projection.
 * The Tx and Rx antenna plane is considered as YZ plane.
 * The Range and cross-range is considered along X and Y axis respectively.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 19 June,2025,lb  Created
 * \modified by purna sindhuja (PS) on 21/07/2025 to avoid multiple memcpy between host & device
 */
// Pointer variables names that start with 'd_', 'device' are pointers to memory in GPU.

/*
 *====================
 * Includes
 *====================
 */ 
#include <cuda.h>
#include <cuda_runtime.h>

#include "VideoStreamer_API.h"
#include "spAPI.h"
#include "stdint.h"
#include "spDefines.h"
#include "spTypedef.h"
#include "spGlobals.h"
#include "spInline.cuh"
#include "spError.h"
#include "rcpError.h"
#include "spBackProjection.h"
#include "spAlgorithms.h"

#include "dataLog.h"
#define save_interim_outputs

//#include <cmath>
//#include <cstdlib>
//#include <stdexcept>

/*
 *====================
 * Defines
 *====================
 */

#define BLOCK_SIZE_MAX                  1024
#define BLOCK_SIZE_OPTIMAL              256

#define STATUS_HANDLER(Status)       if(Status != SP_SUCCESS) \
                                        return Status;
//#define SP_DEBUG_VERBOSE
/*
 *====================
 * Global Variables
 *====================
 */
static const int totalChannels        = SP_ANTENNAS_RX * SP_ANTENNAS_TX;
static const size_t chSynthDataSize   = totalChannels * SP_GRID_SIZE * sizeof(Complex);
static const size_t bpDataSize        = SP_GRID_SIZE * sizeof(Complex);
static const size_t bpMagDataSize     = SP_GRID_SIZE * sizeof(float);

// Display host buffers (pinned) and optional copy stream
float* h_bp        = nullptr;
float* h_act       = nullptr;
//cudaStream_t disp_stream = 0;   // only needed if you use cudaMemcpyAsync

/* Device memory pointers */
static HtauDataTable d_htauTables[TWR_RANGE_MODES];

static Complex *d_chSynthesisData;   // Pointer to real and imaginary data of final processed of all channels at all grid points.


// Create CUDA events
//cudaEvent_t start, stop;
//float elapsedTime;


// TAU TABLE GENERATION
uint16_t SP_API_TAU_GEN(HtauDataTable d_htauTable, RangeModeData rangeData, AntennaPosition antennaConfig)
{
	uint16_t status = SP_SUCCESS;
    int maxAntennas = std::max(antennaConfig.numTx, antennaConfig.numRx);

    if(maxAntennas > BLOCK_SIZE_MAX)
    {
        printf("Antennas are greater than max block size %d\n", BLOCK_SIZE_MAX);
        return 1;
    }

    // cudaEventRecord(start);

    status = spGenerateHtauDataGpu(d_htauTable, rangeData, antennaConfig);

    // cudaEventRecord(stop);
    // cudaEventSynchronize(stop);
    // cudaEventElapsedTime(&elapsedTime, start, stop);
    // printf("spGenerateHtauDataKernel Elapsed time: %f ms\n", elapsedTime);

    return status;
}

// BACK PROJECTION - MODEL 1
uint16_t SP_API_BACKPROJ (RadarRange eRangeMode)
{
    uint16_t status = SP_SUCCESS;	
	status = spSynthesisGpu(d_chSynthesisData, (Complex*)d_IQRecvData, d_htauTables[eRangeMode]);
    if (status != SP_SUCCESS) return status;
	
	status = spSumChSynthDataGpu(d_BP_IQ_Data, d_chSynthesisData, totalChannels);
    if (status != SP_SUCCESS) return status; 
    return SP_SUCCESS;
}

// BACK PROJECTION - MODEL 2
uint16_t SP_API_FASTBACKPROJ(RadarRange eRangeMode, 
int samplingSize)
{
    uint16_t status = SP_SUCCESS ;
	
	if(samplingSize > SP_MAX_SAMPLING_SIZE)
    {
        samplingSize = SP_MAX_SAMPLING_SIZE;
    }

    status = spFastSynthesisGpu(d_chSynthesisData, (Complex*)d_IQRecvData, d_htauTables[eRangeMode], samplingSize);

    status = spFastSynthInterpolateGpu(d_BP_IQ_Data, d_chSynthesisData, d_htauTables[eRangeMode], samplingSize); // MODIFIED BY PS TO STORE DATA IN d_BP_IQ_Data

    return status;
}

// MAGNITUDE COMPUTATION
uint16_t SP_API_COMPUTE_MAGNITUDE()
{
    uint16_t status = SP_SUCCESS;
	status = spCalcMagnitudeGpu(d_BP_MagData, d_BP_IQ_Data);
    return status;
}

// GLOBAL THRESHOLDING
uint16_t SP_API_GLOBAL_THRESHOLDING(float *globalThreshold) 
{   
    uint16_t status = SP_SUCCESS;
	float *currThreshold;
    float prevThreshold = 0.0f;
	
    static const size_t imageSize = SP_GRID_SIZE;
		
	if(cudaMemcpy(d_Thresholded_Image, d_BP_MagData, imageSize * 	sizeof(float), cudaMemcpyDeviceToDevice) != cudaSuccess) {
		return SP_ERR_MEM_COPY;
	} 
	
    if (cudaMallocManaged(&currThreshold, sizeof(float)) != cudaSuccess) {
        return SP_ERR_MEM_ALLOC;  
    }
	
    for(unsigned int iter = 0; iter < SP_MAX_ITERATION; iter++)
    {
		status = spMeanAvgByThresholdGpu(currThreshold, d_Thresholded_Image, imageSize, prevThreshold);
        
		if (status != SP_SUCCESS) {
			cudaFree(currThreshold);
			return status;
		}
		
		if((*currThreshold) == prevThreshold)
        {
            break;
        }

        prevThreshold = *currThreshold;

    }
	status = spNoiseFilterGpu(d_Thresholded_Image, imageSize, prevThreshold);	
	if (status != SP_SUCCESS) {
		cudaFree(currThreshold);
		return status;
	}
	cudaFree(currThreshold); 
	
    if(globalThreshold != NULL)
    {
        *globalThreshold = prevThreshold;
    }
	#ifdef SP_DEBUG_VERBOSE
    printf("spNoiseFilterKernel done \n ");
	#endif
    
    return status;
}

// MOVING AVERAGE FILTER 

uint16_t SP_API_MOV_AVG_FILTER()
{
    uint16_t status = SP_SUCCESS;
	float* d_tempOutput;
    static const size_t imageSize = SP_GRID_SIZE;
	if(cudaMalloc(&d_tempOutput, imageSize * sizeof(float))!= cudaSuccess) {
		return SP_ERR_MEM_ALLOC;
	}

    status = spMovingAvgGpu(d_tempOutput, d_Thresholded_Image, imageSize);
	
	if (status != SP_SUCCESS) {
		cudaFree(d_tempOutput);
		return status;
	}
	
    if(cudaMemcpy(d_Thresholded_Image, d_tempOutput, imageSize * sizeof(float), cudaMemcpyDeviceToDevice)!= cudaSuccess) {
		cudaFree(d_tempOutput);
		return SP_ERR_MEM_COPY;
	}
    cudaFree(d_tempOutput);
    return status;
}


uint16_t Normal_API(){
	
	uint16_t status = SP_SUCCESS;

	//if (!h_bs_enabled) return SP_ERR_BS_FAILED;

	status = BackgroundSubGpu();

	if (status != SP_SUCCESS) return status;
	

// uncomment following later & do changes *************//
	
	/* Modify data passed to SP_API_GLOBAL_THRESHOLDING in Normal Mode to d_bs_mask
	CHECK_SP_API_STATUS(SP_API_GLOBAL_THRESHOLDING(&d_thresh_out), "Global Thresholding",SP_ERR_THRESHOLDING_FAILED);

    CHECK_SP_API_STATUS(SP_API_MOV_AVG_FILTER(), "Moving Average",SP_ERR_MOV_AVG_FAILED);*/
	
	return status;
}


uint16_t SP_initialize
(
    void
)
{	
    size_t htauTableBytesTx  = SP_ANTENNAS_TX * SP_GRID_SIZE * sizeof(float);
    size_t htauTableBytesRx  = SP_ANTENNAS_RX * SP_GRID_SIZE * sizeof(float);
    size_t img_bytes = (size_t)SP_GRID_PIXELS_X * (size_t)SP_GRID_PIXELS_Y * sizeof(float); // added on 26/08
	
    cudaFree(0); /* forces context initialization */
    //cudaEventCreate(&start);
    //cudaEventCreate(&stop);
	
	//if (!disp_stream) cudaStreamCreate(&disp_stream); // added on 26/08
	
    for(int rMode = 0; rMode < TWR_RANGE_MODES; rMode++)
    {
		// Allocate Device(GPU) memory
		if(cudaMalloc(&d_htauTables[rMode].tx, htauTableBytesTx)!= cudaSuccess) {
			return RCP_ERR_SP_ALLOC ;
		}
		
		if(cudaMalloc(&d_htauTables[rMode].rx, htauTableBytesRx)!= cudaSuccess) {
			return RCP_ERR_SP_ALLOC;
		}
		
        float maxTimeDelayTx = 0.0f;
        float maxTimeDelayRx = 0.0f;
        float timeDelay;

        for(int txCh = 0; txCh < antennaConfig.numTx; txCh++)
        {
            timeDelay = getTimeDelay(antennaConfig.tx[txCh], rangeModes[rMode].endPos);
            maxTimeDelayTx = std::max(maxTimeDelayTx, timeDelay);
        }
        for(int rxCh = 0; rxCh < antennaConfig.numRx; rxCh++)
        {
            timeDelay = getTimeDelay(antennaConfig.rx[rxCh], rangeModes[rMode].endPos);
            maxTimeDelayRx = std::max(maxTimeDelayRx, timeDelay);
        }
        
        d_htauTables[rMode].maxTimeDelay = ceil(maxTimeDelayTx + maxTimeDelayRx);
        d_htauTables[rMode].minTimeDelay = rangeModes[rMode].startPos.x; 
		
		uint16_t u16status = SP_API_TAU_GEN(d_htauTables[rMode], rangeModes[rMode], antennaConfig);
		if (u16status != SP_SUCCESS) {
			printf("SP_API_TAU_GEN failed with code %d for rangeMode %d\n", u16status, rMode);
			return RCP_ERR_SP_HTAU_GEN;  // RCP_ERR_HTAU_GEN_FAIL
		}	
    }
	// Allocate Host memory for VS
	
	if(cudaHostAlloc((void**)&h_bp,  img_bytes, cudaHostAllocDefault)!= cudaSuccess){
		return RCP_ERR_SP_ALLOC ;
	}	// added on 26/08
	if(cudaHostAlloc((void**)&h_act,  img_bytes, cudaHostAllocDefault)!= cudaSuccess){
		return RCP_ERR_SP_ALLOC ;
	}	// added on 26/08
	
	
    // Allocate Device(GPU) memory

    if(cudaMalloc(&d_chSynthesisData, chSynthDataSize)!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}
    if(cudaMalloc(&d_BP_IQ_Data, bpDataSize)!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	} // modified by ps

	if(cudaMalloc(&d_BP_MagData, bpMagDataSize)!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}
	if(cudaMalloc(&d_Thresholded_Image, bpMagDataSize)!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	} // added by ps
	
	// Initialize B.S related buffers

	if(cudaMalloc(&d_bs_ring,(size_t)SP_BS_FRAME_CNT * SP_GRID_SIZE * sizeof(float))!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}else{
		cudaMemset(d_bs_ring,  0, (size_t)SP_BS_FRAME_CNT * SP_GRID_SIZE * sizeof(float));
	}
	
	if(cudaMalloc(&d_bs_sum,(size_t)SP_GRID_SIZE * sizeof(float))!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}else{
		cudaMemset(d_bs_sum,   0, (size_t)SP_GRID_SIZE * sizeof(float));
	}
	if(cudaMalloc(&d_bs_sumsq, (size_t)SP_GRID_SIZE * sizeof(float))!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}else{
		cudaMemset(d_bs_sumsq, 0, (size_t)SP_GRID_SIZE * sizeof(float));
	}
	if(cudaMalloc(&d_bs_mask, (size_t)SP_GRID_SIZE * sizeof(uint8_t))!= cudaSuccess) {
		return RCP_ERR_SP_ALLOC;
	}else{
		cudaMemset(d_bs_mask,  0, (size_t)SP_GRID_SIZE * sizeof(uint8_t));
	}
	   
    return RCP_SUCCESS;
}

void SP_Deinitialize()
{
    for(int rMode = 0; rMode < TWR_RANGE_MODES; rMode++)
    {
        cudaFree(d_htauTables[rMode].tx);
        cudaFree(d_htauTables[rMode].rx);
    }
	//printf("freed d_htauTables\n");
	if (h_bp)  { cudaFreeHost(h_bp);  h_bp  = NULL; }
	if (h_act) { cudaFreeHost(h_act); h_act = NULL; }
	//printf("freed h_bp & h_act\n");
	//if (disp_stream) { cudaStreamDestroy(disp_stream); disp_stream = 0; }

	cudaFree(d_chSynthesisData);
    cudaFree(d_BP_IQ_Data); // cudaFree(d_bpSynthData);
    cudaFree(d_BP_MagData);
    cudaFree(d_Thresholded_Image); // added by ps
	//printf("freed d_Thresholded_Image\n");
    //cudaEventDestroy(start);
    //cudaEventDestroy(stop);
	//printf("cuda events destroyed\n");
	
	if (d_bs_ring)  { cudaFree(d_bs_ring);  d_bs_ring  = NULL; }
	if (d_bs_sum)   { cudaFree(d_bs_sum);   d_bs_sum   = NULL; }
	if (d_bs_sumsq) { cudaFree(d_bs_sumsq); d_bs_sumsq = NULL; }
	if (d_bs_mask)  { cudaFree(d_bs_mask);  d_bs_mask  = NULL; }
	
}




