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
 * \file    SP_API.h
 *
 * \brief   Back Projection module API header file
 *
 * This file contains the data structures related to Back Projection.
 * The Tx and Rx antenna plane is considered as YZ plane.
 * The Range and cross-range is considered along X and Y axis respectively.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a,19Jun25,lb  Created
 */

#ifndef SP_API_H
#define SP_API_H
#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */ 
 
#include "mainExtern.h"
//#include "VideoStreamer_API.h"

/*
 *====================
 * API declarations
 *====================
 */

/** **************************************************************************
 *  \brief:
 *     Initialize the SP module.
 *
 *  \b Description:
 *     This API initializes the module with neccesary memory in device 
 *     and creates time delay table for all range modes.
 *
 *  \param  NONE
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t	SP_initialize
(
	void
);

/** **************************************************************************
 *  \brief:
 *     Performs Back projection.
 *
 *  \b Description:
 *     This API performs the Back Projection with respective to grid pixels.
 *
 *  \param: h_bpSynthData		[OUT] Synthesised back projected data
 * 		    h_IQRecvData		[IN]  IQ receive data from RF
 * 			eRangeMode			[IN]  range mode to back project
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t	SP_API_BACKPROJ
( 
	RadarRange eRangeMode
);

/** **************************************************************************
 *  \brief:
 *     Performs Back projection.
 *
 *  \b Description:
 *     This API performs the Back Projection by taking descrete samples 
 * 	   within the min and max time delay ranges and interpolates to grid pixels,
 * 	   the sampling size is taken from arguments, default value is 1000 and max
 * 	   value is SP_MAX_SAMPLING_SIZE, more sampling size will give more precise 
 *     back projected data. Default sampling size is enough for normal mode. 
 *
 *  \param: h_bpSynthData		[OUT] Synthesised back projected data
 * 		    h_IQRecvData		[IN]  IQ receive data from RF
 * 			eRangeMode			[IN]  range mode to back project
 * 			samplingSize		[IN]  sampling size for time delay range. 
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t SP_API_FASTBACKPROJ
(
    RadarRange eRangeMode, 
    int samplingSize
);

/** **************************************************************************
 *  \brief:
 *     Computes the magnitude of the complex data.
 *
 *  \param: h_bpMagData			[OUT] Magnitude of back projected data.
 * 		    h_bpSynthData		[IN]  Synthesised back projected data.
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t SP_API_COMPUTE_MAGNITUDE ();

/** **************************************************************************
 *  \brief:
 *     perform global threshoding to filter noise.
 *
 *  \param: h_image				[IN] Image data which is magnitude of back projected data.
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t SP_API_GLOBAL_THRESHOLDING(float *globalThreshold);

/** **************************************************************************
 *  \brief:
 *     perform average of sum of neighbour pixels and itself.
 *
 *  \param: h_image				[IN] Image data which is magnitude of back projected data.
 *
 *  \return SP_SUCCESS  	 -	SP module initialization successful.
 *          SP_FAILURE      -  SP module initialization failed.
 */
uint16_t SP_API_MOV_AVG_FILTER();

uint16_t Normal_API();

void SP_Deinitialize();


#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif
/* End of file SP_API.h */
