#include <pthread.h>
#include <semaphore.h>
#include <cstdio>

#include "spDefines.h"
#include "spGlobals.h"
#include "mainExtern.h"

// core5 thread entry
extern "C" void *PCIe_DataRx_Task(void *);

// stub helpers
extern "C" void ts_core5lite_init_buffers();
extern "C" void ts_core5lite_cleanup();

static inline size_t idx3(int tx,int rx,int k,int NRX,int NF){
    return (size_t(tx)*NRX + rx)*NF + k;  // k-fastest
}

int main() {
  ts_core5lite_init_buffers();
  const int NRX = antennaConfig.numRx;
  const int NF  = SP_FREQ_STEP_COUNT;
  // pick a mode to exercise
  pthread_mutex_lock(&config_mutex);
  config.mode = MODE_DOPPLER;    // try MODE_NORMAL / MODE_TRACKING
  config.updated = 0;
  pthread_mutex_unlock(&config_mutex);

  // start the core5 receive thread
  pthread_t th;
  pthread_create(&th, nullptr, PCIe_DataRx_Task, nullptr);
  
  sem_post(&sem_start_Rx); // for first frame
  sem_wait(&shared_rx_buffer.sem_data_ready);
  // print frame 0 quick slice
  {
    int tx = 0, k = NF/2;
    for (int rx=0; rx<NRX; ++rx) {
      float2 s = shared_rx_buffer.input_IQ_buffer[((size_t)tx*NRX + rx)*NF + k];
      std::printf("[frame=0] [tx=%d rx=%d k=%d] re=% .6g  im=% .6g  |mag|=%.6g\n",
                  tx, rx, k, s.x, s.y, std::hypot((double)s.x,(double)s.y));
    }
  }

  // --- Subsequent frames for Doppler ---
  for (int f = 1; f < 8; ++f) {
    sem_post(&sem_Rx_next);                        // let core5 produce next frame
    sem_wait(&shared_rx_buffer.sem_data_ready);    // wait until ready
    float2 s = shared_rx_buffer.input_IQ_buffer[((size_t)0*NRX + 0)*NF + (NF/2)];
    std::printf("[frame=%d] re=% .6g im=% .6g\n", f, s.x, s.y);
  }


  // stop thread and clean up
  SP_TERMINATE_FLAG = 1;
  sem_post(&sem_Rx_next);         // in case it's waiting
  pthread_join(th, nullptr);

  ts_core5lite_cleanup();
  return 0;
}
