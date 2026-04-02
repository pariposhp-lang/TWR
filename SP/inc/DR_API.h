
/**
 *  \file  DR_API.h
 *
 *  Created on: 18/07/2025
 *  Author: Sindhu
 */
 
#ifndef DR_API_H_
#define DR_API_H_

#ifdef __cplusplus
 extern "C" {
#endif

#include <stdint.h>
//#include "VideoStreamer_API.h"

uint16_t run_doppler_api(int* out_valid_pixel_count);
/** **************************************************************************
 *  \n \brief API for the initialization of the Doppler module.
 *
 *  \n
 *  \b Description:
 *
 *     This API initializes the Doppler module.
 *
 *  \n
 *  \param  NONE
 *
 *  \n
 *  \retval RCP_SUCCESS  	 -	DR module initialization successful.
 *  \retval RCP_FAILURE      -  DR module initialization failed.
 */
uint16_t doppler_initialize(void);

/** **************************************************************************
 *  \n \brief API for the cleanup of the Doppler module.
 *
 *  \n
 *  \b Description:
 *
 *     This API cleanup the Doppler module.
 *
 *  \n
 *  \param  NONE
 *
 *  call cleanup_doppler_buffers :
	During Core 4 shutdown or system exit.
	When switching modes and don’t need Doppler anymore.
	Or once at the end of Doppler mode processing.
*/
void doppler_cleanup(void);

#ifdef __cplusplus
} /* End of extern C */
#endif /* #ifdef __cplusplus */


#endif /* DR_API_H_ */