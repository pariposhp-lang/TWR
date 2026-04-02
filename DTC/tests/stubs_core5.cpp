#include <pthread.h>
#include <semaphore.h>
#include <cstring>
#include <cstdlib>
#include <cuda_runtime.h>

#include "spDefines.h"
#include "spGlobals.h"
#include "mainExtern.h"   // brings in the externs defined in spGlobals.c

static inline size_t total_samples() {
    return (size_t)SP_TOTAL_CHANNELS * SP_FREQ_STEP_COUNT;
}

extern "C" void ts_core5lite_init_buffers() {
    // Initialize globals / target tables etc. (provided by spGlobals.c)
    init_globals();

    // Initialize the shared buffer that core5 uses (extern in headers; defined in spGlobals.c)
    std::memset(&shared_rx_buffer, 0, sizeof(shared_rx_buffer));
    shared_rx_buffer.input_IQ_buffer =
        (float2*)std::malloc(total_samples() * sizeof(float2));
    std::memset(shared_rx_buffer.input_IQ_buffer, 0,
                total_samples() * sizeof(float2));

    // Init sync primitives (extern semaphores and mutex defined in spGlobals.c)
    pthread_mutex_init(&shared_rx_buffer.lock, nullptr);
    sem_init(&shared_rx_buffer.sem_data_ready, 0, 0);
    sem_init(&sem_start_Rx, 0, 0);
    sem_init(&sem_Rx_next, 0, 0);

    // Device buffer core5 uses (extern pointer defined in spGlobals.c)
    cudaMalloc(&d_IQRecvData, total_samples() * sizeof(float2));
}

extern "C" void ts_core5lite_cleanup() {
    if (d_IQRecvData) { cudaFree(d_IQRecvData); d_IQRecvData = nullptr; }
    if (shared_rx_buffer.input_IQ_buffer) {
        std::free(shared_rx_buffer.input_IQ_buffer);
        shared_rx_buffer.input_IQ_buffer = nullptr;
    }

    sem_destroy(&shared_rx_buffer.sem_data_ready);
    sem_destroy(&sem_start_Rx);
    sem_destroy(&sem_Rx_next);
    pthread_mutex_destroy(&shared_rx_buffer.lock);

    destroy_globals();
}
