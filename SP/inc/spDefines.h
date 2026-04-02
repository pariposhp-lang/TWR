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
 *  \file  spDefines.h
 *  \brief All compile-time constants and definitions related to SP
 *  \created on 01-Jul-2025
 *  \author Lokesh Bankuru
 * 	Modified : Sindhu on 18-07-2025
 */
#ifndef SP_DEFINES_H_
#define SP_DEFINES_H_

#ifdef __cplusplus
 extern "C" {
#endif

/*===================
 *BackProjection macros
 *===================*/

#define C 3e8
#define PI 3.14159265358979f
#define TWO_PI                          (6.283185307f)

#define TWR_RANGE_MODES                 (3)
#define SP_FREQ_START_GHZ               (1.000f)      /* in GHz */
#define SP_FREQ_STEP_SIZE_GHZ           (0.00625f)
#define SP_FREQ_STEP_COUNT              (481) // Replace NF 

#define SP_ANTENNAS_TX                  (7) // Replace NUM_TX 
#define SP_ANTENNAS_RX                  (7) // Replace NUM_RX 
#define SP_TOTAL_CHANNELS               (SP_ANTENNAS_TX * SP_ANTENNAS_RX)			// Replace NUM_CH

// Following are for 400 x 300 image
#define SP_GRID_PIXELS_X                (400) // Replace FRAME_WIDTH
#define SP_GRID_PIXELS_Y                (300) // Replace FRAME_HEIGHT
#define SP_GRID_PIXELS_Z                (1)
#define SP_GRID_SIZE                    (SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y)    // Replace SP_MAX_PIXELS

#define SP_MAX_SAMPLING_SIZE            (10000)
/*< for fast BackProjection */


/*
 * RADAR SCANNING PARAMETER
 *@{ 
 */
/*
 * Distance range in different modes of range in cm 
 * w.r.t origin at center of RADAR DEVICE.
 */
#define SP_MODE_0_RANGE_CM         (400.0f)
#define SP_MODE_0_CROSS_RANGE_CM   (300.0f)
#define SP_MODE_0_HEIGHT_CM        (0.0f)

#define SP_MODE_1_RANGE_CM         (800.0f)
#define SP_MODE_1_CROSS_RANGE_CM   (600.0f)
#define SP_MODE_1_HEIGHT_CM        (0.0f)

#define SP_MODE_2_RANGE_CM         (2000.0f)
#define SP_MODE_2_CROSS_RANGE_CM   (1200.0f)
#define SP_MODE_2_HEIGHT_CM        (0.0f)

/* 
 * Starting and ending positions data to backproject.
 */
#define SP_MODE_0_START_POS_X      (1.0f)
#define SP_MODE_0_START_POS_Y      (-SP_MODE_0_CROSS_RANGE_CM/2)
#define SP_MODE_0_START_POS_Z      (0.0f)

#define SP_MODE_1_START_POS_X      (1.0f)
#define SP_MODE_1_START_POS_Y      (-SP_MODE_1_CROSS_RANGE_CM/2)
#define SP_MODE_1_START_POS_Z      (0.0f)

#define SP_MODE_2_START_POS_X      (1.0f)
#define SP_MODE_2_START_POS_Y      (-SP_MODE_2_CROSS_RANGE_CM/2)
#define SP_MODE_2_START_POS_Z      (0.0f)

#define SP_MODE_0_END_POS_X        (SP_MODE_0_START_POS_X + SP_MODE_0_RANGE_CM)
#define SP_MODE_0_END_POS_Y        (SP_MODE_0_START_POS_Y + SP_MODE_0_CROSS_RANGE_CM)
#define SP_MODE_0_END_POS_Z        (SP_MODE_0_START_POS_Z + SP_MODE_0_HEIGHT_CM)

#define SP_MODE_1_END_POS_X        (SP_MODE_1_START_POS_X + SP_MODE_1_RANGE_CM)
#define SP_MODE_1_END_POS_Y        (SP_MODE_1_START_POS_Y + SP_MODE_1_CROSS_RANGE_CM)
#define SP_MODE_1_END_POS_Z        (SP_MODE_1_START_POS_Z + SP_MODE_1_HEIGHT_CM)

#define SP_MODE_2_END_POS_X        (SP_MODE_2_START_POS_X + SP_MODE_2_RANGE_CM)
#define SP_MODE_2_END_POS_Y        (SP_MODE_2_START_POS_Y + SP_MODE_2_CROSS_RANGE_CM) 
#define SP_MODE_2_END_POS_Z        (SP_MODE_2_START_POS_Z + SP_MODE_2_HEIGHT_CM)
/* @} */

/*===================
 *Normal mode macros
 *===================*/

#define SP_THRESHOLD (0.001) /**< Threshold -40db for static human */ // NOT using right now
#define	SP_MAX_ITERATION (20)/**< Maximum iterations in Global threshold computation */

// --- Background subtraction (BS) params ---
#define SP_BS_FRAME_CNT   20        // length of the ring buffer
#define SP_BS_K           4.0f      // sigma multiplier
#define SP_BS_TAU         0.05f     // additive floor (5% of scale)
#define SP_BS_WARMUP 	  20

/*===================
 *Doppler mode macros
 *===================*/
#define PRF 10 // Hz
#define t_slow 0.1 // sec
//#define Doppler_skirt 4 
#define MAX_TARGETS 500 // changed to 100 to generate static furniture
#define NUM_DOPPLER_FRAMES 128 // without 0 padding
#define PCIe_width 64 // (32 I + 32 Q)
#define DR_MAX_VALID_PIXELS (SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y / 4)  // Conservative upper bound: 25% active

// Doppler FFT function parameters :
							
#define	SP_DOPPLER_FFT_LENGTH	(128)
/**< Doppler processing FFT length including zero padding*/
#define	SP_MAX_DOPPLER_FRAMES	(128) // 90 earlier
/**< Maximum frames to be considered for FFT			*/
#define NUM_PATCH_FRAMES 10
/**< Num of minimum patches for doppler pixel extraction input 					*/
#define	SP_DOPPLER_THRESHOLD	(0.75f)
#define SP_DOPPLER_THRESHOLD_CNT (5)
/**< Num of frames pixel value must cross average threshold value while extracting mask */
#define SP_DOPPLER_THRESHOLD_AVG (0.75f)


#define BIN_RESP_MIN 2
/**< Respiration bin minimum  					*/
#define BIN_RESP_MAX 6
/**< Respiration bin maximum  					*/
#define BIN_HEART_MIN 10
/**< Heart bin minimum  						*/
#define BIN_HEART_MAX 25 // changed from 22 to 25
/**< Heart bin maximum  					*/


// --- Detection thresholds (POWER domain)
#define MAG_THRESH_RESP_PWR   1e-6f   // absolute power floor (effectively very permissive)
#define MAG_THRESH_HEART_PWR  1e-6f

// Peak-to-mean (in-band) ratios in POWER domain:
#define RATIO_RESP_THR        3.0f    // ~4.8 dB
#define RATIO_HEART_THR       4.0f    // ~6.0 dB
#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */
#endif /* SP_DEFINES_H_ */
