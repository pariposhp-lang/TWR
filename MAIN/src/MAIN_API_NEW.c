/****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|                Copyright 2025 Mistral Solutions Pvt Ltd.               |**
**|                          ALL RIGHTS RESERVED.                          |**
**|                                                                        |**
**| This software is protected by copyright law, international agreement   |**
**| and other intellectual property rights. This software may be used only |**
**| in accordance with the terms of such license and with the inclusion of |**
**| the above copyright notice.                                            |**
**|                                                                        |**
**| This software or any other copies thereof are not be provided or       |**
**| otherwise made available to any other person. No title to and/or       |**
**| ownership of the software is hereby transferred.                       |**
**|                                                                        |**
**+------------------------------------------------------------------------+**
****************************************************************************/

/*Just For Testing Purpose - Delete Later*/
#define GPIO_MODE 0

/*
 *====================
 * Includes
 *====================
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <sched.h>
#include <poll.h>

#include "MAIN_API.h"
#include "mainCore.h"
#include "mainExtern.h"
#include "mainError.h"
#include "rcpError.h"

#include "spTypedef.h"
#include "spDefines.h"
#include "spGlobals.h"
#include "core5_processor.h"
#include "spCore.h"
#include "HI_API.h"
#include "VideoStreamer_API.h"

#include "mainDebugMsg.h"
#include "debug_utils.h"

#include <zmq.h>
#include <PCIe_Module.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include "wifi_remote.h"

#include <sys/timerfd.h>

/*====================
 * Defines and Typedefs
 *====================*/

#define SP_SUCCESS (0)
#define SP_FAILURE (1)

#define STATUS_HANDLER(Status) \
    if (Status != SP_SUCCESS)  \
        return Status;

#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

#define DATA_SIZE 1024 * 1024

#define RANGE_CMD_ID 0x0A02
#define WIFI_CMD_ID 0x0A08
#define MODE_CMD_ID 0x0A03
#define LOG_CMD_ID 0x0A05
#define PLAYBACK_CMD_ID 0x0A06
#define READBACK_CMD_ID 0x0A07

#define MAX_ROWS 2048
#define MAX_COLS 128
#define MAX_LINE 4096

/*====================
 * Global Variables
 *====================*/

/*ZMQ globals (shared)*/
void *g_zmq_context = NULL;
void *g_zmq_socket = NULL;
void *g_pub_socket = NULL;
void *g_pub_socket_wifi = NULL;

/*Shared radar globals*/
static RadarMode last_mode = MODE_STANDBY;
static RadarMode new_mode;
static RadarRange new_range;
static int new_num_targets;

int subchoice = 0;

static volatile unsigned int g_selected_range_m = 4;

/*Flags*/
int Send_Data_FLag = 1;
int wifiEnable = 1;
volatile int range_flag = 0;
volatile int wifi_flag = 0;
volatile int log_flag = 0;
volatile int mode_flag = 0;
volatile int lcd_flag = 0;

static pthread_t pub_thread;
static pthread_t data_thread;
static volatile int start_wifi_stream = 0;
static volatile int start_hmi_stream = 0;

static const char *ERROR_LOG_PATH = "/home/orin/codes/SAR2D/RC_Ver2/logs/error.log";

// static pthread_mutex_t pub_mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t event_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t event_cond = PTHREAD_COND_INITIALIZER;

/* Wi-Fi Remote Module Implementation */
static int wifi_running = 0;
static pthread_t wifi_server_thread;

/*Sample file paths and buffers used for demo sending*/ /*TO BE DELETED LATER*/
// const char *pathsActual[3] = {
//     "Tgt6/Actual_out_2025-10-08_12-29-43.bin",
//     "Tgt7/Actual_out_2025-10-08_12-32-54.bin",
//     "Tgt8/Actual_out_2025-10-08_12-35-05.bin"};

// const char *pathsNormal[3] = {
//     "Tgt6/Normal_out_2025-10-08_12-29-43.bin",
//     "Tgt7/Normal_out_2025-10-08_12-32-54.bin",
//     "Tgt8/Normal_out_2025-10-08_12-35-05.bin"};

const char *pathsActual[3] = {
    "RadarTest/frame_000001.bin",
    "RadarTest/frame_000002.bin",
    "RadarTest/frame_000003.bin"};

const char *pathsNormal[3] = {
    "RadarTest/frame_000001.bin",
    "RadarTest/frame_000002.bin",
    "RadarTest/frame_000003.bin"};

#define WIDTH 400
#define HEIGHT 100

float f32ActualData[WIDTH][HEIGHT];
float f32NormalData[WIDTH][HEIGHT];

float u32DRTargetRange[10];
float u32DRTargetAz[10];

static int csvTrackerData[MAX_ROWS][MAX_COLS];
static int csvRowCount = 0;
static int csvColCount[MAX_ROWS];

int framecount = 0;

/*TEST VARIABLES*/
int test_flag = 0;

extern float g_h_actual_debug[SP_GRID_SIZE];

static FILE *g_tracker_fp = NULL;
static int g_tracker_csv_initialized = 0;

int OS = 0;

#pragma pack(push, 1)
typedef struct
{
    unsigned short header;
    uint16_t commandId;      // 0x0B08
    uint16_t size;           // 0x0008
    uint8_t operationMode;   // 1=TX,2=BITE,3=CAL
    uint8_t range;           // 1=4m,2=8m,3=20m
    uint8_t activeMode;      // 1=Normal,2=Tracker,3=Doppler
    uint8_t systemPowerMode; // 1=Standby,2=Active,3=HighPen
    uint8_t log;             // 1=Enable,2=Disable
    uint8_t playback;        // 1=Enable,2=Disable
    uint8_t readback;        // 1=Enable,2=Disable
    uint8_t batteryLevel;    // 1–100
    unsigned short footer;
} RC_ConfigPacket;
#pragma pack(pop)

/* Initialize RC_ConfigPacket with default values */
static RC_ConfigPacket cfg = {
    .header = 0x1234,
    .commandId = 0x0B08,
    .size = 0x0008,
    .operationMode = 1,   // TX mode (default)
    .range = 2,           // 8m range (default)
    .activeMode = 1,      // Normal mode (default)
    .systemPowerMode = 2, // Active (default)
    .log = 2,             // Disabled (default)
    .playback = 2,        // Disabled (default)
    .readback = 2,        // Disabled (default)
    .batteryLevel = 85,   // 85% (default)
    .footer = 0x5678};

void *wifi_ZMQ_server(void *arg);

/* Only set a flag & unblock waiters inside signal handler */
/* request_shutdown_from_signal:
 *   Simple async-signal-safe routine to mark termination requested and
 *   release semaphores so other threads can wake up and exit.
 */
static void request_shutdown_from_signal(int sig)
{
    UNUSED(sig);
    SP_TERMINATE_FLAG = 1;

    Send_Data_FLag = 0;

    /* Unblock any waiting threads (async-signal-safe calls only) */
    sem_post(&shared_rx_buffer.sem_data_ready);
    sem_post(&render_buffer.sem_image_ready);
    sem_post(&sem_start_Rx);
    sem_post(&sem_Rx_next);
}

/* is_config_changed:
 *   Compare proposed new mode/range/target count with current shared
 *   config. Returns 1 if any value differs, 0 otherwise.
 */
int is_config_changed(RadarMode new_mode, RadarRange new_range,
                      int new_num_targets)
{
    if (new_mode != config.mode || new_range != config.range || new_num_targets != SP_NUM_TARGETS)
        return 1;
    return 0;
}

/* print_targets:
 *   Small helper to dump target settings to stdout for debugging.
 */
static void print_targets(int num_p, const float *Range_p, const float *Az_p, const float *El_p)
{
    printf("Target Settings:\n");
    printf("Num_tgt:%d\n", num_p);
    printf("Target Range=[");
    for (int i = 0; i < num_p; i++)
        printf("%s%.2f", i ? ", " : "", Range_p[i]);
    printf("] m \n");
    printf("Target_Az=[");
    for (int i = 0; i < num_p; i++)
        printf("%s%.1f", i ? ", " : "", Az_p[i]);
    printf("] deg\n");
    printf("Target_elev  =[");
    for (int i = 0; i < num_p; i++)
        printf("%s%.1f", i ? ", " : "", El_p[i]);
    printf("] deg\n");
}

/* apply_mode_grid:
 *   Configure the physical grid parameters for the three video streamers
 *   based on the selected radar range (mode_idx).
 */
static void apply_mode_grid(StreamerHandle hBP, StreamerHandle hActual, StreamerHandle hMode, int mode_idx)
{
    float down_cm, cross_cm, step_down_cm, step_cross_cm;

    switch (mode_idx)
    {
    case RANGE_4M:
        down_cm = 400.f;
        cross_cm = 300.f;
        step_down_cm = 50.f;
        step_cross_cm = 10.f;
        break;
    case RANGE_8M:
        down_cm = 800.f;
        cross_cm = 600.f;
        step_down_cm = 100.f;
        step_cross_cm = 20.f;
        break;
    case RANGE_20M:
        down_cm = 2000.f;
        cross_cm = 1200.f;
        step_down_cm = 200.f;
        step_cross_cm = 50.f;
        break;
    default:
        down_cm = 800.f;
        cross_cm = 600.f;
        step_down_cm = 100.f;
        step_cross_cm = 20.f;
        break;
    }

    vs_set_physical_grid_cm(hBP, down_cm, cross_cm, step_down_cm, step_cross_cm);
    vs_set_physical_grid_cm(hActual, down_cm, cross_cm, step_down_cm, step_cross_cm);
    vs_set_physical_grid_cm(hMode, down_cm, cross_cm, step_down_cm, step_cross_cm);
}

/* parse_json_int_field:
 *   Lightweight helper to find an integer field in a JSON-like buffer.
 *   Not a full JSON parser; used for simple field extraction from commands.
 *   Returns 0 on success, -1 on failure.
 */
static int parse_json_int_field(const char *buf, const char *fieldname, int *out)
{
    const char *p = strstr(buf, fieldname);
    if (!p)
        return -1;
    if (sscanf(p, "\"%*[^\\\"]\"%*[^0-9]%d", out) == 1)
        return 0;
    return -1;
}

/* zmq_connect_to_gui:
 *   Create a REQ socket and connect to the GUI at a predefined address.
 *   Returns 0 on success, -1 on failure.
 */
int zmq_connect_to_gui()
{
    const char *GUI_ADDR = "tcp://127.0.0.1:5000";

    g_zmq_context = zmq_ctx_new();
    if (!g_zmq_context)
    {
        printf("[ZMQ] Failed to create context\n");
        return -1;
    }

    g_zmq_socket = zmq_socket(g_zmq_context, ZMQ_REQ);
    if (!g_zmq_socket)
    {
        printf("[ZMQ] Failed to create REQ socket\n");
        return -1;
    }

    printf("[ZMQ] Connecting to GUI at %s...\n", GUI_ADDR);

    if (zmq_connect(g_zmq_socket, GUI_ADDR) != 0)
    {
        printf("[ZMQ] Connection error: %s\n", zmq_strerror(errno));
        return -1;
    }

    printf("[ZMQ] Connection established successfully.\n\n");
    return 0;
}

/* read_int_menu:
 *   Robustly read an integer from stdin, skipping leading whitespace and
 *   handling EINTR. Returns 1 on success (and sets *out), 0 on EOF/error.
 */
static int read_int_menu(int *out)
{
    char buf[64];

    for (;;)
    {
        errno = 0;
        if (!fgets(buf, sizeof buf, stdin))
        {
            if (errno == EINTR)
            {
                continue;
            }
            return 0;
        }

        char *p = buf;
        while (isspace((unsigned char)*p))
            p++;

        if (*p == '\0')
        {
            printf("Please enter a number: ");
            fflush(stdout);
            continue;
        }

        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (p == end)
        {
            printf("Invalid input. Please enter a number: ");
            fflush(stdout);
            continue;
        }

        *out = (int)v;
        return 1;
    }
}

/* send_json_command:
 *   Construct a small JSON-like command string and send it to the GUI via
 *   the REQ socket. Waits for a reply. Returns 0 on success, -1 on failure.
 */
int send_json_command(uint16_t CommandId, uint16_t MSgFlag)
{
    if (!g_zmq_socket)
    {
        printf("[ZMQ] ERROR: GUI socket not initialized! Call zmq_connect_to_gui() first.\n");
        return -1;
    }

    char json_str[256];

    snprintf(json_str, sizeof(json_str),
             "{ \"CommandId\": %u, "
             "\"MsgFlag\": %u, "
             "\"MsgFooter\": 22136, "
             "\"MsgHeader\": 4660, "
             "\"MsgSize\": 1 }",
             CommandId, MSgFlag);

    printf("[ZMQ] Sending JSON: %s\n", json_str);

    int rc = zmq_send(g_zmq_socket, json_str, strlen(json_str), 0);
    if (rc == -1)
    {
        printf("[ZMQ] Send failed: %s\n", zmq_strerror(errno));
        return -1;
    }

    char reply[128] = {0};
    zmq_recv(g_zmq_socket, reply, sizeof(reply), 0);
    printf("[ZMQ] GUI Reply: %s\n", reply);

    return 0;
}

/* init_publisher:
 *   Create a PUB socket and bind on port 5002 for broadcasting binary
 *   raw data frames to subscribers.
 */
void init_publisher()
{
    g_zmq_context = zmq_ctx_new();
    g_pub_socket = zmq_socket(g_zmq_context, ZMQ_PUB);

    if (zmq_bind(g_pub_socket, "tcp://*:5002") != 0)
    {
        printf("PUB bind failed: %s\n", zmq_strerror(errno));
        return;
    }

    printf("PUB ready at tcp://*:5002\n");

    usleep(200 * 1000); // 200 ms
}

/* init_publisher_wifi:
 *   Create a PUB socket and bind on port 5002 for broadcasting binary
 *   raw data frames to subscribers over Wi-Fi.
 */
void init_publisher_wifi()
{
    g_zmq_context = zmq_ctx_new();
    g_pub_socket_wifi = zmq_socket(g_zmq_context, ZMQ_PUB);

    if (zmq_bind(g_pub_socket_wifi, "tcp://*:5002") != 0)
    {
        printf("PUB bind failed: %s\n", zmq_strerror(errno));
        return;
    }

    printf("PUB ready at tcp://*:5002\n");

    usleep(200 * 1000); // 200 ms
}

/* load_float_arrays:
 *   Load two float arrays from binary files for demo sending.
 *   Uses predefined file paths in pathsActual and pathsNormal.
 */
void load_float_arrays()
{
    const char *fileA = pathsActual[framecount];
    const char *fileB = pathsNormal[framecount];

    FILE *fp1 = fopen(fileA, "rb");
    if (!fp1)
    {
        printf("Error opening %s\n", fileA);
        perror("fopen");
        return;
    }

    int FF = fread(&f32ActualData[0][0], sizeof(float), WIDTH * HEIGHT, fp1);
    if (FF)
    {
    }
    fclose(fp1);

    FILE *fp2 = fopen(fileB, "rb");
    if (!fp2)
    {
        printf("Error opening %s\n", fileB);
        return;
    }
    int FF2 = fread(&f32NormalData[0][0], sizeof(float), WIDTH * HEIGHT, fp2);
    if (FF2)
    {
    }
    fclose(fp2);
}

void load_doppler_float_arrays()
{
    char fileActual[256];
    char fileRange[256];
    char fileAz[256];

    const char *basePath = "/home/orin/codes/SAR2D/RC_Ver2f/build/bin/DopplerModeoutput";

    switch (framecount)
    {
    case 0:
        sprintf(fileActual, "%s/ActualData/DR_Actual_out_F000001.bin", basePath);
        sprintf(fileRange, "%s/centroid/DR_CrossRange_pix_F000128.bin", basePath);
        sprintf(fileAz, "%s/centroid/DR_DownRange_pix_F000128.bin", basePath);
        break;

    case 1:
        sprintf(fileActual, "%s/ActualData/DR_Actual_out_F000002.bin", basePath);
        sprintf(fileRange, "%s/centroid/DR_CrossRange_pix_F000256.bin", basePath);
        sprintf(fileAz, "%s/centroid/DR_DownRange_pix_F000256.bin", basePath);
        break;

    case 2:
        sprintf(fileActual, "%s/ActualData/DR_Actual_out_F000003.bin", basePath);
        sprintf(fileRange, "%s/centroid/DR_CrossRange_pix_F000384.bin", basePath);
        sprintf(fileAz, "%s/centroid/DR_DownRange_pix_F000384.bin", basePath);
        break;

    case 3:
        sprintf(fileActual, "%s/ActualData/DR_Actual_out_F000004.bin", basePath);
        sprintf(fileRange, "%s/centroid/DR_CrossRange_pix_F000512.bin", basePath);
        sprintf(fileAz, "%s/centroid/DR_DownRange_pix_F000512.bin", basePath);
        break;

    default:
        printf("Invalid framecount\n");
        return;
    }

    /* --------------------------------------------------
       Load Actual Doppler Image (400 x 100 float)
       -------------------------------------------------- */
    FILE *fp1 = fopen(fileActual, "rb");
    if (!fp1)
    {
        printf("Error opening %s\n", fileActual);
        perror("fopen");
        return;
    }

    size_t read1 = fread(&f32ActualData[0][0], sizeof(float), WIDTH * HEIGHT, fp1);
    fclose(fp1);

    if (read1 != WIDTH * HEIGHT)
    {
        printf("Warning: Expected %d floats, read %lu\n", WIDTH * HEIGHT, read1);
    }

    /* --------------------------------------------------
       Load Target Range (10 floats)
       -------------------------------------------------- */
    FILE *fp2 = fopen(fileRange, "rb");
    if (!fp2)
    {
        printf("Error opening %s\n", fileRange);
        return;
    }

    size_t read2 = fread(u32DRTargetRange, sizeof(float), 10, fp2);
    fclose(fp2);

    if (read2 != 10)
    {
        printf("Warning: Expected 10 floats, read %lu\n", read2);
    }

    /* --------------------------------------------------
       Load Target AZ (10 floats)
       -------------------------------------------------- */
    FILE *fp3 = fopen(fileAz, "rb");
    if (!fp3)
    {
        printf("Error opening %s\n", fileAz);
        return;
    }

    size_t read3 = fread(u32DRTargetAz, sizeof(float), 10, fp3);
    fclose(fp3);

    if (read3 != 10)
    {
        printf("Warning: Expected 10 floats, read %lu\n", read3);
    }

    printf("[DOPPLER] Loaded frame %d | Image:%lu Range:%lu Az:%lu\n",
           framecount, read1, read2, read3);
}

void readCsvFile(const char *filePath)
{
    FILE *fp = fopen(filePath, "r");
    if (!fp)
    {
        perror("Error opening CSV file");
        return;
    }

    char line[MAX_LINE];
    csvRowCount = 0;

    /* Clear old data */
    memset(csvTrackerData, 0, sizeof(csvTrackerData));
    memset(csvColCount, 0, sizeof(csvColCount));

    while (fgets(line, sizeof(line), fp))
    {
        /* Remove newline */
        line[strcspn(line, "\r\n")] = '\0';

        int col = 0;

        char *token = strtok(line, ",");

        while (token && col < MAX_COLS)
        {
            csvTrackerData[csvRowCount][col] = atoi(token);
            col++;
            token = strtok(NULL, ",");
        }

        csvColCount[csvRowCount] = col;
        csvRowCount++;

        if (csvRowCount >= MAX_ROWS)
            break;
    }

    fclose(fp);

    /* -------- Debug print (first few rows) -------- */
    printf("\nCSV READ RESULT:\n");
    for (int r = 0; r < csvRowCount && r < 10; r++)
    {
        printf("Row %d: ", r);
        for (int c = 0; c < csvColCount[r]; c++)
        {
            printf("%d ", csvTrackerData[r][c]);
        }
        printf("\n");
    }
}

static int read_next_tracker_row(int *cols, int *numCols)
{
    char line[MAX_LINE];

    if (!g_tracker_csv_initialized)
    {
        g_tracker_fp = fopen("/home/orin/codes/SAR2D/RC_Ver2f/Modules/MAIN/src/tracker_icd.csv", "r");
        if (!g_tracker_fp)
        {
            perror("Failed to open tracker_icd.csv");
            return -1;
        }

        /* Skip header */
        if (!fgets(line, sizeof(line), g_tracker_fp))
        {
            perror("Failed to read CSV header");
            return -1;
        }

        g_tracker_csv_initialized = 1;
    }

    if (!fgets(line, sizeof(line), g_tracker_fp))
    {
        /* EOF → rewind */
        rewind(g_tracker_fp);

        /* Skip header again */
        if (!fgets(line, sizeof(line), g_tracker_fp))
            return -1;

        if (!fgets(line, sizeof(line), g_tracker_fp))
            return -1;
    }

    line[strcspn(line, "\r\n")] = '\0';

    int col = 0;
    char *token = strtok(line, ",");

    while (token && col < MAX_COLS)
    {
        cols[col++] = atoi(token);
        token = strtok(NULL, ",");
    }

    *numCols = col;
    return 0;
}

typedef struct
{
    int col[MAX_COLS];
    int colCount;
} tracker_row_t;

int read_tracker_frame(tracker_row_t *rows, uint8_t *trackerCount)
{
    int col[MAX_COLS];
    int colCount = 0;

    /* Read first row */
    if (read_next_tracker_row(col, &colCount) != 0)
        return -1;

    /* Validate tracker count BEFORE casting */
    if (col[1] < 0 || col[1] > MAX_TARGETS)
    {
        printf("Invalid trackerCount in CSV: %d\n", col[1]);
        return -1;
    }

    *trackerCount = (uint8_t)col[1];

    memcpy(rows[0].col, col, sizeof(int) * colCount);
    rows[0].colCount = colCount;

    /* Read remaining targets of same frame */
    for (uint8_t i = 1; i < *trackerCount; i++)
    {
        if (read_next_tracker_row(col, &colCount) != 0)
            return -1;

        memcpy(rows[i].col, col, sizeof(int) * colCount);
        rows[i].colCount = colCount;
    }

    return 0;
}

void send_raw_bin_packet(int Mode)
{
    const char *topic = "Rawdata";
    size_t topicLen = strlen(topic);

    uint16_t header = 0x1234;
    uint16_t footer = 0x5678;
    uint16_t id = 0x0A0A;

    /* ---------------- Command ID ---------------- */
    if (new_mode == MODE_TRACKING)
        id = 0x0A0B;
    else if (new_mode == MODE_DOPPLER)
        id = 0x0A0C;
    else
        id = 0x0A0A;

#if 1 // ANDROID
    if (new_mode == MODE_TRACKING)// && wifi_running)
    {
        printf("Sending tracker frame over Wi-Fi...\n");

        /* --------------------------------------------------
               STEP 1: Read ONE FULL FRAME
        -------------------------------------------------- */
        tracker_row_t frameRows[MAX_TARGETS];
        uint8_t trackerCount = 0;

        if (read_tracker_frame(frameRows, &trackerCount) != 0)
        {
            printf("Failed to read tracker frame\n");
            return;
        }

        /* --------------------------------------------------
           STEP 2: Calculate datasize (MATCH GUI FORMAT)
           -------------------------------------------------- */
        uint32_t datasize = 0;

        datasize += sizeof(float) * WIDTH * HEIGHT; // image
        datasize += sizeof(uint8_t);                // trackerCount
        datasize += sizeof(uint8_t);                // global trackerEnable

        for (uint8_t t = 0; t < trackerCount; t++)
        {
            uint8_t history = (uint8_t)frameRows[t].col[3];

            datasize += sizeof(uint8_t);                // targetId
            datasize += sizeof(uint8_t);                // history
            datasize += history * 2 * sizeof(uint16_t); // coordinates
            datasize += sizeof(uint8_t);                // missFlag
            datasize += sizeof(uint8_t);                // targetState
        }

        /* --------------------------------------------------
           STEP 3: Allocate packet buffer
           -------------------------------------------------- */
        size_t bufferSize =
            topicLen +
            sizeof(uint16_t) + // header
            sizeof(uint16_t) + // id
            sizeof(uint32_t) + // datasize
            datasize +
            sizeof(uint16_t); // footer

        uint8_t *buffer = (uint8_t *)malloc(bufferSize);
        if (!buffer)
        {
            perror("malloc failed");
            return;
        }

        uint32_t offset = 0;

        /* --------------------------------------------------
           STEP 4: Header section
           -------------------------------------------------- */
        memcpy(buffer + offset, topic, topicLen);
        offset += topicLen;

        memcpy(buffer + offset, &header, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        memcpy(buffer + offset, &id, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        memcpy(buffer + offset, &datasize, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        /* --------------------------------------------------
           STEP 5: Actual image
           -------------------------------------------------- */
        memcpy(buffer + offset,
               &f32ActualData[0][0],
               sizeof(float) * WIDTH * HEIGHT);

        offset += sizeof(float) * WIDTH * HEIGHT;

        /* --------------------------------------------------
           STEP 6: trackerCount + GLOBAL Enable
           -------------------------------------------------- */
        memcpy(buffer + offset, &trackerCount, sizeof(uint8_t));
        offset += sizeof(uint8_t);

        uint8_t trackerEnable = 1; // 1 = enabled
        memcpy(buffer + offset, &trackerEnable, sizeof(uint8_t));
        offset += sizeof(uint8_t);

        /* --------------------------------------------------
           STEP 7: Pack ALL targets
           -------------------------------------------------- */
        for (uint8_t t = 0; t < trackerCount; t++)
        {
            int *col = frameRows[t].col;

            uint8_t targetId = (uint8_t)col[2];
            uint8_t history = (uint8_t)col[3];
            uint8_t missFlag = (uint8_t)col[4];
            uint8_t targetState = (uint8_t)col[5];

            memcpy(buffer + offset, &targetId, sizeof(uint8_t));
            offset += sizeof(uint8_t);

            memcpy(buffer + offset, &history, sizeof(uint8_t));
            offset += sizeof(uint8_t);

            int coordIdx = 6;

            for (uint8_t i = 0; i < history; i++)
            {
                uint16_t x = (uint16_t)col[coordIdx++];
                uint16_t y = (uint16_t)col[coordIdx++];

                memcpy(buffer + offset, &x, sizeof(uint16_t));
                offset += sizeof(uint16_t);

                memcpy(buffer + offset, &y, sizeof(uint16_t));
                offset += sizeof(uint16_t);
            }

            memcpy(buffer + offset, &missFlag, sizeof(uint8_t));
            offset += sizeof(uint8_t);

            memcpy(buffer + offset, &targetState, sizeof(uint8_t));
            offset += sizeof(uint8_t);
        }

        /* --------------------------------------------------
           STEP 8: Footer
           -------------------------------------------------- */
        memcpy(buffer + offset, &footer, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        /* --------------------------------------------------
           SAFETY CHECK
           -------------------------------------------------- */
        if (offset != bufferSize)
        {
            printf("SIZE MISMATCH! offset=%u bufferSize=%lu\n",
                   offset, bufferSize);
        }

        /* --------------------------------------------------
           STEP 9: SEND
           -------------------------------------------------- */
        if (Mode == 1)
            zmq_send(g_pub_socket, buffer, bufferSize, 0);
        else
            zmq_send(g_pub_socket_wifi, buffer, bufferSize, 0);

        printf("[TRACKER FRAME SENT] targets=%d size=%lu\n",
               trackerCount, bufferSize);

        free(buffer);

        framecount++;
        if (framecount >= 3)
            framecount = 0;

        return;
    }
    // else
    // {
    //     printf("Sending tracker frame over HMI...\n");

    //     /* --------------------------------------------------
    //        STEP 1: Read tracker frame
    //     -------------------------------------------------- */
    //     tracker_row_t frameRows[MAX_TARGETS];
    //     uint8_t trackerCount = 0;

    //     if (read_tracker_frame(frameRows, &trackerCount) != 0)
    //     {
    //         printf("Failed to read tracker frame\n");
    //         return;
    //     }

    //     uint8_t trackerEnable = 1;

    //     /* --------------------------------------------------
    //        STEP 2: Calculate datasize
    //     -------------------------------------------------- */
    //     uint32_t datasize = 0;

    //     datasize += sizeof(float) * WIDTH * HEIGHT; // image
    //     datasize += sizeof(uint8_t);                // trackerCount

    //     for (uint8_t t = 0; t < trackerCount; t++)
    //     {
    //         uint8_t history = (uint8_t)frameRows[t].col[3];

    //         datasize += sizeof(uint8_t);                // targetId
    //         datasize += sizeof(uint8_t);                // history
    //         datasize += history * 2 * sizeof(uint16_t); // coordinates
    //         datasize += sizeof(uint8_t);                // missFlag
    //         datasize += sizeof(uint8_t);                // targetState
    //         datasize += sizeof(uint8_t);                // enableTracker
    //     }

    //     /* --------------------------------------------------
    //        STEP 3: Allocate packet buffer
    //     -------------------------------------------------- */
    //     size_t bufferSize =
    //         topicLen +
    //         sizeof(uint16_t) + // header
    //         sizeof(uint16_t) + // id
    //         sizeof(uint32_t) + // datasize
    //         datasize +
    //         sizeof(uint16_t); // footer

    //     uint8_t *buffer = (uint8_t *)malloc(bufferSize);

    //     if (!buffer)
    //     {
    //         perror("malloc failed");
    //         return;
    //     }

    //     uint32_t offset = 0;

    //     /* --------------------------------------------------
    //        STEP 4: Packet Header
    //     -------------------------------------------------- */
    //     memcpy(buffer + offset, topic, topicLen);
    //     offset += topicLen;

    //     memcpy(buffer + offset, &header, sizeof(uint16_t));
    //     offset += sizeof(uint16_t);

    //     memcpy(buffer + offset, &id, sizeof(uint16_t));
    //     offset += sizeof(uint16_t);

    //     memcpy(buffer + offset, &datasize, sizeof(uint32_t));
    //     offset += sizeof(uint32_t);

    //     /* --------------------------------------------------
    //        STEP 5: Copy Image
    //     -------------------------------------------------- */
    //     memcpy(buffer + offset,
    //            &f32ActualData[0][0],
    //            sizeof(float) * WIDTH * HEIGHT);

    //     offset += sizeof(float) * WIDTH * HEIGHT;

    //     /* --------------------------------------------------
    //        STEP 6: Tracker Count
    //     -------------------------------------------------- */
    //     memcpy(buffer + offset, &trackerCount, sizeof(uint8_t));
    //     offset += sizeof(uint8_t);

    //     /* --------------------------------------------------
    //        STEP 7: Pack Targets
    //     -------------------------------------------------- */
    //     for (uint8_t t = 0; t < trackerCount; t++)
    //     {
    //         int *col = frameRows[t].col;

    //         uint8_t targetId = (uint8_t)col[2];
    //         uint8_t history = (uint8_t)col[3];
    //         uint8_t missFlag = (uint8_t)col[4];
    //         uint8_t targetState = (uint8_t)col[5];

    //         int coordIdx = 6;

    //         /* Target ID */

    //         memcpy(buffer + offset, &targetId, sizeof(uint8_t));
    //         offset += sizeof(uint8_t);

    //         /* History / Coordinate count */

    //         memcpy(buffer + offset, &history, sizeof(uint8_t));
    //         offset += sizeof(uint8_t);

    //         /* Coordinates */

    //         for (uint8_t i = 0; i < history; i++)
    //         {
    //             uint16_t x = (uint16_t)col[coordIdx++];
    //             uint16_t y = (uint16_t)col[coordIdx++];

    //             memcpy(buffer + offset, &x, sizeof(uint16_t));
    //             offset += sizeof(uint16_t);

    //             memcpy(buffer + offset, &y, sizeof(uint16_t));
    //             offset += sizeof(uint16_t);
    //         }

    //         /* Miss Flag */

    //         memcpy(buffer + offset, &missFlag, sizeof(uint8_t));
    //         offset += sizeof(uint8_t);

    //         /* Target State */

    //         memcpy(buffer + offset, &targetState, sizeof(uint8_t));
    //         offset += sizeof(uint8_t);

    //         /* Tracker Enable */

    //         memcpy(buffer + offset, &trackerEnable, sizeof(uint8_t));
    //         offset += sizeof(uint8_t);
    //     }

    //     /* --------------------------------------------------
    //        STEP 8: Footer
    //     -------------------------------------------------- */
    //     memcpy(buffer + offset, &footer, sizeof(uint16_t));
    //     offset += sizeof(uint16_t);

    //     /* --------------------------------------------------
    //        SAFETY CHECK
    //     -------------------------------------------------- */
    //     if (offset != bufferSize)
    //     {
    //         printf("SIZE MISMATCH offset=%u bufferSize=%lu\n",
    //                offset, bufferSize);
    //     }

    //     /* --------------------------------------------------
    //        STEP 9: Send packet
    //     -------------------------------------------------- */
    //     if (Mode == 1)
    //         zmq_send(g_pub_socket, buffer, bufferSize, 0);
    //     else
    //         zmq_send(g_pub_socket_wifi, buffer, bufferSize, 0);

    //     printf("[TRACKER FRAME SENT] targets=%d size=%lu\n",
    //            trackerCount, bufferSize);

    //     free(buffer);

    //     framecount++;
    //     if (framecount == 3)
    //         framecount = 0;

    //     return;
    // }
#endif

    if (new_mode == MODE_DOPPLER)
    {
        /* --------------------------------------------------
           STEP 1: Calculate datasize
           -------------------------------------------------- */
        uint32_t datasize =
            (sizeof(float) * WIDTH * HEIGHT) + // Actual Doppler image
            (sizeof(float) * 10) +             // TargetRange
            (sizeof(float) * 10);              // TargetAZ

        /* --------------------------------------------------
           STEP 2: Allocate packet buffer
           -------------------------------------------------- */
        size_t bufferSize =
            topicLen +
            sizeof(uint16_t) + // header
            sizeof(uint16_t) + // id
            sizeof(uint32_t) + // datasize
            datasize +
            sizeof(uint16_t); // footer

        uint8_t *buffer = (uint8_t *)malloc(bufferSize);
        if (!buffer)
        {
            perror("malloc failed");
            return;
        }

        uint32_t offset = 0;

        /* --------------------------------------------------
           STEP 3: Packet Header
           -------------------------------------------------- */
        memcpy(buffer + offset, topic, topicLen);
        offset += topicLen;

        memcpy(buffer + offset, &header, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        memcpy(buffer + offset, &id, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        memcpy(buffer + offset, &datasize, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        /* --------------------------------------------------
           STEP 4: Copy Actual Doppler Image
           -------------------------------------------------- */
        memcpy(buffer + offset,
               &f32ActualData[0][0],
               sizeof(float) * WIDTH * HEIGHT);

        offset += sizeof(float) * WIDTH * HEIGHT;

        /* --------------------------------------------------
           STEP 5: Copy Target Range Coordinates
           -------------------------------------------------- */
        memcpy(buffer + offset,
               u32DRTargetRange,
               sizeof(float) * 10);

        offset += sizeof(float) * 10;

        /* --------------------------------------------------
           STEP 6: Copy Target AZ Coordinates
           -------------------------------------------------- */
        memcpy(buffer + offset,
               u32DRTargetAz,
               sizeof(float) * 10);

        offset += sizeof(float) * 10;

        /* --------------------------------------------------
           STEP 7: Footer
           -------------------------------------------------- */
        memcpy(buffer + offset, &footer, sizeof(uint16_t));
        offset += sizeof(uint16_t);

        /* --------------------------------------------------
           Safety check
           -------------------------------------------------- */
        if (offset != bufferSize)
        {
            printf("DOPPLER SIZE MISMATCH offset=%u bufferSize=%lu\n",
                   offset, bufferSize);
        }

        /* --------------------------------------------------
           STEP 8: Send Packet
           -------------------------------------------------- */
        if (Mode == 1)
            zmq_send(g_pub_socket, buffer, bufferSize, 0);
        else
            zmq_send(g_pub_socket_wifi, buffer, bufferSize, 0);

        printf("[DOPPLER FRAME SENT] size=%lu\n", bufferSize);

        free(buffer);

        framecount++;
        if (framecount == 4)
            framecount = 0;

        return;
    }

    /* ======================================================
       ============== NORMAL / OTHER MODES ==================
       ====================================================== */
       
    int datasize = sizeof(float) * WIDTH * HEIGHT;

    size_t bufferSize =
        topicLen +
        (3 * sizeof(uint16_t)) +
        sizeof(uint32_t) +
        (datasize * 2) +
        sizeof(uint16_t);

    uint8_t *buffer = (uint8_t *)malloc(bufferSize);
    if (!buffer)
    {
        perror("malloc failed");
        return;
    }

    memcpy(buffer, topic, topicLen);
    memcpy(buffer + topicLen, &header, sizeof(uint16_t));
    memcpy(buffer + topicLen + 2, &id, sizeof(uint16_t));
    memcpy(buffer + topicLen + 4, &datasize, sizeof(uint32_t));

    memcpy(buffer + topicLen + 8,
           &f32ActualData[0][0], datasize);
    memcpy(buffer + topicLen + 8 + datasize,
           &f32NormalData[0][0], datasize);

    memcpy(buffer + topicLen + 8 + (2 * datasize),
           &footer, sizeof(uint16_t));

    if (Mode == 1)
        zmq_send(g_pub_socket, buffer, bufferSize, 0);
    else
        zmq_send(g_pub_socket_wifi, buffer, bufferSize, 0);

    free(buffer);

    framecount++;
    if (framecount >= 3)
        framecount = 0;
}

/* copy_IQ_data:
 *   Thread-safe copier for IQ samples from shared_rx_buffer into a
 *   local float buffer for debugging or publishing.
 */
void copy_IQ_data(float *local_buffer, size_t size)
{
    pthread_mutex_lock(&shared_rx_buffer.lock);
    memcpy(local_buffer, g_h_actual_debug, size);
    pthread_mutex_unlock(&shared_rx_buffer.lock);
}

/* send_with_timer:
 *   High-level helper used by the demo loop. Loads data (from files
 *   by default) and sends frames repeatedly. Advances framecount.
 */
void send_with_timer(int Mode)
{
#if 1
    if (new_mode == MODE_DOPPLER)
    {
        load_doppler_float_arrays();
    }
    else
    {
        load_float_arrays();
    }
#else
    copy_IQ_data(&f32ActualData[0][0], sizeof(f32ActualData));
    copy_IQ_data(&f32NormalData[0][0], sizeof(f32NormalData));
#endif

    send_raw_bin_packet(Mode);
}

/* Individual HI input callbacks:
 *   These callbacks set flags and signal a condition variable so the
 *   main thread can process the change. Each is small and only uses
 *   async-safe APIs except for the cond/signal path which runs in normal context.
 */
static void range_select_cb(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw != eHI_RANGE)
        return;

    pthread_mutex_lock(&event_mutex);
    range_flag = clicks;
    pthread_cond_signal(&event_cond);
    pthread_mutex_unlock(&event_mutex);

    printf("[HI] RANGE switch clicks = %u\n", clicks);
}

/* wifi_en_cb:
 *   Callback for WIFI switch events. Sets wifi_flag and signals event_cond.
 */
static void wifi_en_cb(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw != eHI_WIFI)
        return;

    pthread_mutex_lock(&event_mutex);
    wifi_flag = clicks;
    pthread_cond_signal(&event_cond);
    pthread_mutex_unlock(&event_mutex);

    printf("[HI] WIFI switch clicks = %u\n", clicks);
}

/* log_toggle_cb:
 *   Callback for LOG switch events. Sets log_flag and signals event_cond.
 */
static void log_toggle_cb(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw != eHI_LOG)
        return;

    /* clicks>0 enables logging, 0 disables */
    if (clicks)
    {
        write_error_log("HI: LOG enabled\n");
        printf("[HI] LOG enabled\n");
    }
    else
    {
        write_error_log("HI: LOG disabled\n");
        printf("[HI] LOG disabled\n");
    }

    pthread_mutex_lock(&event_mutex);
    log_flag = clicks;
    pthread_cond_signal(&event_cond);
    pthread_mutex_unlock(&event_mutex);
}

/* modes_select_cb:
 *   Callback for MODES switch events. Sets mode_flag and signals event_cond.
 */
static void modes_select_cb(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw != eHI_MODES)
        return;

    pthread_mutex_lock(&event_mutex);
    mode_flag = clicks;
    pthread_cond_signal(&event_cond);
    pthread_mutex_unlock(&event_mutex);

    printf("[HI] MODES switch clicks = %u\n", clicks);
}

/* lcd_select_cb:
 *   Callback for LCD switch events. Sets lcd_flag and signals event_cond.
 */
static void lcd_select_cb(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw != eHI_LCD)
        return;

    pthread_mutex_lock(&event_mutex);
    lcd_flag = clicks;
    pthread_cond_signal(&event_cond);
    pthread_mutex_unlock(&event_mutex);

    printf("[HI] LCD switch clicks = %u\n", clicks);
}

/* hi_event_dispatcher:
 *   Central dispatcher registered with the HI module. Routes the
 *   incoming switch events to the appropriate handler above.
 */
static void hi_event_dispatcher(HI_EN_SWITCH sw, unsigned int clicks)
{
    if (sw == eHI_RANGE)
        range_select_cb(sw, clicks);
    else if (sw == eHI_WIFI)
        wifi_en_cb(sw, clicks);
    else if (sw == eHI_LOG)
        log_toggle_cb(sw, clicks);
    else if (sw == eHI_MODES)
        modes_select_cb(sw, clicks);
    else if (sw == eHI_LCD)
        lcd_select_cb(sw, clicks);
}

/* data_stream_thread:
 *   Thread function to send processed data frames over PUB socket
 *   when streaming is enabled.
 */
void *data_stream_thread(void *arg)
{
    (void)arg;

    printf("[PUB] Data stream thread started\n");

    while (start_hmi_stream)
    {
        send_with_timer(1);
        printf("*");
        usleep(100 * 1000); // 100 * 1000 100 ms → 10 FPS
    }

    printf("[PUB] Data stream thread exiting\n");
    return NULL;
}

/* raw_stream_thread:
 *   Thread function to send raw data frames over Wi-Fi PUB socket
 *   when streaming is enabled.
 */
void *raw_stream_thread(void *arg)
{
    (void)arg;

    printf("[PUB] Raw data stream thread started\n");

    while (wifi_running)
    {
        if (start_wifi_stream)
        {
            send_with_timer(2);
            printf("*");
            usleep(100 * 1000); // 100 * 1000 || 100 ms → 10 FPS
        }
    }

    printf("[PUB] Raw data stream thread exiting\n");
    return NULL;
}

/* Start_WiFi_Module:
 *   Function to start the Wi-Fi Remote Module, enabling hotspot
 *   and launching the ZMQ server thread.
 */
int Start_WiFi_Module()
{
    printf("Starting Wi-Fi Remote Module...\n");

    printf("Enabling Wi-Fi Hotspot...\n");

    if (wifi_running)
        return 1;

    /*Create hotspot using nmcli*/
    int ret = system("sudo nmcli device wifi hotspot ifname wlP1p1s0 ssid 'Jetson-Radar' password '1234567890'");
    if (ret == 0)
    {
        printf("Wi-Fi Hotspot started successfully\n");
        write_error_log("Wi-Fi Hotspot enabled\n");

        wifiEnable = 1;

        /*Wait for client connection and get details*/
        sleep(2);
        ret = system("sudo nmcli device wifi show");

        printf("Hotspot active. Waiting for client connections...\n");
        write_error_log("Waiting for client connections\n");
    }
    else
    {
        printf("Failed to start Wi-Fi Hotspot\n");
        write_error_log("Failed to start Wi-Fi Hotspot\n");
    }

#if 1
    /* Initialize and toggle GPIO for Wi-Fi module */
    // int gpio_fd = open("/sys/class/gpio/gpio17/value", O_WRONLY);
    int gpio_fd = open("/dev/gpiochip0", O_WRONLY);
    if (gpio_fd < 0)
    {
        perror("Failed to open GPIO");
        write_error_log("Failed to open GPIO for Wi-Fi module\n");
    }
    else
    {
        if (write(gpio_fd, "1", 1) < 0)
        {
            perror("Failed to write GPIO");
            write_error_log("Failed to toggle GPIO high\n");
        }
        else
        {
            printf("GPIO toggled HIGH for Wi-Fi module\n");
            write_error_log("GPIO toggled HIGH for Wi-Fi module\n");
        }
        close(gpio_fd);
    }
#endif

    pthread_create(&wifi_server_thread, NULL, wifi_ZMQ_server, NULL);
    pthread_detach(wifi_server_thread);

    printf("[WiFi] Remote ZMQ module started.\n");

    if (ret == 0)
    {
        wifi_running = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

void Stop_WiFi_Module()
{
    wifiEnable = 0;

    if (!wifi_running)
        return;

    printf("[WiFi] Stopping ZMQ Remote Module...\n");

    printf("Disabling Wi-Fi Hotspot...\n");

    /*Disable hotspot using nmcli*/
    int ret = system("sudo nmcli connection down 'Jetson-Hotspot'");
    if (ret == 0)
    {
        printf("Wi-Fi Hotspot stopped successfully\n");
        write_error_log("Wi-Fi Hotspot disabled\n");
    }
    else
    {
        printf("Failed to stop Wi-Fi Hotspot\n");
        write_error_log("Failed to stop Wi-Fi Hotspot\n");
    }

    wifi_running = 0;

    printf("[WiFi] Remote ZMQ module stopped.\n");
}

/* Menu_Options:
 *   Console menu used to manually command the radar system. Presents
 *   options, reads user input robustly via read_int_menu and issues
 *   corresponding JSON commands to the GUI or performs demo/send tasks.
 */

void Menu_Options(void)
{
    int Menu_Choice = 0;
    int subchoice = 0;
    uint16_t commandId = 0;

    printf("*********MENU SELECTION**********\n");
    printf("1.  Operation Mode Selection\n");
    printf("2.  Range Selection\n");
    printf("3.  Active Mode Selection\n");
    printf("4.  System Power Mode Selection\n");
    printf("5.  Data Request\n");
    printf("6.  Set Log Mode\n");
    printf("7.  Set Playback Mode\n");
    printf("8.  Set Readback Mode\n");
    printf("9.  Set Wi-Fi Mode\n");
    printf("10. Set Battery Level\n");
    printf("11. Exit\n");

    printf("*********************************\n");
    printf("Enter your choice: ");

    if (!read_int_menu(&Menu_Choice))
        return;

    printf("You selected option: %d\n", Menu_Choice);

    switch (Menu_Choice)
    {
    /* -------------------------------------------------- */
    /* OPERATION MODE */
    /* -------------------------------------------------- */
    case 1:
        commandId = 0x0A01;
        printf("Enter Operation Mode (1: TX, 2: BITE, 3: CAL): ");
        read_int_menu(&subchoice);

        if (subchoice == 1)
            printf("TX Mode selected.\n");
        else if (subchoice == 2)
            printf("BITE Mode selected.\n");
        else if (subchoice == 3)
            printf("CAL Mode selected.\n");
        else
            printf("Invalid selection. Keeping previous mode.\n");

        cfg.operationMode = subchoice;
        send_json_command(commandId, subchoice);
        break;

    /* -------------------------------------------------- */
    /* RANGE */
    /* -------------------------------------------------- */
    case 2:
        commandId = 0x0A02;
        printf("Enter Range (1: 4m, 2: 8m, 3: 20m): ");
        read_int_menu(&subchoice);

        if (subchoice == 1)
        {
            new_range = RANGE_4M;
            printf("4 m range selected.\n");
        }
        else if (subchoice == 2)
        {
            new_range = RANGE_8M;
            printf("8 m range selected.\n");
        }
        else if (subchoice == 3)
        {
            new_range = RANGE_20M;
            printf("20 m range selected.\n");
        }
        else
        {
            pthread_mutex_lock(&config_mutex);
            new_range = config.range;
            pthread_mutex_unlock(&config_mutex);

            printf("Keeping previous range setting: %d m\n",
                   new_range == RANGE_4M ? 4 : new_range == RANGE_20M ? 20
                                                                      : 8);
        }

        cfg.range = new_range;
        send_json_command(commandId, subchoice);
        break;

    /* -------------------------------------------------- */
    /* ACTIVE MODE */
    /* -------------------------------------------------- */
    case 3:
        commandId = 0x0A03;
        printf("Enter Active Mode (1: Normal, 2: Tracking, 3: Doppler, 4: Standby): ");
        read_int_menu(&subchoice);

        if (subchoice == 1)
        {
            new_mode = MODE_NORMAL;
            printf("Normal Mode selected.\n");
        }
        else if (subchoice == 2)
        {
            new_mode = MODE_TRACKING;
            printf("Tracking Mode selected.\n");
        }
        else if (subchoice == 3)
        {
            new_mode = MODE_DOPPLER;
            printf("Doppler Mode selected.\n");
        }
        else if (subchoice == 4)
        {
            new_mode = MODE_STANDBY;
            printf("Standby Mode selected.\n");
        }
        else
        {
            SP_TERMINATE_FLAG = 1;
        }

        cfg.activeMode = new_mode;
        send_json_command(commandId, subchoice);
        break;

    /* -------------------------------------------------- */
    /* SYSTEM POWER MODE */
    /* -------------------------------------------------- */
    case 4:
        commandId = 0x0A04;
        printf("Enter Power Mode (1: Standby, 2: Active, 3: High-Penetration): ");
        read_int_menu(&subchoice);

        if (subchoice == 1)
            printf("Standby Mode selected.\n");
        else if (subchoice == 2)
            printf("Active Mode selected.\n");
        else
            printf("High-Penetration Mode selected.\n");

        cfg.systemPowerMode = subchoice;
        send_json_command(commandId, subchoice);
        break;

    /* -------------------------------------------------- */
    /* DATA REQUEST */
    /* -------------------------------------------------- */
    case 5:
        commandId = 0x0A0C;

        start_hmi_stream = !start_hmi_stream;

        if (start_hmi_stream)
        {
            printf("\nInitializing ZMQ publisher...\n");
            init_publisher();

            pthread_create(&data_thread, NULL, data_stream_thread, NULL);

            printf("HMI stream started\n");

            pthread_detach(data_thread);
        }
        else
        {
            zmq_close(g_pub_socket);
            printf("HMI stream stopped\n");
        }
        break;

    /* -------------------------------------------------- */
    /* LOG / PLAYBACK / READBACK / WIFI */
    /* -------------------------------------------------- */
    case 6:
    case 7:
    case 8:
    case 9:
    {
        static const int commandIds[] = {0x0A05, 0x0A06, 0x0A07, 0x0A08};
        static const char *names[] = {"Log", "Playback", "Readback", "Wi-Fi"};

        int idx = Menu_Choice - 6;
        commandId = commandIds[idx];

        printf("Select %s Mode (1: Enable, 2: Disable): ", names[idx]);
        read_int_menu(&subchoice);

        if (subchoice == 1)
        {
            printf("%s Mode Enabled.\n", names[idx]);
            if (commandId == 0x0A08)
            {
                if (Start_WiFi_Module() == 1)
                {
                    printf("Wi-Fi Module started successfully.\n");
                }
                else
                {
                    printf("Failed to start Wi-Fi Module.\n");
                    return;
                }
            }
        }
        else if (subchoice == 2)
        {
            printf("%s Mode Disabled.\n", names[idx]);
            if (commandId == 0x0A08)
                Stop_WiFi_Module();
        }
        else
        {
            printf("Invalid selection. Keeping previous %s Mode.\n", names[idx]);
        }

        if (commandId == 0x0A05)
            cfg.log = subchoice;
        if (commandId == 0x0A06)
            cfg.playback = subchoice;
        if (commandId == 0x0A07)
            cfg.readback = subchoice;

        send_json_command(commandId, subchoice);
        break;
    }

    /* -------------------------------------------------- */
    /* BATTERY */
    /* -------------------------------------------------- */
    case 10:
        commandId = 0x0A09;
        printf("Select Battery Level (1 - 100): ");
        read_int_menu(&subchoice);

        if (subchoice >= 1 && subchoice <= 100)
            printf("Battery Level set to %d%%.\n", subchoice);
        else
            printf("Invalid Battery Level.\n");

        cfg.batteryLevel = subchoice;
        send_json_command(commandId, subchoice);
        break;

    /* -------------------------------------------------- */
    /* EXIT */
    /* -------------------------------------------------- */
    case 11:
        printf("Exit selected. Initiating shutdown...\n");

        SP_TERMINATE_FLAG = 1;
        Send_Data_FLag = 0;
        start_hmi_stream = 0;
        start_wifi_stream = 0;
        wifi_running = 0;

        Stop_WiFi_Module();

        sem_post(&shared_rx_buffer.sem_data_ready);
        sem_post(&render_buffer.sem_image_ready);
        sem_post(&sem_start_Rx);
        sem_post(&sem_Rx_next);
        return;

    default:
        printf("Invalid menu option.\n");
        break;
    }
}

/* print_banner:
 *   Print a stylized banner with program name, version and build date.
 */
void print_app_banner()
{
    printf("*************************************************************************************************************************************\n"
           "██╗     ██████╗ ██████╗ ███████╗   ███╗   ███╗███████╗   ████████╗██╗    ██╗██████╗    ██████╗  ██████╗    █████╗ ██████╗ ██████╗ \n"
           "██║     ██╔══██╗██╔══██╗██╔════╝   ████╗ ████║██╔════╝   ╚══██╔══╝██║    ██║██╔══██╗   ██╔══██╗██╔════╝   ██╔══██╗██╔══██╗██╔══██╗\n"
           "██║     ██████╔╝██║  ██║█████╗     ██╔████╔██║███████╗      ██║   ██║ █╗ ██║██████╔╝   ██████╔╝██║        ███████║██████╔╝██████╔╝\n"
           "██║     ██╔══██╗██║  ██║██╔══╝     ██║╚██╔╝██║╚════██║      ██║   ██║███╗██║██╔══██╗   ██╔══██╗██║        ██╔══██║██╔═══╝ ██╔═══╝ \n"
           "███████╗██║  ██║██████╔╝███████╗   ██║ ╚═╝ ██║███████║      ██║   ╚███╔███╔╝██║  ██║   ██║  ██║╚██████╗   ██║  ██║██║     ██║      \n"
           "*************************************************************************************************************************************\n");
    printf("╔══════════════════════════════════════════════════════════════════════╗\n");
    printf("║                        JETSON RADAR SYSTEM                           ║\n");
    printf("║                            MAIN MODULE                               ║\n");
    printf("╠══════════════════════════════════════════════════════════════════════╣\n");
    printf("║  Version     : %-52s  ║\n", "1.0.0");
    printf("║  Build Date  : %-52s  ║\n", __DATE__ " " __TIME__);
    printf("╚══════════════════════════════════════════════════════════════════════╝\n");
}

/***************************************TEST AREA*********************************************/

/*********************************************************************************************/

/*Main Function*/
int main()
{
    int Status;

    /* Print application banner */
    print_app_banner();

    /*PCIe Initialisation*/
    printf("Initialising PCIe...\n");
    DTC_PCIe_Init();

    /*Connect with GUI*/
    printf("\nConnecting with GUI...\n");
    Status = zmq_connect_to_gui();
    STATUS_HANDLER(Status);

/*Starting HI Module*/
#if GPIO_MODE
    int Wifi_Cycle = 0;
    int Mode_Cycle = 0;

    printf("\nStarting HI Module\n");
    Status = HI_start(4);
    STATUS_HANDLER(Status);
    HI_SwitchRegisterCallback(hi_event_dispatcher);
#endif

    if (!hBP)
    {
        hBP = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "BP");
        hActual = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Actual");
        hMode = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Mode");

        vs_enable_display(hBP, 0);
        vs_enable_display(hActual, 0);
        vs_enable_display(hMode, 0);

        // Serve three HTTP MJPEG streams:
        vs_start(hBP, /*core*/ 1, /*port*/ 8080);
        vs_start(hActual, /*core*/ 1, /*port*/ 8081);
        vs_start(hMode, /*core*/ 1, /*port*/ 8082);

        vs_enable_streaming(hBP, 1);
        vs_enable_streaming(hActual, 1);
        vs_enable_streaming(hMode, 1);
    }

    if (!hBP)
    {
        hBP = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "BP");
        hActual = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Actual");
        hMode = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Mode");

        vs_enable_display(hBP, 0);
        vs_enable_display(hActual, 0);
        vs_enable_display(hMode, 0);

        // Serve three HTTP MJPEG streams:
        vs_start(hBP, /*core*/ 1, /*port*/ 8080);
        vs_start(hActual, /*core*/ 1, /*port*/ 8081);
        vs_start(hMode, /*core*/ 1, /*port*/ 8082);

        vs_enable_streaming(hBP, 1);
        vs_enable_streaming(hActual, 1);
        vs_enable_streaming(hMode, 1);
    }

    int globals_inited = 0;
    int core4_started = 0, core5_started = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    /* Error log */
    if (init_error_log(ERROR_LOG_PATH) != 0)
    {
        fprintf(stderr, "Failed to open error log at %s\n", ERROR_LOG_PATH);
    }
    else
    {
        write_error_log("Error Log :\n");
        fflush(error_log_fp);
    }

    /* Signal handling */
    signal(SIGINT, request_shutdown_from_signal);
    signal(SIGTERM, request_shutdown_from_signal);

    uint16_t main_rc_status = MAIN_SUCCESS;

    /*Init system-wide globals*/
    if (init_globals() != RCP_SUCCESS)
    {
        main_rc_status = MAIN_ERR_CONFIG_INIT;
        goto CLEANUP_MINIMAL;
    }

    if (mainRCPInitialize() != RCP_SUCCESS)
    {
        main_rc_status = MAIN_ERR_CONFIG_INIT;
        goto CLEANUP_MINIMAL;
    }

    /*Seed local config from shared config*/
    float new_target_ranges[MAX_TARGETS];
    float new_target_angles[MAX_TARGETS];
    float new_target_ele_angles[MAX_TARGETS];

    pthread_mutex_lock(&config_mutex);
    new_mode = config.mode;
    new_range = config.range;
    new_num_targets = SP_NUM_TARGETS;
    memcpy(new_target_ranges, SP_TARGET_RANGES, sizeof(new_target_ranges));
    memcpy(new_target_angles, SP_TARGET_ANGLES, sizeof(new_target_angles));
    memcpy(new_target_ele_angles, SP_TARGET_ELE_ANGLES, sizeof(new_target_ele_angles));
    pthread_mutex_unlock(&config_mutex);

    /*Start worker threads*/
    pthread_t core4_thread, core5_thread; // core1_thread,

    if (pthread_create(&core4_thread, NULL, spCore_Task, NULL) != 0)
    {
        MAIN_PRINT_DBG_MSG("Failed to create SP thread\n");
        main_rc_status = MAIN_ERR_THREAD_CORE4;
        goto CLEANUP_JOIN_PARTIAL;
    }

    core4_started = 1;
    if (pthread_create(&core5_thread, NULL, PCIe_DataRx_Task, NULL) != 0)
    {
        MAIN_PRINT_DBG_MSG("Failed to create PCIe Rx thread\n");
        main_rc_status = MAIN_ERR_THREAD_CORE5;
        goto CLEANUP_JOIN_PARTIAL;
    }
    core5_started = 1;

    /*Pin threads to cores (best-effort)*/
    cpu_set_t main_cpuset, cpuset_core4, cpuset_core5; // cpuset_core1
    CPU_ZERO(&main_cpuset);
    CPU_SET(0, &main_cpuset);
    CPU_ZERO(&cpuset_core4);
    CPU_SET(4, &cpuset_core4);
    CPU_ZERO(&cpuset_core5);
    CPU_SET(5, &cpuset_core5);

    if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &main_cpuset) == 0)
        printf("Pinned Main thread to Core 0\n");

    if (pthread_setaffinity_np(core4_thread, sizeof(cpu_set_t), &cpuset_core4) == 0)
        printf("Core4_Main pinned to Core 4\n");

    if (pthread_setaffinity_np(core5_thread, sizeof(cpu_set_t), &cpuset_core5) == 0)
        printf("Core5_Main pinned to Core 5\n");

    apply_mode_grid(hBP, hActual, hMode, new_range);

    while (!SP_TERMINATE_FLAG)
    {
#if GPIO_MODE

        printf("\nWAITING FOR GPIO INPUTS...\n");

        pthread_mutex_lock(&event_mutex);

        while (range_flag == 0 && wifi_flag == 0 && log_flag == 0 && mode_flag == 0 && lcd_flag == 0)
            pthread_cond_wait(&event_cond, &event_mutex);

        /*RANGE EVENT*/
        if (range_flag != 0)
        {
            unsigned int clicks = range_flag;
            range_flag = 0;
            pthread_mutex_unlock(&event_mutex);

            if (clicks == 1)
                new_range = RANGE_4M;
            else if (clicks == 2)
                new_range = RANGE_8M;
            else if (clicks == 3)
                new_range = RANGE_20M;
            else if (clicks == 4)
                new_range = RANGE_4M;
            else
            {
                printf("Invalid click count: %u\n", clicks);
                continue;
            }

            printf("Applied RANGE: %d clicks → mode = %d\n", clicks, new_range + 1);

            send_json_command(RANGE_CMD_ID, new_range + 1);
            cfg.range = new_range + 1;

            apply_mode_grid(hBP, hActual, hMode, new_range);

            pthread_mutex_lock(&config_mutex);
            config.range = new_range;
            config.updated = 1;
            pthread_mutex_unlock(&config_mutex);

            continue;
        }

        /*WIFI EVENT*/
        if (wifi_flag != 0)
        {
            unsigned int clicks = wifi_flag;
            wifi_flag = 0;
            pthread_mutex_unlock(&event_mutex);

            Wifi_Cycle++;
            if (Wifi_Cycle == 3)
                Wifi_Cycle = 1;

            if (Wifi_Cycle == 1)
            {
                printf("Enabling Wi-Fi Hotspot...\n");

                // Create hotspot using nmcli
                int ret = system("nmcli device wifi hotspot ifname wlP1p1s0 ssid 'Jetson-Radar' password 'radar1234'");
                if (ret == 0)
                {
                    printf("Wi-Fi Hotspot started successfully\n");
                    write_error_log("Wi-Fi Hotspot enabled\n");

                    // Wait for client connection and get details
                    sleep(2);
                    ret = system("nmcli device wifi show");

                    printf("Hotspot active. Waiting for client connections...\n");
                    write_error_log("Waiting for client connections\n");
                    cfg.wifiEnable = 1;
                }
                else
                {
                    printf("Failed to start Wi-Fi Hotspot\n");
                    write_error_log("Failed to start Wi-Fi Hotspot\n");
                }
            }

            send_json_command(WIFI_CMD_ID, Wifi_Cycle);

            printf("Applied WIFI mode: %u clicks\n", clicks);

            continue;
        }

        if (log_flag != 0)
        {
            unsigned int clicks = log_flag;
            log_flag = 0;
            pthread_mutex_unlock(&event_mutex);

            if (clicks == 1)
                send_json_command(LOG_CMD_ID, 1);
            else if (clicks == 2)
                send_json_command(READBACK_CMD_ID, 1);
            else if (clicks == 3)
                send_json_command(PLAYBACK_CMD_ID, 1);
            else if (clicks == 4)
            {
                send_json_command(LOG_CMD_ID, 0);
            }
            else
            {
                printf("Invalid click count: %u\n", clicks);
                continue;
            }

            continue;
        }

        if (mode_flag != 0)
        {
            unsigned int clicks = mode_flag;
            mode_flag = 0;
            pthread_mutex_unlock(&event_mutex);

            Mode_Cycle++;
            if (Mode_Cycle == 4)
                Mode_Cycle = 1;

            send_json_command(MODE_CMD_ID, Mode_Cycle);
            cfg.activeMode = Mode_Cycle;
            printf("Applied MODE mode: %u clicks\n", clicks);

            continue;
        }

        if (lcd_flag != 0)
        {
            unsigned int clicks = lcd_flag;
            lcd_flag = 0;
            pthread_mutex_unlock(&event_mutex);

            printf("Applied LCD mode: %u clicks\n", clicks);

            /*Add Logic For Sending Brightness to LCD*/

            continue;
        }

        pthread_mutex_unlock(&event_mutex);

#else
        Menu_Options();
#endif

        /*Apply grid and update config as in original code*/
        apply_mode_grid(hBP, hActual, hMode, new_range);

        pthread_mutex_lock(&config_mutex);
        float new_target_ranges[MAX_TARGETS];
        float new_target_angles[MAX_TARGETS];
        float new_target_ele_angles[MAX_TARGETS];
        memcpy(new_target_ranges, SP_TARGET_RANGES, sizeof(new_target_ranges));
        memcpy(new_target_angles, SP_TARGET_ANGLES, sizeof(new_target_angles));
        memcpy(new_target_ele_angles, SP_TARGET_ELE_ANGLES, sizeof(new_target_ele_angles));
        new_num_targets = SP_NUM_TARGETS;
        pthread_mutex_unlock(&config_mutex);

        print_targets(new_num_targets, new_target_ranges, new_target_angles, new_target_ele_angles);

        int config_changed = is_config_changed(new_mode, new_range, new_num_targets);
        pthread_mutex_lock(&config_mutex);
        if (config_changed)
        {
            config.mode = new_mode;
            config.range = new_range;
            SP_NUM_TARGETS = new_num_targets;
            memcpy(SP_TARGET_RANGES, new_target_ranges, sizeof(SP_TARGET_RANGES));
            memcpy(SP_TARGET_ANGLES, new_target_angles, sizeof(SP_TARGET_ANGLES));
            memcpy(SP_TARGET_ELE_ANGLES, new_target_ele_angles, sizeof(SP_TARGET_ELE_ANGLES));
            config.updated = 1;

            MAIN_PRINT_DBG_MSG("Radar Config Settings: Mode =%d \n, Range = %d \n", (int)new_mode, (int)new_range);
            printf("Radar Config Settings: Mode =%d \n, Range = %d \n", (int)new_mode, (int)new_range);

            MAIN_PRINT_DBG_MSG("MAIN_RC Configuration is updated.\n");
            printf("MAIN_RC Configuration is updated.\n");
        }
        pthread_mutex_unlock(&config_mutex);

        if (config_changed && new_mode != MODE_STANDBY && last_mode == MODE_STANDBY)
        {
            sem_post(&sem_start_Rx);
        }
        last_mode = new_mode;

    } /*end while rep thread*/

    zmq_close(g_pub_socket);
    zmq_ctx_destroy(g_zmq_context);

/* ==== CLEANUP JOIN PARTIAL ==== */
CLEANUP_JOIN_PARTIAL:
{
    void *ret_core4 = NULL, *ret_core5 = NULL;
    /*signal termination to other tasks*/
    SP_TERMINATE_FLAG = 1;
    start_wifi_stream = 0;
    start_hmi_stream = 0;

    if (wifi_running)
    {
        int ret = system("sudo nmcli connection down 'Jetson-Hotspot'");
        if (ret == 0)
        {
            printf("Wi-Fi Hotspot stopped successfully\n");
            write_error_log("Wi-Fi Hotspot disabled\n");
        }
        else
        {
            printf("Failed to stop Wi-Fi Hotspot\n");
            write_error_log("Failed to stop Wi-Fi Hotspot\n");
        }
        wifi_running = 0;
    }

    /*wake up any semaphores*/
    sem_post(&shared_rx_buffer.sem_data_ready);
    sem_post(&render_buffer.sem_image_ready);
    sem_post(&sem_start_Rx);
    sem_post(&sem_Rx_next);

    if (core4_started)
    {
        int thread_status = pthread_join(core4_thread, &ret_core4);
        if (thread_status == 0)
        {
            printf("pthread_join of core4 thread is successful\n");
        }
        else
        {
            fprintf(stderr, "pthread_join of core 4 failed ; %s\n", strerror(thread_status));
        }
    }

    if (core5_started)
    {
        int thread_status = pthread_join(core5_thread, &ret_core5);
        if (thread_status == 0)
        {
            printf("pthread_join of core5 thread is successful\n");
        }
        else
        {
            fprintf(stderr, "pthread_join of core 5 failed ; %s\n", strerror(thread_status));
        }
    }

    if (globals_inited)
        destroy_globals();
    mainRCPDeinitialize();
    // vs_integ_stop();
    close_error_log();
    printf("CLEANUP_JOIN_PARTIAL DONE\n");

    return (int)main_rc_status;
}

CLEANUP_MINIMAL:
{
    close_error_log();
    printf("CLEANUP_MINIMAL DONE\n");
    return (int)main_rc_status;
}
}

/* wifi_ZMQ_server:
 *   Thread function implementing the ZMQ server for Wi-Fi remote control.
 *   Listens for incoming commands and responds accordingly.
 */
void *wifi_ZMQ_server(void *arg)
{
    (void)arg;
    void *context = zmq_ctx_new();
    void *responder = zmq_socket(context, ZMQ_REP);

    printf("[WiFi] ZMQ Server starting on port 5025...\n");

    // Bind on your hotspot IP (or 192.168.15.187)
    int rc = zmq_bind(responder, "tcp://192.168.15.187:5001");
    if (rc != 0)
    {
        perror("ZMQ bind failed");
        return NULL;
    }

    g_pub_socket_wifi = zmq_socket(context, ZMQ_PUB);

    if (zmq_bind(g_pub_socket_wifi, "tcp://192.168.15.187:5002") != 0) // tcp://*:5002
    {
        printf("PUB bind failed: %s\n", zmq_strerror(errno));
        return NULL;
    }

    printf("PUB ready at tcp://192.168.15.187:5002\n");

    printf("[WiFi] ZMQ REP(5001) + PUB(5002) started\n");

    // PTEST

    /*START PUB THREAD ONCE */
    pthread_create(&pub_thread, NULL, raw_stream_thread, NULL);

    printf("[PUB] Raw stream thread created\n");

    printf("[WiFi] Waiting for ZMQ client...\n");

    while (wifi_running)
    {
        zmq_msg_t msg;
        zmq_msg_init(&msg);

        int64_t n = -1;
        for (;;)
        {
            printf("[ZMQ] Waiting for message...TOP : \n");

            n = zmq_msg_recv(&msg, responder, 0);
            if (n >= 0)
                break;

            int err = zmq_errno();

            if (err == EINTR)
            {
                if (!wifi_running)
                {
                    zmq_msg_close(&msg);
                    goto exit_loop;
                }
                continue;
            }

            fprintf(stderr, "ZMQ REP: recv error: %s\n", zmq_strerror(err));
            zmq_msg_close(&msg);
            goto exit_loop;
        }

        if (n < 0)
        {
            continue;
        }

        size_t sz = zmq_msg_size(&msg);
        char *buf = (char *)malloc(sz + 1);
        if (!buf)
        {
            fprintf(stderr, "ZMQ REP: malloc failed\n");
            zmq_msg_close(&msg);
            continue;
        }

        memcpy(buf, zmq_msg_data(&msg), sz);
        buf[sz] = '\0';

        /*Print received message for debugging*/
        printf("[ZMQ] Raw message (%zu bytes): ", sz);
        for (size_t i = 0; i < sz; i++)
        {
            printf("%02X ", (unsigned char)buf[i]);
        }
        printf("\n");

        printf("[ZMQ] Message Received: %s\n", buf);

        /* --------- PARSE JSON-LIKE MESSAGE FIELDS --------- */
        int commandId = -1;
        int Rcv_Value = -1;

        char *p = NULL;

        p = strstr(buf, "\"CommandId\"");
        if (p)
            sscanf(p, "\"CommandId\"%*[^0-9]%d", &commandId);

        p = strstr(buf, "\"MsgFlag\"");
        if (p)
            sscanf(p, "\"MsgFlag\"%*[^0-9]%d", &Rcv_Value);

        subchoice = Rcv_Value;
        printf("ZMQ: ModeIndex = %d\n", subchoice);

        printf("ZMQ: CommandId = %d\n", commandId);

        /* --------- COMMAND HANDLING --------- */

        if (commandId >= 0)
        {
            /* ANDROID APP CONFIG COMMAND */
            if (commandId == 0x0B08)
            {
                printf("ZMQ: Android App Configuration Command Received\n");

                /* Update config packet from system state */
                cfg.commandId = commandId;
                cfg.range = new_range;

                char jsonReply[512];

                snprintf(jsonReply, sizeof(jsonReply),
                         "{"
                         "\"MsgHeader\":%u,"
                         "\"CommandId\":%u,"
                         "\"MsgSize\":%u,"
                         "\"OperationMode\":%u,"
                         "\"Range\":%u,"
                         "\"ActiveMode\":%u,"
                         "\"SystemPowerMode\":%u,"
                         "\"Log\":%u,"
                         "\"Playback\":%u,"
                         "\"Readback\":%u,"
                         "\"BatteryLevel\":%u,"
                         "\"MsgFooter\":%u"
                         "}",
                         (unsigned int)cfg.header,
                         (unsigned int)cfg.commandId,
                         (unsigned int)cfg.size,
                         (unsigned int)cfg.operationMode,
                         (unsigned int)cfg.range,
                         (unsigned int)cfg.activeMode,
                         (unsigned int)cfg.systemPowerMode,
                         (unsigned int)cfg.log,
                         (unsigned int)cfg.playback,
                         (unsigned int)cfg.readback,
                         (unsigned int)cfg.batteryLevel,
                         (unsigned int)cfg.footer);

                // print jsonReply for debugging
                printf("[ZMQ] JSON Reply: %s\n", jsonReply);

                /* Send JSON reply */
                zmq_send(responder, jsonReply, strlen(jsonReply), 0);

                printf("[ZMQ] Config JSON sent (from RC_ConfigPacket)\n");

                /* Start raw data streaming */
                start_wifi_stream = 1;

                zmq_msg_close(&msg);
                free(buf);
                continue;
            }

            /* OPERATION MODE SELECTION */
            if (commandId == 0x0B01)
            {
                printf("ZMQ: Operation Mode Selection\n");

                if (subchoice == 1)
                    printf("TX_MODE Selected\n");
                else if (subchoice == 2)
                    printf("BITE_MODE Selected\n");
                else if (subchoice == 3)
                    printf("CAL_MODE Selected\n");
            }

            /* RANGE SELECTION */
            else if (commandId == 0x0B02)
            {
                printf("ZMQ: Range Selection\n");

                if (Rcv_Value == 1)
                {
                    new_range = RANGE_4M;
                    printf("4m range selected.\n");
                }
                else if (Rcv_Value == 2)
                {
                    new_range = RANGE_8M;
                    printf("8m range selected.\n");
                }
                else if (Rcv_Value == 3)
                {
                    new_range = RANGE_20M;
                    printf("20m range selected.\n");
                }
                else
                {
                    pthread_mutex_lock(&config_mutex);
                    new_range = config.range;
                    pthread_mutex_unlock(&config_mutex);
                    printf("Keeping previous range setting.\n");
                }
            }

            /* ACTIVE MODE SELECTION */
            else if (commandId == 0x0B03)
            {
                printf("ZMQ: Active Mode Selection RCV : %d\n", Rcv_Value);

                if (Rcv_Value == 1)
                {
                    new_mode = MODE_NORMAL;
                    printf("Normal Mode\n");
                }
                else if (Rcv_Value == 2)
                {
                    new_mode = MODE_TRACKING;
                    printf("Tracking Mode\n");
                }
                else if (Rcv_Value == 3)
                {
                    new_mode = MODE_DOPPLER;
                    printf("Doppler Mode\n");
                }
                else if (Rcv_Value == 4)
                {
                    new_mode = MODE_STANDBY;
                    printf("Standby Mode\n");
                }
                else
                {
                    zmq_msg_close(&msg);
                    free(buf);
                    printf("ZMQ: Invalid Active Mode Selection. Exiting...\n");
                    zmq_send(responder, "{\"Status\":0,\"Msg\":\"ACK\"}", 27, 0);
                    wifi_running = 0;
                    break;
                }
            }

            /* SYSTEM POWER MODE SELECTION */
            else if (commandId == 0x0B04)
            {
                printf("ZMQ: Power Mode Selection\n");

                if (Rcv_Value == 1)
                    printf("Standby Mode\n");
                else if (Rcv_Value == 2)
                    printf("Active Mode\n");
                else
                    printf("High-Penetration Mode\n");
            }

            /* UPDATE CONFIG + APPLY GRID */
            apply_mode_grid(hBP, hActual, hMode, new_range);

            pthread_mutex_lock(&config_mutex);
            config.range = new_range;
            config.updated = 1;
            pthread_mutex_unlock(&config_mutex);

            /* SEND ACK */
            int replyFlag = 5; // 5 for ACK, 6 for NAK
            char ack[256];
            snprintf(ack, sizeof(ack),
                     "{"
                     "\"MsgHeader\":4660,"
                     "\"CommandId\":%d,"
                     "\"MsgSize\":1,"
                     "\"Acknowledge\":%d,"
                     "\"MsgFooter\":22136"
                     "}",
                     commandId, replyFlag);
            zmq_send(responder, ack, strlen(ack), 0);
            printf("Sent ACK to client: %s\n", ack);
        }

        zmq_msg_close(&msg);
        free(buf);
    }

exit_loop:
    printf("[ZMQ] Server loop exiting...\n");

    printf("[WiFi] ZMQ Server shutting down...\n");

    zmq_close(responder);
    zmq_ctx_term(context);

    return NULL;
}