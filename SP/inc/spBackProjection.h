/*****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|                Copyright 2014 Mistral Solutions Pvt Ltd.               |**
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
 * \file spBackProjection.h
 *
 * \brief SP back projection kernel function header file.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 27 June,2025,lb Created
 *
 */

#pragma once

/*
 *====================
 * Includes
 *====================
 */ 

#include "spTypedef.h"


#ifndef SP_BP_H_
#define SP_BP_H_

#ifdef __cplusplus
 extern "C" {
#endif

/* 
 * Calculate and generates time delay table in 1D array,
 * the order is z-point per y-point per x-point per channel(per Tx per Rx).
 */

uint16_t spGenerateHtauDataGpu // Modified by PS
(
    HtauDataTable d_htauTable,
    RangeModeData rangeData,
    AntennaPosition antennaPos
);

uint16_t spSynthesisGpu
(
    Complex *d_chSynthesisData, 
    Complex *d_IQRecvData, 
    HtauDataTable d_htauTable
);


uint16_t spSumChSynthDataGpu
(
    Complex *d_bpSynthData, 
    Complex *d_chSynthesisData, 
    int totalChannels
);

uint16_t spCalcMagnitudeGpu
(
    float   *d_magnitude, 
    Complex *d_complexData
);

uint16_t spFastSynthesisGpu
(
    Complex *d_chSynthesisData, 
    Complex *d_IQRecvData, 
    HtauDataTable d_htauTable, 
    int samplingSize
);

uint16_t spFastSynthInterpolateGpu
( 
    Complex *d_bpSynthData, 
    Complex *d_chSynthesisData, 
    HtauDataTable d_htauTable, 
    int samplingSize
);

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif
/* End of file */
