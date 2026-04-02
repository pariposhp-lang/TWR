#ifndef HI_API_H
#define HI_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#define HI_CHIP_DEVICE        "/dev/gpiochip0"
#define HI_NUM_GPIOS             5

typedef enum 
{
    eHI_RANGE  = 0,
    eHI_MODES  = 1,
    eHI_LOG    = 2,
    eHI_WIFI   = 3,
    eHI_LCD    = 4

} HI_EN_SWITCH;

/**
 * Callback type for switch click sequences.
 * @param gpio  the global GPIO number
 * @param count the number of clicks in the sequence
 */
typedef void (*HI_SwitchCallback)(HI_EN_SWITCH, unsigned int);

/**
 * Initialize and start monitoring switch lines on the given CPU core.
 * This will open the gpiochip, request edge events, and spawn a monitoring thread.
 * @param coreId the CPU core to pin the monitoring thread to
 * @return 0 on success, EXIT_FAILURE on error
 */
int HI_start(int coreId);

/**
 * Stop monitoring, join the thread, and clean up resources.
 * @return 0 on success, EXIT_FAILURE on error
 */
int HI_stop(void);

/**
 * Register a callback for a specific switch index (0..NUM_LINES-1).
 * The callback will be invoked after a click sequence completes (no new edge within the window).
 * @param id    the switch index
 * @param cb    pointer to the callback function
 */
void HI_SwitchRegisterCallback(HI_SwitchCallback cb);

#ifdef __cplusplus
}
#endif

#endif // HI_API_H
