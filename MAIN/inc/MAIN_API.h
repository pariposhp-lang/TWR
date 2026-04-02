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
 * \file    MAIN_RC.h
 * \author  Sindhu
 * \brief   Header file for the Radar Controller Main module (Core 0).
 * 
 * This file declares public functions and global variables used by MAIN_RC.c.
 */

#ifndef MAIN_API_H
#define MAIN_API_H

#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */ 
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>

#include "VideoStreamer_API.h"   // add this include
#include "spDefines.h"   // For config, mutex, semaphores
#include "mainExtern.h"      
#include "mainError.h"  
#include "REMOTE_API.h"

// Global status used externally
extern uint16_t main_rc_status;


/*
 *====================
 * API declarations
 *====================
 */
 
// Function Declarations
void remoteCallback(REMOTE_EN_SWITCH switchId, unsigned int val);
void mode_selection_menu(void);
void range_selection_menu(void);
int is_config_changed(RadarMode new_mode, 
					  RadarRange new_range,int new_num_targets);
                      //float new_target_ranges[], float new_target_angles[],float new_target_ele_angles[], 
void signal_handler(int sig);
static void request_shutdown(void);
int main(void);

/**
@} */  /* End of group MAIN_API */

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif  /* End of _MAIN_API_H_ */

/* End of file MAIN_API.h */

