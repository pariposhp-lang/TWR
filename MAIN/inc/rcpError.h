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
 * @file rcpError.h
 *
 * \brief RCP error header file.
 *
 * This file contains the errors related to entire RCP 
 * pipeline that are - General, PCIe data transfer related & 
 * SP related modules initialization (memory - allocation & 
 * copy )
 *
 * \author Sindhu
 *
 * \version 01a,18/07/2025 Created
 */


#ifndef RCP_ERROR_H
#define RCP_ERROR_H

#include <stdint.h> 

#ifdef __cplusplus
extern "C" {
#endif


#define RCP_SUCCESS 					((uint16_t)  0u)
#define RCP_SP_INIT_ERR					((uint16_t)  1u) 
#define RCP_DR_INIT_ERR					((uint16_t)  2u) 
// General Errors
#define RCP_ERR_UNKNOWN 				((uint16_t)  10u) 
#define RCP_ERR_INVALID_PARAM 			((uint16_t)  11u)
#define RCP_ERR_MEMORY_ALLOC			((uint16_t)  12u)

// SP Initialization Errors
#define RCP_ERR_SP_ALLOC 				((uint16_t)  100u) 
#define RCP_ERR_SP_EVENT_CREATE 		((uint16_t)  101u)
#define RCP_ERR_SP_HTAU_GEN				((uint16_t)  102u)	
#define RCP_ERR_SP_CUDA_INIT			((uint16_t)  103u)
#define RCP_ERR_SP_CH_SYNTH_MALLOC		((uint16_t)  104u)
#define RCP_ERR_SP_BP_IQ_MALLOC			((uint16_t)  105u)
#define RCP_ERR_SP_BP_MAG_MALLOC 		((uint16_t)  106u)
#define RCP_ERR_SP_THRESH_IMG_MALLOC	((uint16_t)  107u)

// SP Doppler Errors
#define RCP_ERR_DOPPLER_ALLOC 	((uint16_t)  200u)
#define RCP_ERR_DOPPLER_PLAN	((uint16_t)  201u)
#define RCP_ERR_DOPPLER_EXEC	((uint16_t)  202u)
#define RCP_ERR_DOPPLER_DESTROY	((uint16_t)  203u) 

// PCIe or Frame Handling (Future use)
//RCP_ERR_FRAME_DROP ((uint16_t)  400u);
//RCP_ERR_FRAME_TIMEOUT,
// #define RCP_MAIN_OPSTATUS_SP_ERR  (1U << 4) // Signal Processing module failed
//#define RCP_MAIN_OPSTATUS_DR_ERR (1U << 5) // Doppler Processing module failed

#ifdef __cplusplus
}
#endif /* #ifdef __cplusplus */

#endif /* End of _RCP_ERROR_H_ */

/* End of file rcpError.h */