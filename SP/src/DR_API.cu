//#include <cuda.h>
#include <cuda_runtime.h>
#include <cufft.h>
#include <stdint.h>
#include <math.h>

#include "DR_API.h"
#include "mainExtern.h"
#include "mainCore.h"
#include "VideoStreamer_API.h"
#include "spGlobals.h"
#include "spDefines.h"
#include "spError.h"
#include "rcpError.h"
#include "spTypedef.h"
#include "dataLog.h"

#define save_interim_outputs

/*
 *====================
 * Global variable.
 *====================
 */
 // Global device pointers - allocated once

uint8_t* d_patch_mask = nullptr;
cufftComplex* d_pixel_series = nullptr;
float* d_magnitude_output = nullptr; 

int *d_pixel_count = NULL ;
int *d_valid_lin = NULL;

uint8_t *d_resp_flags = NULL ;
uint8_t *d_heart_flags = NULL ;
float *d_ratio_resp = NULL ;
float *d_ratio_heart = NULL ;

float *d_win = nullptr;      // Hann window

float *h_DR_flag_mask = nullptr;
//******************* Doppler Kernels************************** 
 /* Kernel 1:extract_patch_mask ()
	
	Extract patch mask using real-valued NUM_PATCH_FRAMES input frames
	
	Loop over first NUM_PATCH_FRAMES frames (NUM_PATCH_FRAMES, typically 4).

	For each pixel (x, y), count how many times its value exceeds SP_DOPPLER_THRESHOLD (e.g., 0.15).

	If the pixel is above threshold in at least 2 out of NUM_PATCH_FRAMES frames & avg value is greater than threshold, it’s marked as foreground
 */
 
// Kernel 1: Extract patch mask from NUM_PATCH_FRAMES (10) real-valued frames
__global__ void extract_patch_mask(const float* input_frames, uint8_t* patch_mask) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= SP_GRID_PIXELS_X || y >= SP_GRID_PIXELS_Y) return;

    int count = 0;
	float sum = 0.0f;
    for (int f = 0; f < NUM_PATCH_FRAMES; ++f) {
        float val = input_frames[f * SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y + y * SP_GRID_PIXELS_X + x];
		sum += val;
        if (val > SP_DOPPLER_THRESHOLD) count++;
    }
	float avg = sum / NUM_PATCH_FRAMES;
    patch_mask[y * SP_GRID_PIXELS_X + x] = (avg > SP_DOPPLER_THRESHOLD_AVG && count >= SP_DOPPLER_THRESHOLD_CNT); 
}

/* Kernel 2:
prepare_doppler_fft_input : Prepare Doppler FFT input using complex IQ backprojection data
 input_iq : flattened array of shape 128 x 400 x 100 & patch mask of 400 x 100
 output : pixel_series with valid pixels & pixel_count showing num of valid_pixels
 
*/
// Kernel 2: Extract complex IQ series (slow-time) from patch pixels
__global__ void prepare_doppler_fft_input(
    const cufftComplex *input_iq, const uint8_t *patch_mask,
    cufftComplex *pixel_series, int *pixel_count, int *valid_lin ) {

    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= SP_GRID_PIXELS_X || y >= SP_GRID_PIXELS_Y) return;

    if (patch_mask[y * SP_GRID_PIXELS_X + x] == 0) return;

    int pixel_idx = atomicAdd(pixel_count, 1);  // Unique ID per valid pixel
	
	if (pixel_idx >= DR_MAX_VALID_PIXELS) {
		atomicSub(pixel_count, 1);
		return;
	}

	valid_lin[pixel_idx] = y * SP_GRID_PIXELS_X + x;

    for (int f = 0; f < NUM_DOPPLER_FRAMES; ++f) {
        int offset = f * SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y + y * SP_GRID_PIXELS_X + x;
        pixel_series[pixel_idx * NUM_DOPPLER_FRAMES + f] = input_iq[offset];
    }
}
// Kernel 3 : Compute magnitude
__global__ void compute_doppler_magnitude_kernel(
    const cufftComplex* fft_output,
    float* magnitude_output,
    int total_elements) {

    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= total_elements) return;

    float real = fft_output[idx].x;
    float imag = fft_output[idx].y;
    magnitude_output[idx] = sqrtf(real * real + imag * imag);
}

// Kernel 4 : Peak extraction in interested doppler range
// Output: resp_flags[idx] = 1 if respiration signal detected
//         heart_flags[idx] = 1 if heart signal detected


__global__ void detect_heart_respiration_signals(
    const float* mag_output, int num_signals,
    uint8_t* resp_flags, uint8_t* heart_flags, float* ratio_resp_p, float* ratio_heart_p)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_signals) return;

    float max_resp_p = 0.0f, sum_resp_p = 0.0f;
    float max_heart_p = 0.0f, sum_heart_p = 0.0f;
	
	
    for (int f = BIN_RESP_MIN; f <= BIN_RESP_MAX; ++f) {
		float val = mag_output[idx * NUM_DOPPLER_FRAMES + f];
		float pow = val * val;
       	max_resp_p = fmaxf(max_resp_p, pow);
        sum_resp_p += pow;
    }
	
    for (int f = BIN_HEART_MIN; f <= BIN_HEART_MAX; ++f) {
		float val = mag_output[idx * NUM_DOPPLER_FRAMES + f];
		float pow = val * val;
		max_heart_p = fmaxf(max_heart_p, pow);
        sum_heart_p += pow;
    }
	
	// peak-to-average ratio : This is a local SNR measure — comparing peak to background in that band.
	
    float avg_resp_p = sum_resp_p / (BIN_RESP_MAX - BIN_RESP_MIN + 1);
    float ratio_resp = (avg_resp_p > 1e-5) ? (max_resp_p / avg_resp_p) : 0.0f;
	
	float avg_heart_p = sum_heart_p / (BIN_HEART_MAX - BIN_HEART_MIN + 1);
    float ratio_heart = (avg_heart_p > 1e-5) ? (max_heart_p / avg_heart_p) : 0.0f;

    // Set presence flags based on thresholds
	ratio_resp_p[idx] = ratio_resp;
	ratio_heart_p [idx] = ratio_heart;
    resp_flags[idx] = (max_resp_p > MAG_THRESH_RESP_PWR && ratio_resp >= RATIO_RESP_THR)? 1 : 0;
    heart_flags[idx] = (max_heart_p > MAG_THRESH_HEART_PWR && ratio_heart >= RATIO_HEART_THR)? 1 : 0;
}
 // Kernel 5 : Hanning Window kernel
__global__ void Hann_Win_Kernel(cufftComplex* series, const float* win, int rows, int N) {
    int r = blockIdx.y * blockDim.y + threadIdx.y;  // row
    int f = blockIdx.x * blockDim.x + threadIdx.x;  // frame index
    if (r >= rows || f >= N) return;
    cufftComplex* row = series + (size_t)r * N;
    row[f].x *= win[f];
    row[f].y *= win[f];
}

// Kernel 6 :Kernel to remove complex mean per row
// in:  series [rows][N] (cufftComplex), contiguous, row-major
__global__ void detrend_rows(cufftComplex* series, int rows, int N) {
    int r = blockIdx.x * blockDim.x + threadIdx.x;
    if (r >= rows) return;

    cufftComplex *row = series + (size_t)r * N;
    float sx = 0.f, sy = 0.f;
    for (int f = 0; f < N; ++f) { sx += row[f].x; sy += row[f].y; }
    float mx = sx / N, my = sy / N;
    for (int f = 0; f < N; ++f) { row[f].x -= mx; row[f].y -= my; }
}

// Kernel 7 : FFT Scaling
__global__ void scale_fft_rows(cufftComplex* spec, int rows, int N, float scale) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    int total = rows * N;
    if (idx >= total) return;
    spec[idx].x *= scale;
    spec[idx].y *= scale;
}



// WINDOWING :

void Hann_Win(int N) {
    if (d_win) return;
    float *h = (float*)malloc((size_t)N*sizeof(float));
    for (int n=0; n<N; ++n) {
        h[n] = 0.5f - 0.5f * cosf(2.0f * M_PI * n / (N-1));  // Hann
    }
    cudaMalloc(&d_win, (size_t)N*sizeof(float));
    cudaMemcpy(d_win, h, (size_t)N*sizeof(float), cudaMemcpyHostToDevice);
    free(h);
}


/**
//**************************Doppler Mode API***********************
**/
// NUM_PATCH_FRAMES 10 is defined in spDefines.h

extern "C"
uint16_t run_doppler_api(int* out_valid_pixel_count)	
{	
	// Create CUDA events
	
	//cudaEvent_t start = nullptr, stop = nullptr;
	//cudaEventCreate(&start);
	//cudaEventCreate(&stop);
	//float elapsedTime;	
	
    // 1. Launch patch mask kernel
    
	dim3 threads(16, 16), blocks((SP_GRID_PIXELS_X+15)/16, (SP_GRID_PIXELS_Y+15)/16);
    //////cudaEventRecord(start,0);
	
	extract_patch_mask<<<blocks, threads>>>(d_input_mag_frames, d_patch_mask);
	//cudaCheckErrors("extract_patch_mask kernel - launch", SP_ERR_DOPPLER_KERNEL);
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
	cudaDeviceSynchronize();
	cudaCheckErrors("extract_patch_mask kernel - synchronize", SP_ERR_DOPPLER_KERNEL);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_extract_patch_mask:, Elapsed time: %.3f ms\n", elapsedTime);
	
	
	
    // 2. Prepare FFT input (complex slow-time series)
	
	cudaMemset(d_pixel_count, 0, sizeof(int));
    
	//cudaEventRecord(start,0);
	
	prepare_doppler_fft_input<<<blocks, threads>>>(d_Doppler_Frame_Buffer, d_patch_mask, d_pixel_series, d_pixel_count, d_valid_lin);
	cudaCheckErrors("prepare_doppler_fft_input kernel - launch", SP_ERR_DOPPLER_KERNEL);
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
	cudaDeviceSynchronize();
	cudaCheckErrors("prepare_doppler_fft_input kernel - synchronize", SP_ERR_DOPPLER_KERNEL);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_prepare_doppler_fft_input:, Elapsed time: %.3f ms\n", elapsedTime);
	
    // 3. Copy valid pixel count
    int h_pixel_count = 0;
    cudaMemcpy(&h_pixel_count, d_pixel_count, sizeof(int), cudaMemcpyDeviceToHost);
	cudaCheckErrors("cudaMemcpy for h_pixel_count", SP_ERR_DOPPLER_COPY);
	if (h_pixel_count == 0) {
		*out_valid_pixel_count = 0;
        printf("[SP] Warning: No valid pixels for Doppler FFT\n");
		return SP_SUCCESS;
    }
	
	int* h_valid_lin = (int*)malloc((size_t)h_pixel_count * sizeof(int)); 
	if (!h_valid_lin) { return RCP_ERR_DOPPLER_ALLOC; }
	cudaMemcpy(h_valid_lin, d_valid_lin, (size_t)h_pixel_count*sizeof(int), cudaMemcpyDeviceToHost);
	cudaCheckErrors("cudaMemcpy for h_valid_lin", SP_ERR_DOPPLER_COPY);

	#ifdef save_interim_outputs
	
		int k = (h_pixel_count > 10) ? 10 : 0; //10th of valid pixel
		int lin = h_valid_lin[k];
		int y0  = lin / SP_GRID_PIXELS_X, x0 = lin % SP_GRID_PIXELS_X;
		//printf("k[%d]th doppler pixel analysis -> position(%d,%d)\n", k, x0, y0);
		
		cufftComplex* h_series = (cufftComplex*)malloc((size_t) NUM_DOPPLER_FRAMES * sizeof(cufftComplex));
		if (!h_series) { free(h_valid_lin); return RCP_ERR_DOPPLER_ALLOC; }
		
		//cudaMemcpy (h_series, d_pixel_series + (size_t)k * NUM_DOPPLER_FRAMES, (size_t)NUM_DOPPLER_FRAMES * sizeof(cufftComplex), cudaMemcpyDeviceToHost);
		
		cudaError_t cmperr = cudaMemcpy( h_series, d_pixel_series + (size_t)k * NUM_DOPPLER_FRAMES, (size_t)NUM_DOPPLER_FRAMES * sizeof(cufftComplex),
		 cudaMemcpyDeviceToHost);
		 
		if (cmperr != cudaSuccess) { free(h_series); free(h_valid_lin); return SP_ERR_DOPPLER_COPY; }
		
		// write CSV
		float d_t_slow  = 0.1f;
		FILE* fp = fopen("/home/orin/codes/SAR2D/RC_Ver2f/test/pixel_IQ.csv", "w");
		if (fp) {
			float d_t_slow = 0.1f;
			fprintf(fp, "frame_idx,t_sec,I,Q,mag,phase_rad\n");
			for (int f = 0; f < NUM_DOPPLER_FRAMES; ++f) {
				float I = h_series[f].x, Q = h_series[f].y;
				float mag = sqrtf(I*I + Q*Q);
				float ph  = atan2f(Q, I);
				fprintf(fp, "%d,%.9f,%.6g,%.6g,%.6g,%.6g\n", f, f*d_t_slow, I, Q, mag, ph);
			}
			fclose(fp);
		} else {
			fprintf(stderr, "[DR] WARN: couldn't open pixel_IQ.csv for writing\n");
		}
		free(h_series);
	#endif
	
	// DC removal & Windowing 
	//int rows = h_pixel_count;
	//int N    = NUM_DOPPLER_FRAMES;

	dim3 b1(256), g1((h_pixel_count + b1.x - 1) / b1.x);
	
	//cudaEventRecord(start,0);
	detrend_rows<<<g1, b1>>>(d_pixel_series, h_pixel_count, NUM_DOPPLER_FRAMES);
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
	cudaDeviceSynchronize();
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_detrend_rows:, Elapsed time: %.3f ms\n", elapsedTime);
	
	Hann_Win(NUM_DOPPLER_FRAMES);
	dim3 blk(32, 8), grd((NUM_DOPPLER_FRAMES + blk.x - 1)/blk.x, (h_pixel_count + blk.y - 1)/blk.y);
	
	//cudaEventRecord(start,0);
	
	Hann_Win_Kernel<<<grd, blk>>>(d_pixel_series, d_win, h_pixel_count, NUM_DOPPLER_FRAMES);
	cudaDeviceSynchronize();
	
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_Hann_Win_Kernel:, Elapsed time: %.3f ms\n", elapsedTime);

    // 4. Run batched FFT
    cufftHandle plan;
    int n = NUM_DOPPLER_FRAMES;
	
	//cudaEventRecord(start,0);
	
	if (cufftPlanMany(&plan,
                  1, &n,
                  NULL, 1, n,
                  NULL, 1, n,
                  CUFFT_C2C, h_pixel_count)!= CUFFT_SUCCESS) {
		return SP_ERR_DOPPLER_FFT_PLAN;
	}
    
	if (cufftExecC2C(plan, d_pixel_series, d_doppler_output, CUFFT_FORWARD) != CUFFT_SUCCESS) {
		cufftDestroy(plan);
		return SP_ERR_DOPPLER_FFT_EXEC;
	}
	cudaDeviceSynchronize();
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
	
	if (cufftDestroy(plan) != CUFFT_SUCCESS) {
		return SP_ERR_DOPPLER_FFT_DESTROY;
	}
	
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_Doppler_FFT_Kernel:, Elapsed time: %.3f ms\n", elapsedTime);
	
    // Normalizing FFT output
	float coherent_gain = 0.5f;               
	float scale = 1.0f / (NUM_DOPPLER_FRAMES * coherent_gain); 
	int total = h_pixel_count * NUM_DOPPLER_FRAMES;
	dim3 b2(256), g2((total + b2.x - 1)/b2.x);
	
	//cudaEventRecord(start,0);
	scale_fft_rows<<<g2, b2>>>(d_doppler_output, h_pixel_count, NUM_DOPPLER_FRAMES, scale);
	cudaDeviceSynchronize();
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_scale_fft_rows_kernel:, Elapsed time: %.3f ms\n", elapsedTime);

	// 5. Compute magnitude on GPU
    int total_elements = h_pixel_count * NUM_DOPPLER_FRAMES;
    int threadsPerBlock = 256;
    int numBlocks = (total_elements + threadsPerBlock - 1) / threadsPerBlock;
	
	//cudaEventRecord(start,0);
    compute_doppler_magnitude_kernel<<<numBlocks, threadsPerBlock>>>(d_doppler_output, d_magnitude_output, total_elements);
	cudaCheckErrors("compute_doppler_magnitude_kernel - launch", SP_ERR_DOPPLER_KERNEL);
	cudaDeviceSynchronize();
	cudaCheckErrors("compute_doppler_magnitude_kernel - synchronize", SP_ERR_DOPPLER_KERNEL);
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_compute_doppler_magnitude_kernel:, Elapsed time: %.3f ms\n", elapsedTime);
	
	#ifdef save_interim_outputs
		double df  = PRF / NUM_DOPPLER_FRAMES;
		
		float* h_spec = (float*)malloc((size_t) NUM_DOPPLER_FRAMES * sizeof(float));
		
		cudaMemcpy (h_spec, d_magnitude_output + (size_t)k * NUM_DOPPLER_FRAMES, (size_t)NUM_DOPPLER_FRAMES * sizeof(float), cudaMemcpyDeviceToHost);
		
		// (optional) convert to dB:
		for (int i=0;i<NUM_DOPPLER_FRAMES;i++) h_spec[i] = 20.0f*log10f(h_spec[i] + 1e-12f);
		// fftshift:
		for (int i=0;i<NUM_DOPPLER_FRAMES/2;i++) { float t=h_spec[i]; h_spec[i]=h_spec[i+NUM_DOPPLER_FRAMES/2]; h_spec[i+NUM_DOPPLER_FRAMES/2]=t; }
		
		fp = fopen("/home/orin/codes/SAR2D/RC_Ver2f/test/pixel_spectrum.csv", "w");
		if (fp) {
			fprintf(fp,"bin,fd_hz,mag_db\n");
			for (int i=0;i<NUM_DOPPLER_FRAMES;i++) {
				int kshift = i - NUM_DOPPLER_FRAMES/2;
				double fd = kshift * df;
				fprintf(fp,"%d,%.6f,%.6f\n", kshift, fd, h_spec[i]);
			}
			fclose(fp);
		}else {
			printf("[DR] WARN: couldn't open pixel_IQ.csv for writing\n");
		}
		
		free(h_spec);
	#endif
	
	// 6. Peak extraction on GPU
	
	int threads_2 = 128;
	int blocks_2 = (h_pixel_count + threads_2 - 1) / threads_2;
	
	//cudaEventRecord(start,0);
	
	detect_heart_respiration_signals<<<blocks_2, threads_2>>>(
    d_magnitude_output, h_pixel_count, d_resp_flags, d_heart_flags,d_ratio_resp, d_ratio_heart);
	
	cudaCheckErrors("detect_heart_respiration_signals - launch", SP_ERR_DOPPLER_KERNEL);
	
	cudaDeviceSynchronize();
	
	cudaCheckErrors("detect_heart_respiration_signals - synchronize", SP_ERR_DOPPLER_KERNEL);
	
	//cudaEventRecord(stop,0);
    //cudaEventSynchronize(stop);
    //cudaEventElapsedTime(&elapsedTime, start, stop);
    //printf("DR_detect_heart_respiration_signals_kernel:, Elapsed time: %.3f ms\n", elapsedTime);
	
	*out_valid_pixel_count = h_pixel_count;
	
	#ifdef save_interim_outputs
		memset(h_DR_flag_mask, 0, SP_GRID_SIZE * sizeof(float));
		uint8_t *h_resp = (uint8_t*)malloc((size_t)h_pixel_count);
		uint8_t *h_heart= (uint8_t*)malloc((size_t)h_pixel_count);
		float *h_ratio_resp = (float*)malloc((size_t)h_pixel_count* sizeof(float));
		float *h_ratio_heart = (float*)malloc((size_t)h_pixel_count* sizeof(float));
		
		cudaMemcpy(h_resp,  d_resp_flags,  (size_t)h_pixel_count, cudaMemcpyDeviceToHost);
		cudaMemcpy(h_heart, d_heart_flags, (size_t)h_pixel_count, cudaMemcpyDeviceToHost);
		
		cudaMemcpy(h_ratio_resp, d_ratio_resp, (size_t)h_pixel_count * sizeof(float), cudaMemcpyDeviceToHost);
		cudaMemcpy(h_ratio_heart, d_ratio_heart, (size_t)h_pixel_count * sizeof(float), cudaMemcpyDeviceToHost);
		
		int n1=0; for (int r=0;r<h_pixel_count;++r) if (h_resp[r]||h_heart[r]) ++n1;
		
		//printf("flags set: %d / %d\n", n1, h_pixel_count);

		float *h_heat_map = (float*)calloc(SP_GRID_SIZE, sizeof(float));  // zeros
		
		for (int r = 0; r < h_pixel_count; ++r) {
			int lin = h_valid_lin[r]; 			
			if ((unsigned)lin < (unsigned)SP_GRID_SIZE) {
				//int y = lin / SP_GRID_PIXELS_X, x = lin % SP_GRID_PIXELS_X;	
				h_heat_map[lin] = h_ratio_heart[r];     
			}				
		}
		
		for (int r = 0; r < h_pixel_count; ++r) {
			if (h_resp[r] || h_heart[r]) {
				int lin = h_valid_lin[r]; 			
				if ((unsigned)lin < (unsigned)SP_GRID_SIZE) {
				//int y = lin / SP_GRID_PIXELS_X, x = lin % SP_GRID_PIXELS_X;	
				h_DR_flag_mask[lin] = 1.0f;   // FINAL DR MODE REPRESENTING MASK IF BOTH RESP & HEART BEAT IS DETECTED       
				}
			}
		}
		
		float vmin = 1e30f, vmax = -1e30f;
		for (size_t i=0;i<SP_GRID_SIZE;i++){
			float v = h_heat_map[i];
			if (v>0.f){ if (v<vmin) vmin=v; if (v>vmax) vmax=v; }
		}
		float span = (vmax>vmin)? (vmax - vmin) : 1.f;
		for (size_t i=0;i<SP_GRID_SIZE;i++){
			float v = h_heat_map[i];
			h_heat_map[i] = (v>0.f)? (v - vmin)/span : 0.f;   // 0..1
		}
		//saveImage("/home/orin/codes/SAR2D/RC_Ver2f/test/HeatMap_heart", h_heat_map, (uint16_t)SP_GRID_PIXELS_X, (uint16_t)SP_GRID_PIXELS_Y, /*gray=*/1);
		saveImage("/home/orin/codes/SAR2D/RC_Ver2f/test/DR_flag_mask", h_DR_flag_mask, (uint16_t)SP_GRID_PIXELS_X, (uint16_t)SP_GRID_PIXELS_Y, /*gray=*/1);
		
		free(h_resp);
		free(h_heart);
		free(h_ratio_resp);
		free(h_ratio_heart);
	#endif
	
	cudaMemset(d_resp_flags,  0, (size_t)DR_MAX_VALID_PIXELS * sizeof(uint8_t));
	cudaMemset(d_heart_flags, 0, (size_t)DR_MAX_VALID_PIXELS * sizeof(uint8_t));
	cudaMemset(d_valid_lin, 0xFF, (size_t)DR_MAX_VALID_PIXELS * sizeof(int));
	
	//cudaEventDestroy(start);
	//cudaEventDestroy(stop);
	
	free (h_valid_lin);
	return SP_SUCCESS;
}

/**
//***Doppler Initialization***
**/
extern "C"
uint16_t doppler_initialize(void)
{
	uint16_t u16Status = RCP_SUCCESS;
	
	// Allocate doppler buffer (input data)
	if (d_Doppler_Frame_Buffer== nullptr)
    {
		if (cudaMalloc(&d_Doppler_Frame_Buffer, NUM_DOPPLER_FRAMES * SP_GRID_SIZE * sizeof(cufftComplex))!= cudaSuccess)
		{
			u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_Doppler_Frame_Buffer, 0, NUM_DOPPLER_FRAMES * SP_GRID_SIZE * sizeof(cufftComplex)); 
		}
	}
	
	

	// Allocate doppler input magnitude of moving avg frames
	if (d_input_mag_frames == nullptr)
    {
		if (cudaMalloc(&d_input_mag_frames, NUM_PATCH_FRAMES * SP_GRID_SIZE * sizeof(float))!= cudaSuccess)
		{
			u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_input_mag_frames, 0, NUM_PATCH_FRAMES * SP_GRID_SIZE * sizeof(float));
		}
	}
	
    // Allocate patch mask
    if (d_patch_mask == nullptr)
    {
        if (cudaMalloc(&d_patch_mask, SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y * sizeof(uint8_t)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_patch_mask, 0, SP_GRID_PIXELS_X * SP_GRID_PIXELS_Y * sizeof(uint8_t));
		}
    }
	

    // Allocate pixel series buffer
    if (u16Status == RCP_SUCCESS && d_pixel_series == nullptr)
    {
        if (cudaMalloc(&d_pixel_series, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(cufftComplex)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_pixel_series, 0, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(cufftComplex));
		}
    }
	
	
    // Allocate pixel counter
    if (u16Status == RCP_SUCCESS && d_pixel_count == nullptr)
    {
        if (cudaMalloc(&d_pixel_count, sizeof(int)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_pixel_count, 0, sizeof(int));
		}
    }

	// Allocate d_valid_lin
    if (u16Status == RCP_SUCCESS && d_valid_lin == nullptr)
    {
        if (cudaMalloc(&d_valid_lin, (size_t)DR_MAX_VALID_PIXELS * sizeof(int)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_valid_lin, 0, (size_t)DR_MAX_VALID_PIXELS * sizeof(int));
		}
    }
	
    // Allocate FFT output
    if (u16Status == RCP_SUCCESS && d_doppler_output == nullptr)
    {
        if (cudaMalloc(&d_doppler_output, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(cufftComplex)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_doppler_output, 0, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(cufftComplex));
		}
    }

    // Allocate magnitude output
    if (u16Status == RCP_SUCCESS && d_magnitude_output == nullptr)
    {
        if (cudaMalloc(&d_magnitude_output, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(float)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_magnitude_output, 0, DR_MAX_VALID_PIXELS * NUM_DOPPLER_FRAMES * sizeof(float));
		}
    }
	// Allocate d_ratio_resp & d_ratio_heart
	if (u16Status == RCP_SUCCESS && d_ratio_resp == nullptr)
    {
        if (cudaMalloc(&d_ratio_resp, DR_MAX_VALID_PIXELS * sizeof(float)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_ratio_resp, 0, DR_MAX_VALID_PIXELS * sizeof(float));
		}
    }
	
	if (u16Status == RCP_SUCCESS && d_ratio_heart == nullptr)
    {
        if (cudaMalloc(&d_ratio_heart, DR_MAX_VALID_PIXELS * sizeof(float)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_ratio_heart, 0, DR_MAX_VALID_PIXELS * sizeof(float));
		}
    }
	// 8. Allocate respiration flags
	
	if (u16Status == RCP_SUCCESS && d_resp_flags == nullptr)
    {
		if (cudaMalloc(&d_resp_flags, DR_MAX_VALID_PIXELS * sizeof(uint8_t)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_resp_flags, 0, DR_MAX_VALID_PIXELS * sizeof(uint8_t));
		}
	}
	// Flag for heart beat detection
	if (u16Status == RCP_SUCCESS && d_heart_flags == nullptr)
    {
		if (cudaMalloc(&d_heart_flags, DR_MAX_VALID_PIXELS * sizeof(uint8_t)) != cudaSuccess)
        {
            u16Status = RCP_ERR_DOPPLER_ALLOC;
        }
		else {
			cudaMemset(d_heart_flags, 0, DR_MAX_VALID_PIXELS * sizeof(uint8_t));
		}
	}
	// Flag for combined heart beat & respiration detection on Host
	if (!h_DR_flag_mask) h_DR_flag_mask = (float*)calloc(SP_GRID_SIZE, sizeof(float));
	memset(h_DR_flag_mask, 0, SP_GRID_SIZE * sizeof(float));

    return u16Status;
}

//************* Doppler Cleanup

extern "C"
void doppler_cleanup(void)
{
	if (d_Doppler_Frame_Buffer!= nullptr) {
		cudaFree(d_Doppler_Frame_Buffer);
		d_Doppler_Frame_Buffer = nullptr;
	}
	//printf("Freed d_Doppler_Frame_Buffer\n");
	if (d_input_mag_frames!= nullptr) {
		cudaFree(d_input_mag_frames);
        d_input_mag_frames = nullptr;
	}	
    if (d_patch_mask != nullptr) {
        cudaFree(d_patch_mask);
        d_patch_mask = nullptr;
    }
	//printf("Freed d_patch_mask\n");
    if (d_pixel_series != nullptr) {
        cudaFree(d_pixel_series);
        d_pixel_series = nullptr;
    }
    if (d_pixel_count != nullptr) {
        cudaFree(d_pixel_count);
        d_pixel_count = nullptr;
    }
    if (d_valid_lin != nullptr) {
        cudaFree(d_valid_lin);
        d_valid_lin = nullptr;
    }
	if (d_win){
		cudaFree(d_win);
		d_win = nullptr;
	}
	if (d_doppler_output != nullptr) {
        cudaFree(d_doppler_output);
        d_doppler_output = nullptr;
    }
	if (d_ratio_resp != nullptr) {
        cudaFree(d_ratio_resp);
        d_ratio_resp = nullptr;
    }
	if (d_ratio_heart != nullptr) {
        cudaFree(d_ratio_heart);
        d_ratio_heart = nullptr;
    }
	//printf("Freed d_doppler_output\n");
    if (d_magnitude_output != nullptr) {
        cudaFree(d_magnitude_output);
        d_magnitude_output = nullptr;
    }
	//printf("Freed d_magnitude_output\n");
	if (d_resp_flags) {
        cudaFree(d_resp_flags);
        d_resp_flags = nullptr;
    }
	//printf("Freed d_resp_flags\n");
    if (d_heart_flags) {
        cudaFree(d_heart_flags);
        d_heart_flags = nullptr;
    }
	free(h_DR_flag_mask);
	h_DR_flag_mask = nullptr;
	//printf("Freed d_heart_flags\n");
}
