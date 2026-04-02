
/**************************************************************************************************
 *
 * \file		: spError.h
 * \brief   Signal Processing module error code header file
 * \description : Errors related to files : spCore_Jul28.c, spAPI.cu & spBackProjection.cu
 *
 * \author		:sindhuja & Lokesh
 *
 * \version		: 01a 18/07/2025, create

 */


#ifndef SPERROR_H_
#define SPERROR_H_

#ifdef __cplusplus
 extern "C" {
#endif

#include <cuda.h>
#include <stdio.h>
#include <stdint.h> 
#include <stdbool.h>
#include <cuda_runtime.h>
#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

/*====================
 * Error Codes
 *====================*/

#define SP_SUCCESS                      ((uint16_t) 0u)
/**< Operation successful */

#define SP_FAILURE						((uint16_t) 1u)

#define SP_ERR_SEM_CREATE               ((uint16_t) 301u)
/**< Semaphore creation failed */

// Memory / Resource Errors

#define SP_ERR_MEM_ALLOC                ((uint16_t) 310u)
/**< Memory allocation failed */

#define SP_ERR_MEM_COPY                 ((uint16_t) 311u)
/**< Memory copy failed */

// Actual Image Generation related Errors

#define SP_ERR_BACKPROJECTION_FAILED   ((uint16_t) 320u)
/**< Backprojection step failed */

#define SP_ERR_MAGNITUDE_FAILED        ((uint16_t) 321u)
/**< Magnitude computation failed */

#define SP_ERR_THRESHOLDING_FAILED     ((uint16_t) 322u)
/**< Thresholding step failed */

#define SP_ERR_MOV_AVG_FAILED          ((uint16_t) 323u)
/**< Moving average step failed */

// Normal Mode Errors
#define SP_ERR_BS_FAILED			   ((uint16_t) 323u)
/**< Background Subtraction step failed */

// Doppler Errors
#define SP_ERR_DOPPLER_COPY            ((uint16_t) 330u)
/**< Doppler input copy failed */

#define SP_ERR_DOPPLER_KERNEL          ((uint16_t) 331u)
/**< Doppler kernel failed */

#define SP_ERR_DOPPLER_FFT_PLAN        ((uint16_t) 332u)
/**< Doppler FFT plan creation failed */

#define SP_ERR_DOPPLER_FFT_DESTROY     ((uint16_t) 333u)
/**< Doppler FFT plan destruction failed */

#define SP_ERR_DOPPLER_FFT_EXEC			((uint16_t) 334u)
// Target synthesis Errors

#define TGT_SYN_ERR_MEM_ALLOC          ((uint16_t) 340u)
/**< Target synthesis memory allocation failed */

#define TGT_SYN_ERR_MEM_COPY           ((uint16_t) 341u)
/**< Target synthesis memory copy failed */

#define TGT_SYN_ERR_KERNEL             ((uint16_t) 342u)
/**< Target synthesis kernel failed */

#define TGT_SYN_ERR_INVALID_MODE       ((uint16_t) 343u)
/**< Invalid mode selected for target synthesis */

// API Call Errors

#define SP_ERR_INVALID_MODE            ((uint16_t) 400u)
/**< Invalid mode selected */

/*
Use cudaCheckErrors(): It checks only the last CUDA error
	Use for : Kernel launches, cudaMemcpy, cudaDeviceSynchronize &
	anything async that doesn't return cudaError_t directly
*/

// Cuda Error check - referred from helper_cuda.h -- from Lokesh file
#define cudaCheckErrors(msg, sp_error_code) \
    if (!__cudaLastErrorCheck(msg, __FILE__, __func__, __LINE__)) return sp_error_code

static inline bool __cudaLastErrorCheck
(
    const char *errorMessage, 
    const char *file,
    const char *func,
    const int line
) {
  cudaError_t err = cudaGetLastError();

  if (err != cudaSuccess) {
    fprintf(stderr,
            "CUDA Error : %s(%d) :"
            " %s - %s : (%d) %s.\n",
            file, line, func, errorMessage, (int)(err),
            cudaGetErrorString(err));
    return false; // Modifying by PS so that running Backprojection logic doesn't exit, and return proper error codes to the upper logic (spCore or spAPI).
  }
  else
	{
		UNUSED(file); UNUSED(line); UNUSED(func); UNUSED(errorMessage);
		return true;
	}
}
#ifdef __cplusplus
} /* End of extern C */
 #endif /* #ifdef __cplusplus */


#endif /* SPERROR_H_ */

