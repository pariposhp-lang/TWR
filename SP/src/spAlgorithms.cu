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
 * \file    spAlgorithms.cu
 *
 * \brief   This file contains algorithms applied on Back projection data.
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
#include <cuda.h>
#include <cuda_runtime.h>

#include <cstdio>
#include <stdint.h>
#include "spDefines.h"
#include "spError.h"
#include "spAlgorithms.h"
#include "mainDebugMsg.h"
#include "spGlobals.h"

/*
 *====================
 * Defines
 *====================
 */
#define COMPUTE_MEAN_BS 512
#define MAIN_DBG_STATUS_PRINT

/* ------------------------------------------------------------------------------------------
 * Scoped CUDA timer for per-call kernel timing.
 * Records on the provided stream (default: 0). No globals; safe & leak-free.
 * ------------------------------------------------------------------------------------------ */
struct CudaScopedTimer {
    cudaEvent_t start, stop;
    float* out_ms;
    cudaStream_t stream;

    explicit CudaScopedTimer(float* out, cudaStream_t s = 0)
        : out_ms(out), stream(s)
    {
        cudaEventCreate(&start);
        cudaEventCreate(&stop);
        cudaEventRecord(start, stream);
    }

    ~CudaScopedTimer() {
        cudaEventRecord(stop, stream);
        cudaEventSynchronize(stop);
        cudaEventElapsedTime(out_ms, start, stop);
        cudaEventDestroy(start);
        cudaEventDestroy(stop);
    }
};

/* ======================================
 *               KERNELS
 * ====================================== */

__global__ void spNoiseFilterKernel(float* d_image, size_t imageSize, float threshold)
{
    unsigned int pIdx = blockIdx.x * blockDim.x + threadIdx.x;
    if (pIdx >= imageSize) return;

    if (d_image[pIdx] < threshold) {
        d_image[pIdx] = 0.0f;
    }
}

__global__ void spMeanAvgByThresholdKernel(float* d_meanVal,
                                           const float* __restrict__ d_data,
                                           size_t dataSize,
                                           float threshold)
{
    __shared__ uint2   meanCount[COMPUTE_MEAN_BS];
    __shared__ double2 meanData [COMPUTE_MEAN_BS];
    int tIdx = threadIdx.x;

    meanCount[tIdx] = make_uint2(0, 0);
    meanData [tIdx] = make_double2(0.0, 0.0);

    // Strided walk across the array by threads in the block
    for (uint dataIdx = tIdx; dataIdx < dataSize; dataIdx += (blockDim.x * gridDim.x)) {
        float v = d_data[dataIdx];
        if (v < threshold) {
            meanData [tIdx].x += static_cast<double>(v);
            meanCount[tIdx].x += 1u;
        } else {
            meanData [tIdx].y += static_cast<double>(v);
            meanCount[tIdx].y += 1u;
        }
    }

    // In-block reduction; requires power-of-two block size (COMPUTE_MEAN_BS=512)
    for (uint r = blockDim.x >> 1; r > 0; r >>= 1) {
        __syncthreads();
        if (tIdx < r) {
            meanData [tIdx].x += meanData [tIdx + r].x;
            meanCount[tIdx].x += meanCount[tIdx + r].x;

            meanData [tIdx].y += meanData [tIdx + r].y;
            meanCount[tIdx].y += meanCount[tIdx + r].y;
        }
    }

    if (tIdx == 0) {
        double thresholdMean = 0.0;
        if (meanCount[0].x) thresholdMean += meanData[0].x / meanCount[0].x;
        if (meanCount[0].y) thresholdMean += meanData[0].y / meanCount[0].y;
        if (meanCount[0].x && meanCount[0].y) thresholdMean *= 0.5;
        d_meanVal[0] = static_cast<float>(thresholdMean);
    }
}

// Background subtraction
__global__ void spBGSubtractKernel(const float* __restrict__ curr,   // d_BP_MagData (RO)
                                   float*       __restrict__ ring,   // d_bs_ring
                                   float*       __restrict__ sum,    // d_bs_sum
                                   float*       __restrict__ sumsq,  // d_bs_sumsq
                                   uint8_t*     __restrict__ mask,   // d_bs_mask (out)
                                   int XY, int head, int frames,
                                   int warmup_frames, int frames_seen,
                                   float k, float tau)
{
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= XY) return;

    float  x    = curr[i];
    size_t base = static_cast<size_t>(head) * static_cast<size_t>(XY) + static_cast<size_t>(i);
    float  old  = ring[base];

    bool in_warmup = (frames_seen < warmup_frames);
    if (in_warmup) {
        // No FG decision during warmup; update model fast & safe
        ring[base] = x;
        sum[i]    += (x - old);
        sumsq[i]  += (x * x - old * old);
        mask[i]    = 0u;
        return;
    }

    float F   = (frames > 0) ? static_cast<float>(frames) : 1.0f;
    float s   = sum[i];
    float s2  = sumsq[i];
    float mu  = s / F;
    float var = fmaxf(s2 / F - mu * mu, 1e-6f);
    float sig = sqrtf(var);

    float fgdev = fabsf(x - mu);
    bool  is_fg = (fgdev > (k * sig + tau));
    mask[i]     = is_fg ? 1u : 0u;

    // Conservative update: if FG, keep old; else, insert new
    float newv = is_fg ? old : x;
    ring[base] = newv;

    // Update running sums with (newv - old)
    float d  = newv - old;
    sum[i]   += d;
    sumsq[i] += (fmaf(newv, newv, 0.f) - fmaf(old, old, 0.f));
}

__global__ void spMovingAvgKernel(float* __restrict__ d_outputImg,
                                  const float* __restrict__ d_inputImg,
                                  size_t imageSize)
{
    uint pIdx = blockIdx.x * blockDim.x + threadIdx.x;
    if (pIdx >= imageSize) return;

    // Grid is X = rows, Y = cols; linear index is row-major
    uint x = pIdx / SP_GRID_PIXELS_Y;  // row
    uint y = pIdx % SP_GRID_PIXELS_Y;  // col

    float pixelSum  = d_inputImg[pIdx];
    uint  pixelCount = 1;

    // Left / Right
    if (y > 0) {
        pixelSum += d_inputImg[pIdx - 1];
        ++pixelCount;
    }
    if (y + 1 < SP_GRID_PIXELS_Y) {
        pixelSum += d_inputImg[pIdx + 1];
        ++pixelCount;
    }

    // Up row (x > 0)
    if (x > 0) {
        uint up = pIdx - SP_GRID_PIXELS_Y;
        pixelSum += d_inputImg[up];
        ++pixelCount;

        if (y > 0)                 { pixelSum += d_inputImg[up - 1]; ++pixelCount; }
        if (y + 1 < SP_GRID_PIXELS_Y) { pixelSum += d_inputImg[up + 1]; ++pixelCount; }
    }

    // Down row (x + 1 < X)
    if (x + 1 < SP_GRID_PIXELS_X) {
        uint dn = pIdx + SP_GRID_PIXELS_Y;
        pixelSum += d_inputImg[dn];
        ++pixelCount;

        if (y > 0)                 { pixelSum += d_inputImg[dn - 1]; ++pixelCount; }
        if (y + 1 < SP_GRID_PIXELS_Y) { pixelSum += d_inputImg[dn + 1]; ++pixelCount; }
    }

    d_outputImg[pIdx] = pixelSum / static_cast<float>(pixelCount);
}

/* ======================================
 *     HOST WRAPPERS (TIMED)
 * ====================================== */

uint16_t spNoiseFilterGpu(float* d_image, size_t imageSize, float threshold)
{
    static constexpr int threadsPerBlock = 256;
    dim3 blockSize(threadsPerBlock);
    dim3 gridSize((imageSize + threadsPerBlock - 1) / threadsPerBlock);
	
	spNoiseFilterKernel<<<gridSize, blockSize, 0, 0>>>(d_image, imageSize, threshold);
    cudaCheckErrors("spNoiseFilterKernel launch", SP_ERR_THRESHOLDING_FAILED);

    // Ensure kernel completion before printing time (timed stream is sync'ed in timer dtor)
    cudaDeviceSynchronize();
    cudaCheckErrors("spNoiseFilterKernel synchronize", SP_ERR_THRESHOLDING_FAILED);

    return SP_SUCCESS;
}

uint16_t spMeanAvgByThresholdGpu(float* d_meanVal, float* d_data, size_t dataSize, float threshold)
{
    static constexpr int threadsPerBlock = COMPUTE_MEAN_BS;  // must be power of 2
    const dim3 blockSize(threadsPerBlock);
    const dim3 gridSize(1);

    spMeanAvgByThresholdKernel<<<gridSize, blockSize, 0, 0>>>(d_meanVal, d_data, dataSize, threshold);
    cudaCheckErrors("spMeanAvgByThresholdKernel launch", SP_ERR_THRESHOLDING_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spMeanAvgByThresholdKernel synchronize", SP_ERR_THRESHOLDING_FAILED);

    return SP_SUCCESS;
}

uint16_t spMovingAvgGpu(float* d_outputImg, float* d_inputImg, size_t imageSize)
{
    static constexpr int threadsPerBlock = 256;
    dim3 blockSize(threadsPerBlock);
    dim3 gridSize((imageSize + threadsPerBlock - 1) / threadsPerBlock);
	
	spMovingAvgKernel<<<gridSize, blockSize, 0, 0>>>(d_outputImg, d_inputImg, imageSize);
	
    cudaCheckErrors("spMovingAvgKernel launch", SP_ERR_MOV_AVG_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spMovingAvgKernel synchronize", SP_ERR_MOV_AVG_FAILED);

    return SP_SUCCESS;
}

uint16_t BackgroundSubGpu()
{
    const int XY          = static_cast<int>(SP_GRID_SIZE);
    const int frames      = (h_bs_frames < SP_BS_FRAME_CNT) ? h_bs_frames : SP_BS_FRAME_CNT;
    const int warmup      = SP_BS_WARMUP;
    const int frames_seen = h_bs_frames;

    const int threads = 256;
    dim3 block(threads);
    dim3 grid((XY + threads - 1) / threads);

#ifdef save_interim_outputs
    {
        static const size_t bpMagBytes = SP_GRID_SIZE * sizeof(float);
        float* h_bpMagData = (float*)malloc(bpMagBytes);
        if (h_bpMagData) {
            cudaMemcpy(h_bpMagData, d_BP_MagData, bpMagBytes, cudaMemcpyDeviceToHost);
            saveImage("/home/orin/codes/SAR2D/RC_Ver2c/test/Normal/BP_Img",
                      h_bpMagData, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, 1);
            free(h_bpMagData);
        }
    }
#endif
	spBGSubtractKernel<<<grid, block, 0, 0>>>(d_BP_MagData,
                                                  d_bs_ring,
                                                  d_bs_sum,
                                                  d_bs_sumsq,
                                                  d_bs_mask,
                                                  XY, h_bs_head, frames,
                                                  warmup, frames_seen,
                                                  SP_BS_K, SP_BS_TAU);
    cudaCheckErrors("spBGSubtractKernel launch", SP_ERR_BS_FAILED);

    cudaDeviceSynchronize();
    cudaCheckErrors("spBGSubtractKernel synchronize", SP_ERR_BS_FAILED);


    // Advance ring head and frames seen
    h_bs_head   = (h_bs_head + 1) % SP_BS_FRAME_CNT;
    h_bs_frames++;

    return SP_SUCCESS;
}
