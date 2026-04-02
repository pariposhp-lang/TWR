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
 * \file    mainCore.c
 * \author  Sindhu
 * \brief  It contains all RC initialization functions 
 */

/*
 *====================
 * Includes
 *====================
 */

#include "mainCore.h"
#include <stdint.h> 
#include <stdio.h>

#include "spAPI.h"
#include "DR_API.h"

#include "mainError.h"
#include "rcpError.h"
#include "mainDebugMsg.h"
// #include "mainExtern.h" // if needed gu32RCPOpStatus


/*
 *====================
 * Global variables
 *====================
 */
//uint16_t gu32RCPOpStatus = 0; // defined in mainExtern.h

/*
 *=========================
 * Function implementations
 *=========================
 */
 
 /** **************************************************************************
 * \n \brief This function shall initialize all the modules that are present 
 * on the respective Main node and shall update the RCP operation status 
 * flag on error in the initialization process. Initialization of Main preceeds any other activity in the system.  
 *
 * Note :-
 * only Backprojection & doppler mode initialization is done for now
 *             
 * \return
 * \n      RCP_SUCCESS           - Success.
 * \n      RCP_DR_INIT_ERR      - Initialization failed.
 * \n      RCP_SP_INIT_ERR      - Initialization failed.
 *
 */

uint16_t mainRCPInitialize()
{
    uint16_t u16ReturnValue = RCP_SUCCESS; 
// Normal Mode 
#ifdef MAIN_DBG_STATUS_PRINT
    MAIN_PRINT_DBG_MSG("Normal Mode Initialization. \n");
#endif

    u16ReturnValue = SP_initialize();
    if (RCP_SUCCESS != u16ReturnValue)
    {
#ifdef MAIN_DBG_ERROR_PRINT
        MAIN_PRINT_DBG_MSG("SP_initialize failed : 0x%x \n", u16ReturnValue);
#endif
		return RCP_SP_INIT_ERR;
    }
#ifdef MAIN_DBG_STATUS_PRINT
    else
    {
        MAIN_PRINT_DBG_MSG("Normal Mode initialization is completed. \n");
    }
#endif
// Doppler Mode
#ifdef MAIN_DBG_STATUS_PRINT
    MAIN_PRINT_DBG_MSG("Doppler Mode Initialization. \n");
#endif

    u16ReturnValue = doppler_initialize();
    if (RCP_SUCCESS != u16ReturnValue)
    {
#ifdef MAIN_DBG_ERROR_PRINT
        MAIN_PRINT_DBG_MSG("doppler_initialize failed : 0x%x \n", u16ReturnValue);
#endif
		return RCP_DR_INIT_ERR;
    }
#ifdef MAIN_DBG_STATUS_PRINT
    else
    {
        MAIN_PRINT_DBG_MSG("Doppler Mode initialization is completed. \n");
    }
#endif

    return u16ReturnValue; 
}

uint16_t mainRCPDeinitialize()
{
    //MAIN_PRINT_DBG_MSG("Cleaning up. \n");
	SP_Deinitialize();
	printf("RCP Deinitialized\n");
    doppler_cleanup(); 
	printf("Doppler Deinitialized\n");
    return RCP_SUCCESS;
}


