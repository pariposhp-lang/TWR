/**
 * \file    mainDebugMsg.h
 *
 * \brief   RCP main module debug message header file
 *
 * This file contains the macros used to display the debug messages during the execution of RCP main module APIs and functions for main node.
 *
 * \author  Sindhuja
 * \version 01a, 18/07/2025  Created
 *
 */

#ifndef _MAIN_DEBUG_MSG_H_
#define _MAIN_DEBUG_MSG_H_
#ifdef __cplusplus
 extern "C" {
#endif

#include <stdio.h>
#include "debug_utils.h"
/**
 * \brief Macro to print debug string messages
 *
 * This macro is used to print any string message during the execution of
 * the MAIN module APIs and functions. 
 * Debug message printing can be enabled or disabled for 
 * 1. MAIN_DBG_ERROR_PRINT 
 * 2. MAIN_DBG_STATUS_PRINT
 *
 */
 
#define MAIN_DBG_STATUS_PRINT
#define MAIN_DBG_ERROR_PRINT

#define MAIN_PRINT_DBG_MSG(fmt, ...) \
    do { if (error_log_fp) fprintf(error_log_fp, "[MAIN_DBG] " fmt, ##__VA_ARGS__); \
         else fprintf(stderr, "[MAIN_DBG] " fmt, ##__VA_ARGS__); } while (0)

#define MAIN_PRINT_PERROR_MSG(msg) \
    do { if (error_log_fp) { fprintf(error_log_fp, "[PERROR] %s: %s\n", (msg), strerror(errno)); fflush(error_log_fp);} \
         else { fprintf(stderr, "[PERROR] %s: %s\n", (msg), strerror(errno)); } } while (0)

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */

#endif  /* End of _MAIN_DEBUG_MSG_H_ */

/* End of file mainDebugMsg.h */