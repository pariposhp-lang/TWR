// #define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <gpiod.h>
#include <poll.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include "HI_API.h"

#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif 

#define CLICK_WINDOW_MS 1000
#define POLL_TIMEOUT_MS 100

static const unsigned int lineOffsets[HI_NUM_GPIOS] = {
    106, /*Range*/
    85,  /*LOG*/
    144, /*MODES*/
    105, /*WIFI*/
    134  /*LCD*/
};
static const char *consumerName = "humanInterface";

typedef struct
{
    struct gpiod_line *line;
    int fd;
    struct timespec lastRise;
    unsigned int clickCount;
} HI_SwitchInfo;

HI_SwitchCallback callbackFunc;
static HI_SwitchInfo switchInfos[HI_NUM_GPIOS];
static struct pollfd pollFds[HI_NUM_GPIOS];
static struct gpiod_chip *gpioChip = NULL;
static volatile sig_atomic_t hiRunning = 0;
static pthread_t monitorThread;

static long diffMs(const struct timespec *newTs, const struct timespec *oldTs)
{
    long secDiff = newTs->tv_sec - oldTs->tv_sec;
    long nsecDiff = newTs->tv_nsec - oldTs->tv_nsec;
    return secDiff * 1000 + nsecDiff / 1000000;
}
// Initialize switch monitoring (must call before others)
int hiSwitchMonitorInit(void)
{
    int ret;

    gpioChip = gpiod_chip_open(HI_CHIP_DEVICE);
    if (!gpioChip)
    {
        perror("HI MOD gpiod_chip_open");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < HI_NUM_GPIOS; ++i)
    {
        switchInfos[i].line = gpiod_chip_get_line(gpioChip, lineOffsets[i]);
        if (!switchInfos[i].line)
        {
            fprintf(stderr, "HI MOD Failed to get line %u\n", lineOffsets[i]);
            return EXIT_FAILURE;
        }
        // ret = gpiod_line_request_rising_edge_events(switchInfos[i].line, consumerName);
        ret = gpiod_line_request_both_edges_events(switchInfos[i].line, consumerName);
        if (ret < 0)
        {
            fprintf(stderr, "HI MOD Cannot request events for line %u\n", lineOffsets[i]);
            return EXIT_FAILURE;
        }
        switchInfos[i].fd = gpiod_line_event_get_fd(switchInfos[i].line);
        switchInfos[i].lastRise.tv_sec = 0;
        switchInfos[i].lastRise.tv_nsec = 0;
        switchInfos[i].clickCount = 0;

        pollFds[i].fd = switchInfos[i].fd;
        pollFds[i].events = POLLIN;
    }
    return 0;
}

// Clean up resources
void hiSwitchMonitorCleanup(void)
{
    if (gpioChip)
    {
        for (int i = 0; i < HI_NUM_GPIOS; ++i)
        {
            gpiod_line_release(switchInfos[i].line);
        }
        callbackFunc = NULL;
        gpiod_chip_close(gpioChip);
        gpioChip = NULL;
    }
}

// Monitoring loop executed in thread
void *monitorRoutine(void *arg)
{
    UNUSED(arg);

    struct gpiod_line_event evt;
    struct timespec now;
    int ret;
    long delta;

    while (hiRunning)
    {
        ret = poll(pollFds, HI_NUM_GPIOS, POLL_TIMEOUT_MS);
        if (ret < 0)
        {
            if (errno == EINTR)
                continue;
            perror("HI MOD GPIO poll Error");
            break;
        }
        // Handle edge events
        for (int i = 0; i < HI_NUM_GPIOS; ++i)
        {
            if (pollFds[i].revents & POLLIN)
            {
                if (gpiod_line_event_read(switchInfos[i].line, &evt) == 0 &&
                    evt.event_type == GPIOD_LINE_EVENT_RISING_EDGE)
                {
                    struct timespec currentTs = evt.ts;
                    if (switchInfos[i].clickCount == 0)
                    {
                        switchInfos[i].clickCount = 1;
                    }
                    else
                    {
                        delta = diffMs(&currentTs, &switchInfos[i].lastRise);
                        if (delta <= CLICK_WINDOW_MS)
                        {
                            switchInfos[i].clickCount++;
                        }
                        else
                        {
                            // previous sequence expired; callbackFunc and start new
                            if (callbackFunc)
                            {
                                callbackFunc(i, switchInfos[i].clickCount);
                            }
                            switchInfos[i].clickCount = 1;
                        }
                    }

                    switchInfos[i].lastRise = currentTs;
                }
                else if (gpiod_line_event_read(switchInfos[i].line, &evt) == 0 && evt.event_type == GPIOD_LINE_EVENT_FALLING_EDGE)
                {
                    // Handle falling edge for press-release detection
                    if (i == 3) // WIFI button index
                    {
                        // Trigger callback immediately on button release (falling edge)
                        if (callbackFunc)
                        {
                            callbackFunc(i, 1); // Single event for press-release
                        }
                        switchInfos[i].clickCount = 0;
                        switchInfos[i].lastRise.tv_sec = 0;
                    }
                }
            }
        }
        // Check for sequence timeouts
        clock_gettime(CLOCK_MONOTONIC, &now);
        for (int i = 0; i < HI_NUM_GPIOS; ++i)
        {
            if (switchInfos[i].clickCount > 0)
            {
                delta = diffMs(&now, &switchInfos[i].lastRise);
                if (delta > CLICK_WINDOW_MS)
                {
                    if (callbackFunc)
                    {
                        callbackFunc(i, switchInfos[i].clickCount);
                    }
                    switchInfos[i].clickCount = 0;
                    switchInfos[i].lastRise.tv_sec = 0;
                }
            }
        }
    }

    hiSwitchMonitorCleanup();

    return NULL;
}

/**
 * Initialize and start monitoring switch lines on the given CPU core.
 * This will open the gpiochip, request edge events, and spawn a monitoring thread.
 * @param coreId the CPU core to pin the monitoring thread to
 * @return 0 on success, 1 on error
 */
int HI_start(int coreId)
{
    if (hiRunning)
        return EXIT_SUCCESS;

    int ret = hiSwitchMonitorInit();
    if (ret)
    {
        return ret;
    }

    hiRunning = 1;

    if (pthread_create(&monitorThread, NULL, monitorRoutine, NULL) != 0)
    {
        perror("HI_MOD pthread_create failed.");
        return EXIT_FAILURE;
    }
    else
    {
        printf("HI_MOD Monitor thread started.\n");
    }

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(coreId, &cpuset);
    pthread_setaffinity_np(monitorThread, sizeof(cpuset), &cpuset);

    return EXIT_SUCCESS;
}

// Stop monitoring: signals thread to exit, joins, and cleans up resources
int HI_stop(void)
{
    if (!hiRunning)
        return EXIT_SUCCESS;
    if (!monitorThread)
        return EXIT_FAILURE;
    hiRunning = 0;
    pthread_join(monitorThread, NULL);

    return EXIT_SUCCESS;
}

// Register a callback for a specific switch index (0..HI_NUM_GPIOS-1)
void HI_SwitchRegisterCallback(HI_SwitchCallback cb)
{
    callbackFunc = cb;
}

#if 0
void exampleCallback(HI_EN_SWITCH gpio, unsigned int count) {
    printf("Switch%u click sequence count: %u\n", gpio, count);
}

int main(void) {
    HI_SwitchRegisterCallback(exampleCallback);
    if (HI_start(2) < 0)
        return EXIT_FAILURE;
    sleep(100);
    HI_stop();
    return EXIT_SUCCESS;
}
#endif
