#ifndef CORE5_PROCESSOR_H
#define CORE5_PROCESSOR_H

#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
uint16_t update_device_IQ_buffer();
void *PCIe_DataRx_Task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // CORE5_PROCESSOR_H