/**
 * \file PCIe_Module.c
 *
 * \brief Receive PCIe Data or Target Synthesis.
 *
 * Notes : Fills shared_rx_buffer.input_IQ_buffer with either PCIe real-time data.
 *
 * \author PARIPOSH
 *
 * \version 01a,25/09/25 Created.
 */

#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "PCIe_Module.h"
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <pthread.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <semaphore.h>

/* sysfs paths */
#define SYSFS_PCI_DEVICES "/sys/bus/pci/devices"

static int dtcRegFd = -1;
static int dtcSigFd = -1;
static uint64_t *dtcSignalBuffer = NULL;

/** PCI Vendor ID for the DTC device */
#define PCI_VENDOR_ID_DTC 0x1D0F
/** PCI Device ID for the DTC device */
#define PCI_DEVICE_ID_DTC 0xF012

/** Size of the register BAR in bytes (4KB) */
#define REG_BAR_SIZE 0x1000
/** Size of the signal buffer in bytes (25,000 × 8B = 200KB) */
#define SIGNAL_SIZE_BYTES (25000 * 8)

#define REG_BAR_SIZE 0x1000 /* 4KB */
#define REG_BAR_OFFSET 0x50000
#define SIGNAL_SIZE_BYTES (25000 * 8) /* 200KB */

/* Define the PCIe register base pointer */
volatile uint32_t *dtcRegsBase = NULL;

#define PCIE_DEVICE_ID "0004:01:00.0"
#define SYSFS_PATH "/sys/bus/pci/devices/"
#define RESOURCE_FILE "resource0"
#define ENABLE_FILE "enable"

#define MAP_SIZE 0x4000

static int reset_pci_device(const char *device_id)
{
    char path[256];

    snprintf(path,sizeof(path),"%s%s/%s",SYSFS_PATH,device_id,ENABLE_FILE);

    int fd = open(path,O_WRONLY);
    if(fd < 0)
    {
        printf("Cannot open enable file %s : %s\n",path,strerror(errno));
        return -1;
    }

    if(write(fd,"1",1) < 0)
    {
        printf("Failed to enable PCI device\n");
        close(fd);
        return -1;
    }

    close(fd);

    printf("PCI device %s enabled\n",device_id);

    return 0;
}

int DTC_Init()
{
    char *deviceName = dtcFindPciDevice(PCI_VENDOR_ID_DTC, PCI_DEVICE_ID_DTC);
    if (!deviceName)
    {
        fprintf(stderr, "DTC PCI device not found\n");
        return EXIT_FAILURE;
    }

    dtcRegsBase = dtcMapResource(deviceName, REG_BAR_OFFSET, REG_BAR_SIZE, &dtcRegFd);
    if (!dtcRegsBase)
        return EXIT_FAILURE;
    dtcSignalBuffer = dtcMapResource(deviceName, 0, SIGNAL_SIZE_BYTES, &dtcSigFd);
    if (!dtcSignalBuffer)
        return EXIT_FAILURE;

    free(deviceName);

    return EXIT_SUCCESS;
}

/* Helper to open and mmap a sysfs resource */
static void *dtcMapResource(const char *deviceName, int offset, size_t size, int *outFd)
{
    char fullPath[800];
    snprintf(fullPath, sizeof(fullPath), "%s/%s/%s", SYSFS_PCI_DEVICES, deviceName, "resource0");
    int fd = open(fullPath, O_RDWR | O_SYNC);
    if (fd < 0)
    {
        perror(fullPath);
        return NULL;
    }
    void *mappedAddr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset);
    if (mappedAddr == MAP_FAILED)
    {
        perror("mmap");
        close(fd);
        return NULL;
    }
    *outFd = fd;
    return mappedAddr;
}

/* Auto-detect PCI device path by vendor/device IDs */
static char *dtcFindPciDevice(long unsigned int vendorId, long unsigned int deviceId)
{
    DIR *dir = opendir(SYSFS_PCI_DEVICES);
    if (!dir)
        return NULL;
    struct dirent *entry;
    while ((entry = readdir(dir)))
    {
        if (entry->d_name[0] == '.')
            continue;
        char path[512], buf[16];
        snprintf(path, sizeof(path), "%s/%s/vendor", SYSFS_PCI_DEVICES, entry->d_name);
        int fd = open(path, O_RDONLY);
        if (fd < 0)
            continue;
        if (read(fd, buf, sizeof(buf)) > 0 && strtoul(buf, NULL, 0) == vendorId)
        {
            close(fd);
            snprintf(path, sizeof(path), "%s/%s/device", SYSFS_PCI_DEVICES, entry->d_name);
            fd = open(path, O_RDONLY);
            if (fd < 0)
                break;
            if (read(fd, buf, sizeof(buf)) > 0 && strtoul(buf, NULL, 0) == deviceId)
            {
                close(fd);
                closedir(dir);
                return strdup(entry->d_name);
            }
        }
        close(fd);
    }
    closedir(dir);
    return NULL;
}

/* Write to PCIe register */
int DTC_WritePcieReg(uint32_t reg, uint32_t value)
{
    if (!dtcRegsBase || reg >= (REG_BAR_SIZE / sizeof(uint32_t)))
        return -1;
    dtcRegsBase[reg] = value;
    return 0;
}

/* Read from PCIe register */
uint32_t DTC_ReadPcieReg(uint32_t reg)
{
    if (!dtcRegsBase || reg >= (REG_BAR_SIZE / sizeof(uint32_t)))
        return 0xFFFFFFFF;
    return dtcRegsBase[reg];
}

/* Set mode select and high_pen */
int DTC_SetModeSelect(uint8_t mode, uint8_t highPen)
{
    uint32_t value = (mode ? MODE_SELECT_BIT : 0) | (highPen ? HIGH_PEN_BIT : 0);
    return DTC_WritePcieReg(REG_MODE_SELECT, value);
}

/* Start capture via PCIe */
int DTC_PcieStartCapture(void)
{
    if (DTC_GetConfigDone())
    {
        return DTC_WritePcieReg(REG_START_CAPTURE, 1);
    }
    else
    {
        printf("FPGA not configured. Cannot start capture.\n");
        return -1;
    }
}

int DTC_ReadBramData(void *buffer, size_t bytes, uint32_t bram_phys_addr)
{
    // Simulate reading from BRAM by filling buffer with zeros
    uint8_t *buf = (uint8_t *)buffer;
    static uint8_t seed = 0xFF;
    for (size_t i = 0; i < bytes; ++i)
    {
        seed = (seed * 31) ^ (uint8_t)i;
        buf[i] = seed;
    }

    (void)bram_phys_addr;

#if 0 // Actual Read
    volatile uint8_t *bram_ptr = (volatile uint8_t *)bram_phys_addr;
    for (size_t i = 0; i < bytes; ++i) {
       buf[i] = bram_ptr[i];
    }
#endif

    return 0;
}

/* Read FPGA version */
uint32_t DTC_GetFpgaVersion(void)
{
    return DTC_ReadPcieReg(REG_FPGA_VERSION);
}

/* Read cage ID */
uint32_t DTC_GetCageId(void)
{
    return DTC_ReadPcieReg(REG_CAGE_ID);
}

/* Read hardware revision */
uint32_t DTC_GetHardwareRevision(void)
{
    return DTC_ReadPcieReg(REG_HARDWARE_REVISION);
}

/* Read PCIe test register */
uint32_t DTC_GetPcieTest(void)
{
    return DTC_ReadPcieReg(REG_PCIE_TEST);
}

/* Read PCIe link up status */
uint32_t DTC_GetPcieLinkUp(void)
{
    return DTC_ReadPcieReg(REG_PCIE_LINK_UP);
}

/* Read write status */
uint32_t DTC_GetWriteStatus(void)
{
    return DTC_ReadPcieReg(REG_WRITE_STATUS);
}

/* Read power status */
uint32_t DTC_GetPowerStatus(void)
{
    return DTC_ReadPcieReg(REG_POWER_STATUS);
}

/* Read board temperature */
uint32_t DTC_GetBoardTemperature(void)
{
    return DTC_ReadPcieReg(REG_BOARD_TEMP);
}

/* Read mode status */
uint32_t DTC_GetModeStatus(void)
{
    return DTC_ReadPcieReg(REG_MODE_STATUS);
}

/* Read config done status */
uint32_t DTC_GetConfigDone(void)
{
    return DTC_ReadPcieReg(REG_CONFIG_DONE);
}

// void DTC_Signal(uint64_t *buffer, size_t bytes) {
//     printf("DTC_Signal: Signaled processing of %zu bytes.\n", bytes);
// }

void DTC_signal_spi(void)
{
    printf("DTC_signal_spi: Signaling SPI processing.\n");
}

void DTC_HealthCheck(void)
{
    printf("DTC_HealthCheck: Performing system health check.\n");
}

void DTC_PCIe_Init(void)
{
    const char *pci_device_id = "0004:01:00.0";
    char resource_path[256];

    if(reset_pci_device(pci_device_id))
    {
        printf("Failed to reset PCIe device\n");
        return;
    }

    snprintf(resource_path,sizeof(resource_path),
             "/sys/bus/pci/devices/%s/resource0",
             pci_device_id);

    dtcRegFd = open(resource_path,O_RDWR | O_SYNC);
    if(dtcRegFd < 0)
    {
        printf("Failed to open %s\n",resource_path);
        return;
    }

    dtcRegsBase = mmap(NULL,
                       0x40000,          // 256KB BAR size
                       PROT_READ | PROT_WRITE,
                       MAP_SHARED,
                       dtcRegFd,
                       0);

    if(dtcRegsBase == MAP_FAILED)
    {
        perror("mmap");
        close(dtcRegFd);
        return;
    }

    printf("PCIe BAR mapped successfully\n");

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
}


// void DTC_PCIe_Init(void)
// {
//     // Find the PCIe device and map its resource
//     // if (DTC_Init() != EXIT_SUCCESS)
//     if (DTC_Init() != EXIT_SUCCESS)
//         printf("PCIe Init Failed\n");

//     uint32_t PCIeTest = DTC_GetPcieTest();
//     if (PCIeTest == 0xA5A5A5A5)
//         printf("PCIe Interface Functional: 0x%08x\n", PCIeTest);
//     else
//         printf("PCIe Interface Not Functional : 0x%08x\n", PCIeTest);

//     printf("FPGA Version      : 0x%08x\n", DTC_GetFpgaVersion());
//     printf("Cage ID           : 0x%08x\n", DTC_GetCageId());
//     printf("Hardware Revision : 0x%08x\n", DTC_GetHardwareRevision());
//     printf("PCIe Link Up      : 0x%08x\n", DTC_GetPcieLinkUp());
//     printf("Board Temperature : %u\n", DTC_GetBoardTemperature());

//     printf("Setting mode select (mode=1, highPen=0)...\n");
//     // DTC_SetModeSelect(1, 0);

//     // printf("Starting capture...\n");
//     // DTC_PcieStartCapture();

//     // int Capture_Done = DTC_GetWriteStatus();
//     // if (Capture_Done & 0x1)
//     // {
//     // 	printf("Capture Started Successfully.\n");
//     // 	printf("Capture Status Register: 0x%08x\n", Capture_Done);
//     // 	for (int tx = 0; tx < 7; ++tx)
//     // 	{
//     // 		if (Capture_Done & (1 << tx))
//     // 		{
//     // 			printf("Tx%d is busy or completed.\n", tx + 1);
//     // 		}
//     // 	}
//     // }
//     // else
//     // 	printf("Capture Not Started.\n");
// }
