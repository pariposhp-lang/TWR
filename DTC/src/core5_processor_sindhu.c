/**
 * \file core5_processor.h
 *
 * \brief Receive PCIe Data or Target Synthesis.
 *
 * Notes : Fills shared_rx_buffer.input_IQ_buffer with either PCIe real-time data (if connected) or synthesized data (in dummy RC)
 *
 * \author Sindhu
 *
 * \version 01a,11/06/2025 Created
 * \version 02, 09/09/2025 - modifying to create satitic target along with moving one for testing B.S
 */

#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>

#include "core5_processor.h"
#include "target_synthesizer.h"
#include "spGlobals.h"
#include "spError.h"
#include "mainExtern.h" // for extern structures & semaphores
#include "mainDebugMsg.h"

#include "PCIe_Module.h"

#define MAIN_DBG_STATUS_PRINT

#define Tgt_synthesis // to synthesize targets. undefine this and add PCIe data handling block for real scenario
#define BGREMOVAL_TEST
#define BGTEST_FRAMES 90
// Wait on a semaphore but wake periodically to check SP_TERMINATE_FLAG.
// Returns 0 on semaphore acquired,
//         1 if terminate requested,
//        -1 on other error (prints perror).

// TEST
int DTC_Count = 0;

static int wait_sem_or_terminate(sem_t *sem, volatile int *term_flag, int timeout_ms)
{
	while (1)
	{
		if (*term_flag)
			return 1;

		struct timespec ts;
		if (clock_gettime(CLOCK_REALTIME, &ts) != 0)
		{
			perror("clock_gettime");
			return -1;
		}
		long nsec = ts.tv_nsec + (long)timeout_ms * 1000000L;
		ts.tv_sec += nsec / 1000000000L;
		ts.tv_nsec = nsec % 1000000000L;

		if (sem_timedwait(sem, &ts) == 0)
			return 0;
		if (errno == ETIMEDOUT || errno == EINTR)
		{
			// loop again so we can re-check *term_flag
			continue;
		}
		perror("sem_timedwait");
		return -1;
	}
}

uint16_t update_device_IQ_buffer(void)
{
	// printf("INSIDE update_device_IQ_buffer function... \n");

	cudaMemcpy(d_IQRecvData, shared_rx_buffer.input_IQ_buffer, SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT * sizeof(float2), cudaMemcpyHostToDevice);

	// print shared_rx_buffer.input_IQ_buffer for debugging
	//  for (int i = 0; i < 10; i++) {
	//  	printf("shared_rx_buffer.input_IQ_buffer[%d]: %f + j%fi\n", i, shared_rx_buffer.input_IQ_buffer[i].x, shared_rx_buffer.input_IQ_buffer[i].y);
	//  }

	cudaCheckErrors("cudaMemcpy failed for d_IQRecvData", SP_ERR_MEM_COPY);
	return SP_SUCCESS;
}

void *PCIe_DataRx_Task(void *arg)
{
	(void)arg;
	int wr = wait_sem_or_terminate(&sem_start_Rx, &SP_TERMINATE_FLAG, 200); // Start trigger for first run after config change from standby
	if (wr != 0)
		return NULL;

	while (!SP_TERMINATE_FLAG)
	{
		// If mode was updated mid-loop, sem_start_Rx will not be posted again
		// So continue looping here to re-check updated config

		pthread_mutex_lock(&config_mutex);
		RadarMode mode = config.mode;
		pthread_mutex_unlock(&config_mutex);

		// Exit loop if in STANDBY
		if (mode == MODE_STANDBY)
			break;

#ifdef Tgt_synthesis
		if (mode == MODE_DOPPLER)
		{
			for (int frame_id = 0; frame_id < SP_DOPPLER_FFT_LENGTH; ++frame_id)
			{
				// Check for config update or termination
				pthread_mutex_lock(&config_mutex);
				int should_break = (SP_TERMINATE_FLAG || config.mode != MODE_DOPPLER || config.updated);
				pthread_mutex_unlock(&config_mutex);
				if (should_break)
					break;
				// Tgt data generation:
				pthread_mutex_lock(&shared_rx_buffer.lock);
				synthesize_targets(shared_rx_buffer.input_IQ_buffer,
								   SP_NUM_TARGETS, SP_TARGET_RANGES, SP_TARGET_ANGLES, SP_TARGET_ELE_ANGLES,
								   frame_id, MODE_DOPPLER);

				update_device_IQ_buffer();
				pthread_mutex_unlock(&shared_rx_buffer.lock);

				sem_post(&shared_rx_buffer.sem_data_ready); // Notify mainCore
				wr = wait_sem_or_terminate(&sem_Rx_next, &SP_TERMINATE_FLAG, 200);
				if (wr != 0)
					break;

				// sem_wait(&sem_Rx_next);   // Wait for Core 1 - DISP CORE hence also wait indirectly for Core 4 to complete processing
			}
		}
		else if (mode == MODE_NORMAL)
		{
#ifdef BGREMOVAL_TEST
			for (int frame_id = 0; frame_id < BGTEST_FRAMES; ++frame_id)
			{
				/*
				 * Timeline (t = frame_id):
				 *   0..29 : baseline  (static furniture only)
				 *  30..59 : occlusion (moving human overlaps furniture patch)
				 *  60..89 : recovery  (human gone; furniture visible again)
				 */

				pthread_mutex_lock(&shared_rx_buffer.lock);
				synthesize_targets(shared_rx_buffer.input_IQ_buffer,
								   SP_NUM_TARGETS, SP_TARGET_RANGES, SP_TARGET_ANGLES, SP_TARGET_ELE_ANGLES,
								   frame_id, MODE_NORMAL);

				update_device_IQ_buffer();
				pthread_mutex_unlock(&shared_rx_buffer.lock);

				sem_post(&shared_rx_buffer.sem_data_ready);

				wr = wait_sem_or_terminate(&sem_Rx_next, &SP_TERMINATE_FLAG, 200);
				if (wr != 0)
					break;

				// sem_wait(&sem_Rx_next);
				//  sem_wait(&sem_frame_displayed);
			}
#endif
#ifndef BGREMOVAL_TEST
			pthread_mutex_lock(&shared_rx_buffer.lock);
			synthesize_targets(shared_rx_buffer.input_IQ_buffer,
							   SP_NUM_TARGETS, SP_TARGET_RANGES, SP_TARGET_ANGLES, SP_TARGET_ELE_ANGLES,
							   0, MODE_NORMAL);
			update_device_IQ_buffer();
			pthread_mutex_unlock(&shared_rx_buffer.lock);

			sem_post(&shared_rx_buffer.sem_data_ready);

			wr = wait_sem_or_terminate(&sem_Rx_next, &SP_TERMINATE_FLAG, 200);
			if (wr != 0)
				break;
			// sem_wait(&sem_Rx_next);
			//  sem_wait(&sem_frame_displayed);
#endif
		}

		else if (mode == MODE_TRACKING)
		{

			static float updated_range[MAX_TARGETS] = {0}; // in m. It will be initialized once & holds updated value becoz of static variable
			static float angle[MAX_TARGETS] = {0};		   // in degrees -- it gets converted to radians inside synthesize_targets
			static float angle_step[MAX_TARGETS] = {0.5f}; // in deg

			float v = 30.0f; // cm/sec
			// float t_slow = 0.1;

			int TR_Range_Angle_flag = 0;

			pthread_mutex_lock(&config_mutex);
			if (config.updated)
			{
				TR_Range_Angle_flag = 1;
				for (int k = 0; k < SP_NUM_TARGETS; ++k)
				{
					updated_range[k] = SP_TARGET_RANGES[k];
					angle[k] = SP_TARGET_ANGLES[k];
				}
			}
			pthread_mutex_unlock(&config_mutex);

			if (!TR_Range_Angle_flag)
			{ // resetting the values - only if config wasn't updated
				for (int k = 0; k < SP_NUM_TARGETS; ++k)
				{
					if (updated_range[k] > 20.0f)
					{
						updated_range[k] = SP_TARGET_RANGES[k];
						angle[k] = SP_TARGET_ANGLES[k];
					}
				}
			}

			pthread_mutex_lock(&shared_rx_buffer.lock);
			synthesize_targets(shared_rx_buffer.input_IQ_buffer,
							   SP_NUM_TARGETS, updated_range, angle, SP_TARGET_ELE_ANGLES,
							   0, 3); // mode 3 for tracking

			update_device_IQ_buffer();
			pthread_mutex_unlock(&shared_rx_buffer.lock);

			// for (int k = 0; k < SP_NUM_TARGETS; ++k)
			// {
			// 	printf("Track[%d] : Range = %.2f m | Angle = %.1f deg\n", k, updated_range[k], angle[k]);
			// }

			for (int k = 0; k < SP_NUM_TARGETS; ++k)
			{
				updated_range[k] += v * t_slow;
				angle[k] += angle_step[k]; // i want to fix the step independently

				if (angle[k] > 45.0f || angle[k] < -45.0f)
					angle_step[k] *= -1; // Zig-zag path
			}

			sem_post(&shared_rx_buffer.sem_data_ready);
			wr = wait_sem_or_terminate(&sem_Rx_next, &SP_TERMINATE_FLAG, 200);
			if (wr != 0)
				break;
			// sem_wait(&sem_Rx_next); // sem_wait(&sem_frame_displayed);
		}
#else
// PCIe data reception logic should go here for real system
#if 0
		if (DTC_Count == 0)
		{
			// Find the PCIe device and map its resource
			if (DTC_Init() != EXIT_SUCCESS)
				printf("PCIe Init Failed\n");

			uint32_t PCIeTest = DTC_GetPcieTest();
			if (PCIeTest == 0xA5A5A5A5)
				printf("PCIe Interface Functional: 0x%08x\n", PCIeTest);
			else
				printf("PCIe Interface Not Functional : 0x%08x\n", PCIeTest);

			printf("FPGA Version      : 0x%08x\n", DTC_GetFpgaVersion());
			printf("Cage ID           : 0x%08x\n", DTC_GetCageId());
			printf("Hardware Revision : 0x%08x\n", DTC_GetHardwareRevision());
			printf("PCIe Link Up      : 0x%08x\n", DTC_GetPcieLinkUp());
			printf("Board Temperature : %u\n", DTC_GetBoardTemperature());

			printf("Setting mode select (mode=1, highPen=0)...\n");
			DTC_SetModeSelect(1, 0);

			printf("Starting capture...\n");
			DTC_PcieStartCapture();

			int Capture_Done = DTC_GetWriteStatus();
			if (Capture_Done & 0x1)
			{
				printf("Capture Started Successfully.\n");
				printf("Capture Status Register: 0x%08x\n", Capture_Done);
				for (int tx = 0; tx < 7; ++tx)
				{
					if (Capture_Done & (1 << tx))
					{
						printf("Tx%d is busy or completed.\n", tx + 1);
					}
				}
			}
			else
				printf("Capture Not Started.\n");

			DTC_Count++;
		}
#endif

		// PCIe data reception logic for real system
		pthread_mutex_lock(&shared_rx_buffer.lock);

		// Read PCIe data from BRAM and copy to input_IQ_buffer
		size_t iq_data_size = SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT * sizeof(float2);

		int bram_read_status = DTC_ReadBramData(shared_rx_buffer.input_IQ_buffer, iq_data_size, IQ_OUTPUT_BRAM_PHYS);
		if (bram_read_status != 0)
		{
			fprintf(stderr, "Error reading BRAM data\n");
		}

		update_device_IQ_buffer();
		// Chnage this to Actual Variable

		pthread_mutex_unlock(&shared_rx_buffer.lock);

		// Notify mainCore that data is ready
		sem_post(&shared_rx_buffer.sem_data_ready);

		// Wait for next frame or termination
		wr = wait_sem_or_terminate(&sem_Rx_next, &SP_TERMINATE_FLAG, 200);
		if (wr != 0)
			break;

#endif
		// usleep(1000);  // 1 ms pause if needed between checks // CHK & REMOVE LATER
	}

	return NULL;
}
