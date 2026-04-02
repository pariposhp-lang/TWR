/**
 *  \file  spAlgorithms.h
 *
 *  Created on: 04-Jul-2025
 *      Author: Lokesh Bankuru
 */

#ifndef SP_ALGORITHMS_H_
#define SP_ALGORITHMS_H_


#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */ 
#include <stdio.h>
/*
 *====================
 * Functions
 *====================
 */


uint16_t spNoiseFilterGpu(float *d_image, size_t imageSize, float threshold);

uint16_t spMeanAvgByThresholdGpu(float *d_meanVal, float *d_data, size_t dataSize, float threshold);

uint16_t spMovingAvgGpu(float *d_outputImg, float *d_inputImg, size_t imageSize);

uint16_t BackgroundSubGpu (void);

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif
