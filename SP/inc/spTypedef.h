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
 * \file    spTypedef.h
 *
 * \brief   SP module typedefs header file
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a,27 June,2025,lb  Created
 * \ modified by Sindhuja on 22/07/2025
 */

#ifndef SP_TYPEDEF_H_
#define SP_TYPEDEF_H_

#ifdef __cplusplus
 extern "C" {
#endif

/*=====================
 * includes
 *=====================*/
#include "spDefines.h"

/*
 *====================
 * Structures
 *====================
 */

/**
 * \brief Coordinate data type.
 *
 */
typedef struct
{
    float x;
    float y;
    float z;
    
} Coordinates;

/**
 * \brief Complex data type.
 *
 */
typedef struct
{
    float x;
    float y;
    
} Complex;


/**
 * \brief Tx and Rx Antenna Coordinate data w.r.t radar device plane
 *
 */
typedef struct
{
    // Transmit (Tx) antenna positions
    Coordinates tx[SP_ANTENNAS_TX];

    // Receive (Rx) antenna positions
    Coordinates rx[SP_ANTENNAS_RX];

    // Total number of Transmit (Tx) antennas
    //int numTx = SP_ANTENNAS_TX; // This is not allowed inside a C struct so modified by PS
	int numTx;
	
    // Total number of Receive (Rx) antennas
    //int numRx = SP_ANTENNAS_RX; // This is not allowed inside a C struct
	int numRx;
} AntennaPosition;

/**
 * \brief GPU device pointer to time delay data of w.r.t Tx and Rx antenna position 
 *
 */
typedef struct
{
    float *tx;  /* pointers to GPU device memory */
    float *rx;  /* pointers to GPU device memory */
    float maxTimeDelay;
    float minTimeDelay;
}HtauDataTable;

/**
 * \brief Resolution(cm/unit) data for x,y,z w.r.t range mode 
 *
 */
typedef struct 
{   
    Coordinates resolution;
    Coordinates startPos;
    Coordinates endPos;

#ifdef __CUDACC__
    __host__ __device__ inline Coordinates getCoordinates(uint3 pixelIdx)
    {
        Coordinates gridPnt;
        
        gridPnt.x = (pixelIdx.x * resolution.x) + startPos.x;
        gridPnt.y = (pixelIdx.y * resolution.y) + startPos.y;
        gridPnt.z = (pixelIdx.z * resolution.z) + startPos.z;
    
        return gridPnt;
    }
#endif

}RangeModeData;

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif
/* End of file spTypedef.h */
