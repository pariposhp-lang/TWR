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
 * \file    mainCore.h
 * \author  Sindhu
 * \brief   Header file for the Radar Controller Main core module.
 * 
 * This file RC initialization functions declarations.
 */

#ifndef _MAIN_CORE_H_
#define _MAIN_CORE_H_
#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */

#include <stdint.h>
#include "rcpError.h"
#include "mainError.h"

/*
 *=========================
 * Function implementations
 *=========================
 */
  
uint16_t mainRCPInitialize();

uint16_t mainRCPDeinitialize();


#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */
#endif /* _MAIN_CORE_H_ */



