#ifndef DTC_INTERFACE_H
#define DTC_INTERFACE_H

#include <stdint.h>
#include <stddef.h>
#include "PCIe_Module.h"

/* BRAM Physical Addresses */
#define STATUS_AND_CONTROL_BRAM_PHYS   0x000000242807ffff  /* 4K BRAM for status/control */
#define IQ_OUTPUT_BRAM_PHYS            0x0000002428000000  /* 256K BRAM for DDC output */

/* BRAM Sizes */
#define STATUS_AND_CONTROL_BRAM_SIZE   0x1000      /* 4KB */
#define IQ_OUTPUT_BRAM_SIZE            0x40000     /* 256KB */

/* PCIe Register Map Offsets */
#define REG_MODE_SELECT         (STATUS_AND_CONTROL_BRAM_PHYS + 0x09)
#define REG_START_CAPTURE       (STATUS_AND_CONTROL_BRAM_PHYS + 0x0A)
#define REG_FPGA_VERSION        (STATUS_AND_CONTROL_BRAM_PHYS + 0x01)
#define REG_CAGE_ID             (STATUS_AND_CONTROL_BRAM_PHYS + 0x02)
#define REG_HARDWARE_REVISION   (STATUS_AND_CONTROL_BRAM_PHYS + 0x03)
#define REG_PCIE_TEST           (STATUS_AND_CONTROL_BRAM_PHYS + 0x04)
#define REG_PCIE_LINK_UP        (STATUS_AND_CONTROL_BRAM_PHYS + 0x05)
#define REG_WRITE_STATUS        (STATUS_AND_CONTROL_BRAM_PHYS + 0x06)
#define REG_POWER_STATUS        (STATUS_AND_CONTROL_BRAM_PHYS + 0x07)
#define REG_BOARD_TEMP          (STATUS_AND_CONTROL_BRAM_PHYS + 0x08)
#define REG_MODE_STATUS         (STATUS_AND_CONTROL_BRAM_PHYS + 0x09)
#define REG_CONFIG_DONE         (STATUS_AND_CONTROL_BRAM_PHYS + 0x0B)

/* Bit masks for mode select/status */
#define MODE_SELECT_BIT         (1U << 0)
#define HIGH_PEN_BIT            (1U << 1)
#define BITE_FREQ_BIT           (1U << 2)

/* External pointer to mapped PCIe BAR memory (to be defined in .c file or platform-specific init) */
extern volatile uint32_t *dtcRegsBase;
#define REG_BAR_SIZE 0x1000  // Adjust this according to your system

/* API Declarations */
static void *dtcMapResource(const char *deviceName, int offset, size_t size, int *outFd);
static char *dtcFindPciDevice(long unsigned int vendorId, long unsigned int deviceId);
int DTC_WritePcieReg(uint32_t reg, uint32_t value);
uint32_t DTC_ReadPcieReg(uint32_t reg);
int DTC_SetModeSelect(uint8_t mode, uint8_t highPen);
int DTC_PcieStartCapture(void);
int DTC_ReadBramData(void *buffer, size_t bytes, uint32_t bram_phys_addr);

uint32_t DTC_GetFpgaVersion(void);
uint32_t DTC_GetCageId(void);
uint32_t DTC_GetHardwareRevision(void);
uint32_t DTC_GetPcieTest(void);
uint32_t DTC_GetPcieLinkUp(void);
uint32_t DTC_GetWriteStatus(void);
uint32_t DTC_GetPowerStatus(void);
uint32_t DTC_GetBoardTemperature(void);
uint32_t DTC_GetModeStatus(void);
uint32_t DTC_GetConfigDone(void);

/* Callback prototype */
// void dtc_data_callback(uint64_t *data, size_t count, void *arg);

/* User-defined initialization and cleanup functions */
int DTC_Init(void);
void DTC_PCIe_Init(void);
void DTC_Cleanup(void);
// void DTC_Signal(uint64_t *buffer, size_t bytes);
void DTC_HealthCheck(void);

#endif // DTC_INTERFACE_H
