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
 * \file    dataLog.h
 *
 * \brief   API calls to save the Data.
 *
 * This file contains the function call to save the data to view or analyse.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 30 June,2025,lb  Created
 */

#ifndef DATA_LOG_H_
#define DATA_LOG_H_

/*
 *====================
 * Includes
 *====================
 */ 
 
#ifdef __cplusplus
extern "C" {
#endif

#pragma once

#include <stddef.h>   // size_t
#include <stdint.h>   // uint16_t


/*
 *====================
 * API declarations
 *====================
 */

/** **************************************************************************
 *  \n \brief This function save the given data to png image file 
 *            in image folder.
 *  
 *  \n \return NONE
 */
void saveImage
(
    const char * filename, 
    float * imageData, 
    uint16_t rowSize,  
    uint16_t colSize,
    int addTimeStamp);

/** **************************************************************************
 *  \n \brief This function save the given data in bin file.
 *  
 *  \n \return NONE
 */
void saveDataToBin
(
    const char * filename, 
    const float * dataPtr, 
    size_t dataSize,
    int addTimeStamp);

#ifdef __cplusplus
}
#endif

#endif