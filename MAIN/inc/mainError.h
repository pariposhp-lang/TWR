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
 * \file    mainError.h
 *
 * \brief   RCP main module error code header file
 *
 * This file contains the module errors that are specific to * MAIN_RC) related to - thread creation, semaphore & config 
 * Note : Using uint16_t for error codes to balance memory 
 * efficiency and modular error encoding.
 * uint8_t is too limited for module-wise separation. 
 * uint32_t is excessive for our needs.

 * \author  Sindhuja
 *
 * \version 01a, 18/07/2025
 *
 */
 
#ifndef _MAIN_ERROR_H_
#define _MAIN_ERROR_H_

#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */
 
#include <stdint.h> 


/*
 *====================
 * Defines
 *====================
 */

#define MAIN_SUCCESS                   ((uint16_t) 0u)   
/**< Operation successful */

#define MAIN_ERR_THREAD_CORE1			((uint16_t) 301u) 
/**< Core1 thread creation failed */
#define MAIN_ERR_THREAD_CORE4			((uint16_t) 302u) 
/**< Core4 thread creation failed */
#define MAIN_ERR_THREAD_CORE5         	((uint16_t) 303u) 
/**< Core5 thread creation failed */

#define MAIN_ERR_SEM_CREATE           	((uint16_t) 310u) 
/**< Semaphore creation failed */

#define MAIN_ERR_CONFIG_INIT          	((uint16_t) 320u) 
/**< Configuration init failed (init_globals,)*/
#define MAIN_ERR_OPSTATUS_SP          	((uint16_t) 321u) 
/**< Signal Processing (SP) error */
#define MAIN_ERR_OPSTATUS_DR          	((uint16_t) 322u) 
/**< Doppler module error */


#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */
#endif  /* End of _MAIN_ERROR_H_ */
/* End of file mainError.h */