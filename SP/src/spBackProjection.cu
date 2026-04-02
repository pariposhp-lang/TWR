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
 * \file    spBackProjection.cu
 *
 * \brief   This file contains algorithms for Back projection.
 *
 * This file contains the definitions of Back Projection.
 * The Tx and Rx antenna plane is considered as YZ plane.
 * The Range and cross-range is considered along X and Y axis respectively.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 02 July,2025,lb  Created
 */

/*
 *====================
 * Includes
 *====================
 */ 
#include "spDefines.h"
#include "spError.h"
#include "spInline.cuh"
#include "spBackProjection.h"
#include "spTypedef.h"
#include "stdint.h"

#include "mainDebugMsg.h"
#define MAIN_DBG_STATUS_PRINT

/* 
 * Calculate and generates time delay table in 1D array,
 * the order is z-point per y-point per x-point per channel(per Tx per Rx).
 */
__global__ void spGenerateHtauDataKernel
(
    HtauDataTable d_htauTable,
    RangeModeData rangeData,
    AntennaPosition antennaPos
)
{
    int idx = threadIdx.x;
    int gridIdx = (blockIdx.z + (blockIdx.y * gridDim.z) + ((gridDim.x - 1 - blockIdx.x) * gridDim.y * gridDim.z));
    float* __restrict__ txTau = d_htauTable.tx;
    float* __restrict__ rxTau = d_htauTable.rx;

    Coordinates gridPnt = rangeData.getCoordinates(blockIdx);

    if(gridIdx < SP_GRID_SIZE)
    {
        if(idx < antennaPos.numTx)
        {   
            txTau[(idx * SP_GRID_SIZE) + gridIdx] = getTimeDelay(gridPnt, antennaPos.tx[idx]);
        }

        if(idx < antennaPos.numRx)
        {
            rxTau[(idx * SP_GRID_SIZE) + gridIdx] = getTimeDelay(gridPnt, antennaPos.rx[idx]);
        }
    }
}

uint16_t spGenerateHtauDataGpu // Modified by PS
(
    HtauDataTable d_htauTable,
    RangeModeData rangeData,
    AntennaPosition antennaPos
){
    int maxAntennas = std::max(antennaPos.numTx, antennaPos.numRx);
    static dim3 blockSize(maxAntennas);
    static dim3 gridSize(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, SP_GRID_PIXELS_Z);

    spGenerateHtauDataKernel<<<gridSize, blockSize>>>(d_htauTable, rangeData, antennaPos);
    cudaCheckErrors("spGenerateHtauDataKernel launch", SP_ERR_BACKPROJECTION_FAILED);
	
    cudaDeviceSynchronize();
	cudaCheckErrors("spGenerateHtauDataKernel synchronize", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;

}

__global__ void spSynthesisKernel
(
    Complex * __restrict__ d_chSynthesisData, 
    const Complex * __restrict__ d_IQRecvData, 
    HtauDataTable d_htauTable
)
{
    __shared__ Complex recvIQData[SP_FREQ_STEP_COUNT];

    int pIdx = (blockIdx.x * blockDim.x) + threadIdx.x;
    int txChannel = blockIdx.y;
    int rxChannel = blockIdx.z;
    int channel = (txChannel * gridDim.z + rxChannel);
    int fChOffset = channel * SP_FREQ_STEP_COUNT;
    const float * __restrict__ txTau = d_htauTable.tx;
    const float * __restrict__ rxTau = d_htauTable.rx;
    
    for(int index = threadIdx.x; index < SP_FREQ_STEP_COUNT; index += blockDim.x)
    {
        recvIQData[index] = d_IQRecvData[fChOffset + index];
    }

    __syncthreads();

    if(pIdx >= SP_GRID_SIZE)
    {
        return;
    }

    float delTime = txTau[txChannel * SP_GRID_SIZE + pIdx] + rxTau[rxChannel * SP_GRID_SIZE + pIdx];
    float rad = delTime * SP_FREQ_STEP_SIZE_GHZ;
    float scaled = (rad - (int)rad)*TWO_PI;
    
    Complex phaseShift  = {__cosf(scaled), __sinf(scaled)};
    Complex sumFreqRecv = {0.0f, 0.0f};

    for(int freqStep = SP_FREQ_STEP_COUNT - 1; freqStep >= 0; freqStep--)
    {
        sumFreqRecv = cmaf(sumFreqRecv, phaseShift, recvIQData[freqStep]);
    }
    
    rad = delTime * SP_FREQ_START_GHZ;
    scaled = (rad - (int)rad)*TWO_PI;

    phaseShift.x = __cosf(scaled);
    phaseShift.y = __sinf(scaled);

    sumFreqRecv = cMul(sumFreqRecv, phaseShift);

    d_chSynthesisData[channel * SP_GRID_SIZE + pIdx] = sumFreqRecv;
}

uint16_t spSynthesisGpu // Modified by PS
(
    Complex *d_chSynthesisData, 
    Complex *d_IQRecvData, 
    HtauDataTable d_htauTable
){  
    static constexpr int threadsPerBlock = 256;
    static dim3 blockSize(threadsPerBlock);
    static dim3 gridSize1((SP_GRID_SIZE + threadsPerBlock - 1)/threadsPerBlock, SP_ANTENNAS_TX, SP_ANTENNAS_RX);

    spSynthesisKernel<<<gridSize1, blockSize>>>(d_chSynthesisData, d_IQRecvData, d_htauTable);
    cudaCheckErrors("spSynthesisKernel launch", SP_ERR_BACKPROJECTION_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spSynthesisKernel sync", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;
}

__global__ void spSumChSynthDataKernel
(
    Complex * __restrict__ d_bpSynthData, 
    const Complex * __restrict__ d_chSynthesisData, 
    int totalChannels
)
{
    int pIdx = threadIdx.x + blockIdx.x * blockDim.x;

    if(pIdx < SP_GRID_SIZE)
    {   
        Complex sumChData = {0.0f, 0.0f};
        for(int ch = 0; ch < totalChannels; ch++)
        {
            int chOffset = ch * SP_GRID_SIZE;
            sumChData = cAdd(sumChData, d_chSynthesisData[chOffset + pIdx]);
        }
        d_bpSynthData[pIdx] = sumChData;
    }
}

uint16_t spSumChSynthDataGpu
(
    Complex *d_bpSynthData, 
    Complex *d_chSynthesisData, 
    int totalChannels
){
    
    static constexpr int threadsPerBlock = 256;
    static dim3 blockSize(threadsPerBlock);
    static dim3 gridSize((SP_GRID_SIZE + threadsPerBlock - 1)/threadsPerBlock);

    spSumChSynthDataKernel<<<gridSize, blockSize>>>(d_bpSynthData, d_chSynthesisData, totalChannels);
    cudaCheckErrors("spSumChSynthDataKernel launch", SP_ERR_BACKPROJECTION_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spSumChSynthDataKernel synchronize", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;
}

__global__ void spCalcMagnitudeKernel(float * d_magnitude, Complex * d_complexData)
{
    int pIdx = threadIdx.x + blockIdx.x * blockDim.x;
    
    if(pIdx < SP_GRID_SIZE)
    {
        Complex val = d_complexData[pIdx];
        d_magnitude[pIdx] = hypotf(val.x, val.y);
    }
}

uint16_t spCalcMagnitudeGpu(float * d_magnitude, Complex * d_complexData)
{
    // uint16_t status = SP_SUCCESS;
	static constexpr int threadsPerBlock = 256;
    static dim3 blockSize(threadsPerBlock);
    static dim3 gridSize((SP_GRID_SIZE + threadsPerBlock - 1)/threadsPerBlock);

    spCalcMagnitudeKernel<<<gridSize, blockSize>>>(d_magnitude, d_complexData);
	cudaCheckErrors("spCalcMagnitudeKernel launch", SP_ERR_BACKPROJECTION_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spCalcMagnitudeKernel synchronize", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;
}

__global__ void spFastSynthesisKernel
(
    Complex * __restrict__ d_chSynthesisData, 
    const Complex * __restrict__ d_IQRecvData, 
    HtauDataTable d_htauTable, 
    int samplingSize
)
{
    __shared__ Complex recvIQData[SP_FREQ_STEP_COUNT];

    int sIdx = (blockIdx.x * blockDim.x) + threadIdx.x;
    int channel = blockIdx.y;
    int freqChOffset = (channel * SP_FREQ_STEP_COUNT);
    
    for(int index = threadIdx.x; index < SP_FREQ_STEP_COUNT; index += blockDim.x)
    {
        recvIQData[index] = d_IQRecvData[freqChOffset + index];
    }

    __syncthreads();

    if(sIdx < samplingSize)
    {
        float timeDelay = ((d_htauTable.maxTimeDelay - d_htauTable.minTimeDelay)/samplingSize) * sIdx + d_htauTable.minTimeDelay;
        float rad = SP_FREQ_STEP_SIZE_GHZ * timeDelay;
        float scaled = (rad - (int)rad) * TWO_PI;
        
        Complex phaseShift  = {__cosf(scaled), __sinf(scaled)};
        Complex sumFreqRecv = {0.0f, 0.0f};

        for(int freqStep = SP_FREQ_STEP_COUNT - 1; freqStep >= 0; freqStep--)
        {
            sumFreqRecv = cmaf(sumFreqRecv, phaseShift, recvIQData[freqStep]);
        }
        
        d_chSynthesisData[channel * samplingSize + sIdx] = sumFreqRecv;
    }
}

uint16_t spFastSynthesisGpu
(
    Complex *d_chSynthesisData, 
    Complex *d_IQRecvData, 
    HtauDataTable d_htauTable, 
    int samplingSize
){    
    //uint16_t status = SP_SUCCESS;
	static constexpr int totalChannels = SP_ANTENNAS_RX * SP_ANTENNAS_TX;
    static constexpr int threadsPerBlock = 256;
    static dim3 blockSize(threadsPerBlock);
    static dim3 gridSize((SP_GRID_SIZE + threadsPerBlock - 1)/threadsPerBlock, totalChannels);

    spFastSynthesisKernel<<<gridSize, blockSize>>>(d_chSynthesisData, d_IQRecvData, d_htauTable, samplingSize);
    cudaCheckErrors("spFastSynthesisKernel launch", SP_ERR_BACKPROJECTION_FAILED);
    
    cudaDeviceSynchronize();
    cudaCheckErrors("spFastSynthesisKernel synchronize", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;
}

__global__ void spFastSynthInterpolateKernel
( 
    Complex * __restrict__ d_bpSynthData, 
    const Complex * __restrict__ d_chSynthesisData, 
    HtauDataTable d_htauTable, 
    int samplingSize
)
{
    int pIdx = (blockIdx.x * blockDim.x) + threadIdx.x;
    int totalChannels = SP_ANTENNAS_RX * SP_ANTENNAS_TX;
    const float * __restrict__ txTau = d_htauTable.tx;
    const float * __restrict__ rxTau = d_htauTable.rx;

    if(pIdx >= SP_GRID_SIZE)
    {
        return;
    }

    Complex sumChData = {0.0f, 0.0f};
    for(int channel = 0; channel < totalChannels; channel++)
    {    
        int txChannel = channel/SP_ANTENNAS_RX;
        int rxChannel = channel%SP_ANTENNAS_RX;
        int rChOffset = channel * samplingSize;
        
		// Step 1 : Mapping time to sample index :
		
		float delTime = txTau[(txChannel * SP_GRID_SIZE) + pIdx] + rxTau[(rxChannel * SP_GRID_SIZE) + pIdx];

        float rad = (delTime - d_htauTable.minTimeDelay)/(d_htauTable.maxTimeDelay - d_htauTable.minTimeDelay);
        float scaled = rad * samplingSize;
        int sIdx = (int)(scaled) + rChOffset;
        float t = scaled - (int)scaled;
		
		// step 2 : Linear Interpolation
        Complex phaseShift;
        Complex fSynthData;
        Complex fData1 = d_chSynthesisData[sIdx];
        Complex fData2 = d_chSynthesisData[sIdx + 1];

        fSynthData.x = (1 - t) * fData1.x + t * fData2.x;
        fSynthData.y = (1 - t) * fData1.y + t * fData2.y;
		
		// step 3 : phaseShift cal 
        rad = SP_FREQ_START_GHZ * delTime;
        scaled = (rad - (int)rad) * TWO_PI;
        
        phaseShift.x = __cosf(scaled);
        phaseShift.y = __sinf(scaled);
		
		// step 4 : Complex multiply & accumulate
        sumChData = cmaf(fSynthData, phaseShift, sumChData);
    }

    d_bpSynthData[pIdx] = sumChData;
}

uint16_t spFastSynthInterpolateGpu
( 
    Complex *d_bpSynthData, 
    Complex *d_chSynthesisData, 
    HtauDataTable d_htauTable, 
    int samplingSize
){
   // uint16_t status = SP_SUCCESS;
	static constexpr int threadsPerBlock = 256;
    static dim3 blockSize(threadsPerBlock);
    static dim3 gridSize((SP_GRID_SIZE + threadsPerBlock - 1)/threadsPerBlock);

    spFastSynthInterpolateKernel<<<gridSize, blockSize>>>(d_bpSynthData, d_chSynthesisData, d_htauTable, samplingSize);
    cudaCheckErrors("spFastSynthInterpolateKernel launch", SP_ERR_BACKPROJECTION_FAILED);
    
    cudaDeviceSynchronize();
    cudaCheckErrors("spFastSynthInterpolateKernel synchronize", SP_ERR_BACKPROJECTION_FAILED);
	
	return SP_SUCCESS;
}
