/**
 * \file    mainExtern.h
 *
 * \brief   RCP main extern header file 
 *
 * This file contains extern declarations of global variables 
 * used in RCP main module.
 *
 * \author  Sindhuja
 *
 * \version 01a, 18/07/2025  Created
 */

#ifndef _MAIN_EXTERN_H_
#define _MAIN_EXTERN_H_

#ifdef __cplusplus
 extern "C" {
#endif

/*
 *====================
 * Includes
 *====================
 */
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
/*
 *====================
 * Extern variables
 *====================
 */
 // Enum definitions for radar modes and range settings
//typedef enum {MODE_NORMAL = 0, MODE_TRACKING, MODE_DOPPLER,  MODE_STANDBY} RadarMode; // MODE_BITE
typedef enum {MODE_STANDBY = 0, MODE_NORMAL, MODE_TRACKING, MODE_DOPPLER} RadarMode; // MODE_BITE
typedef enum {RANGE_4M, RANGE_8M, RANGE_20M} RadarRange ;

/*
 *====================
 * Structures
 *====================
 */
typedef struct {
	RadarMode mode;
	RadarRange range;
	int updated; // flag for updates
} RadarConfig;
// Global configuration and control
extern RadarConfig config;
extern pthread_mutex_t config_mutex; 
/*
 *====================
 * Semaphores
 *====================
 */
// Synchronization semaphores
//extern sem_t sem_start_Rx; 
/**<to control PCIe data transfer (sem_stop_Rx - removed)*/
//extern sem_t sem_Rx_next ; 
/**< to signal core5 or PCIe for start receiving next frame */

/*
 *====================
 * RC operation status variables
 *====================
 */
extern uint16_t gu32RCPOpStatus;
 /**< RCP operation status */
// gu32RCPOpStatus allows the system to continue running in a degraded state for warnings and non-blocking failures

//extern volatile int terminate_flag;
#ifdef __cplusplus
    }
#endif /* #ifdef __cplusplus */

#endif  /* End of _MAIN_EXTERN_H_ */

/* End of file mainExtern.h */