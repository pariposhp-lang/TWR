// /*****************************************************************************
// **+------------------------------------------------------------------------+**
// **|                                                                        |**
// **|                Copyright 2025 Mistral Solutions Pvt Ltd.               |**
// **|                          ALL RIGHTS RESERVED.                          |**
// **|                                                                        |**
// **| This software is protected by copyright law, international agreement   |**
// **| and other intellectual property rights. This software may be used only |**
// **| in accordance with the terms of such license and with the inclusion of |**
// **| the above copyright notice.                                            |**
// **|                                                                        |**
// **| This software or any other copies thereof are not be provided or       |**
// **| otherwise made available to any other person. No title to and/or       |**
// **| ownership of the software is hereby transferred.                       |**
// **|                                                                        |**
// **+------------------------------------------------------------------------+**
// *****************************************************************************/

// #include <stdio.h>
// #include <stdlib.h>
// #include <stdint.h>
// #include <string.h>
// #include <ctype.h>
// #include <errno.h>
// #include <unistd.h>
// #include <pthread.h>
// #include <semaphore.h>
// #include <signal.h>
// #include <sched.h>
// #include <poll.h>

// #include "MAIN_API.h"
// #include "mainCore.h"
// #include "mainExtern.h"
// #include "mainError.h"
// #include "rcpError.h"

// #include "spTypedef.h"
// #include "spDefines.h"
// #include "spGlobals.h"

// #include "core5_processor.h"
// #include "spCore.h"

// #include "VideoStreamer_API.h"

// #include "mainDebugMsg.h"
// #include "debug_utils.h"

// #include <zmq.h>
// #include <PCIe_Module.h>
// #include <sys/types.h>
// #include <sys/socket.h>
// #include <netinet/in.h>
// #include <arpa/inet.h>
// #include <fcntl.h>

// #include <json-c/json.h>
// #include <zmq.h>

// #define MAIN_DBG_STATUS_PRINT

// void *g_zmq_context = NULL;
// void *g_zmq_socket  = NULL;
// #define CMD_OP_MODE_SELECTION      0x0A01
// #define CMD_RANGE_SELECTION        0x0A02
// #define CMD_ACTIVE_MODE            0x0A03
// #define CMD_SYS_POWER_MODE         0x0A04
// #define CMD_DATA_REQUEST           0x0A0C

// #ifndef UNUSED
// #define UNUSED(x) (void)(x)
// #endif

// /* ==============
//  * I/O helpers
//  * ============== */

// static int read_int_menu(int *out)
// {
//     char buf[64];

//     for (;;)
//     {
//         errno = 0;
//         if (!fgets(buf, sizeof buf, stdin))
//         {
//             if (errno == EINTR)
//             {
//                 // Ctrl-C delivered while reading: try again
//                 continue;
//             }
//             // EOF or hard error: tell caller we can't read anymore
//             return 0;
//         }

//         // skip leading whitespace
//         char *p = buf;
//         while (isspace((unsigned char)*p))
//             p++;

//         if (*p == '\0')
//         {
//             // blank line: ask again (caller will re-prompt or not, your choice)
//             printf("Please enter a number: ");
//             fflush(stdout);
//             continue;
//         }

//         char *end = NULL;
//         long v = strtol(p, &end, 10);
//         if (p == end)
//         {
//             // no digits parsed
//             printf("Invalid input. Please enter a number: ");
//             fflush(stdout);
//             continue;
//         }

//         // success
//         *out = (int)v;
//         return 1;
//     }
// }

// static int read_line_with_timeout(char *buf, size_t n, int timeout_ms)
// {
//     struct pollfd p = {.fd = STDIN_FILENO, .events = POLLIN};
//     for (;;)
//     {
//         int r = poll(&p, 1, timeout_ms);
//         if (r < 0)
//         { // error
//             if (errno == EINTR)
//             { // signal: try again
//                 clearerr(stdin);
//                 continue;
//             }
//             return -1;
//         }
//         if (r == 0)
//             return 0; // timeout
//         if (!(p.revents & POLLIN))
//             return 0;
//         if (!fgets(buf, (int)n, stdin))
//         {
//             if (errno == EINTR)
//             {
//                 clearerr(stdin);
//                 continue;
//             }
//             return -1; // EOF/hard error
//         }
//         return 1; // got a line
//     }
// }

// static int read_int_prompt(const char *prompt, int *out)
// {
//     char line[64];
//     int printed = 0;
//     for (;;)
//     {
//         if (SP_TERMINATE_FLAG)
//             return 0;
//         if (!printed)
//         {
//             printf("%s", prompt);
//             fflush(stdout);
//             printed = 1;
//         }

//         int r = read_line_with_timeout(line, sizeof(line), 250);
//         if (r == 0)
//             continue; // just wait silently
//         if (r < 0)
//         {
//             clearerr(stdin);
//             continue;
//         }

//         char *end = NULL;
//         long v = strtol(line, &end, 10);
//         if (end && (*end == '\n' || *end == '\0'))
//         {
//             *out = (int)v;
//             return 1;
//         }

//         printf("Invalid integer. Try again.\n");
//         printed = 0; // re-print prompt
//     }
// }

// static int read_float_prompt(const char *prompt, float *out)
// {
//     char line[64];
//     int printed = 0;
//     for (;;)
//     {
//         if (SP_TERMINATE_FLAG)
//             return 0;
//         if (!printed)
//         {
//             printf("%s", prompt);
//             fflush(stdout);
//             printed = 1;
//         }

//         int r = read_line_with_timeout(line, sizeof(line), 250);
//         if (r == 0)
//             continue;
//         if (r < 0)
//         {
//             clearerr(stdin);
//             continue;
//         }

//         char *end = NULL;
//         float v = strtof(line, &end);
//         if (end && (*end == '\n' || *end == '\0'))
//         {
//             *out = v;
//             return 1;
//         }

//         printf("Invalid number. Try again.\n");
//         printed = 0;
//     }
// }

// static int read_yn_prompt(const char *prompt, char *out)
// {
//     char line[16];
//     int printed = 0;
//     for (;;)
//     {
//         if (SP_TERMINATE_FLAG)
//             return 0;
//         if (!printed)
//         {
//             printf("%s", prompt);
//             fflush(stdout);
//             printed = 1;
//         }

//         int r = read_line_with_timeout(line, sizeof(line), 250);
//         if (r == 0)
//             continue;
//         if (r < 0)
//         {
//             clearerr(stdin);
//             continue;
//         }

//         if (line[0])
//         {
//             char c = (char)tolower((unsigned char)line[0]);
//             if (c == 'y' || c == 'n')
//             {
//                 *out = c;
//                 return 1;
//             }
//         }
//         printf("Please type y or n.\n");
//         printed = 0;
//     }
// }

// static const char *ERROR_LOG_PATH = "/home/orin/codes/SAR2D/RC_Ver2/logs/error.log";

// /* Only set a flag & unblock waiters inside signal handler */
// static void request_shutdown_from_signal(int sig)
// {
//     UNUSED(sig);
//     SP_TERMINATE_FLAG = 1;

//     /* Unblock any waiting threads (async-signal-safe calls only) */
//     sem_post(&shared_rx_buffer.sem_data_ready);
//     sem_post(&render_buffer.sem_image_ready);
//     sem_post(&sem_start_Rx);
//     sem_post(&sem_Rx_next);
// }

// int is_config_changed(RadarMode new_mode, RadarRange new_range,
//                       // float new_target_ranges[], float new_target_angles[],float new_target_ele_angles[],
//                       int new_num_targets)
// {
//     if (new_mode != config.mode || new_range != config.range || new_num_targets != SP_NUM_TARGETS)
//         return 1;
//     return 0;
// }

// static void print_targets(int num_p, const float *Range_p, const float *Az_p, const float *El_p)
// {
//     printf("Target Settings:\n");
//     printf("Num_tgt:%d\n", num_p);
//     printf("Target Range=[");
//     for (int i = 0; i < num_p; i++)
//         printf("%s%.2f", i ? ", " : "", Range_p[i]);
//     printf("] m \n");
//     printf("Target_Az=[");
//     for (int i = 0; i < num_p; i++)
//         printf("%s%.1f", i ? ", " : "", Az_p[i]);
//     printf("] deg\n");
//     printf("Target_elev  =[");
//     for (int i = 0; i < num_p; i++)
//         printf("%s%.1f", i ? ", " : "", El_p[i]);
//     printf("] deg\n");
// }

// // NEW : 22/09/2025
// static void apply_mode_grid(StreamerHandle hBP, StreamerHandle hActual, StreamerHandle hMode, int mode_idx)
// {
//     float down_cm, cross_cm, step_down_cm, step_cross_cm;

//     switch (mode_idx)
//     {
//     case RANGE_4M:
//         down_cm = 400.f;
//         cross_cm = 300.f;
//         step_down_cm = 50.f;
//         step_cross_cm = 10.f;
//         break;
//     case RANGE_8M:
//         down_cm = 800.f;
//         cross_cm = 600.f;
//         step_down_cm = 100.f;
//         step_cross_cm = 20.f;
//         break;
//     case RANGE_20M:
//         down_cm = 2000.f;
//         cross_cm = 1200.f;
//         step_down_cm = 200.f;
//         step_cross_cm = 50.f;
//         break;
//     default:
//         down_cm = 800.f;
//         cross_cm = 600.f;
//         step_down_cm = 100.f;
//         step_cross_cm = 20.f;
//         break;
//     }

//     vs_set_physical_grid_cm(hBP, down_cm, cross_cm, step_down_cm, step_cross_cm);
//     vs_set_physical_grid_cm(hActual, down_cm, cross_cm, step_down_cm, step_cross_cm);
//     vs_set_physical_grid_cm(hMode, down_cm, cross_cm, step_down_cm, step_cross_cm);
// }

// int zmq_connect_to_gui()
// {
//     const char *GUI_ADDR = "tcp://192.168.15.178:5555";   // your GUI server

//     g_zmq_context = zmq_ctx_new();
//     if (!g_zmq_context) {
//         printf("[ZMQ] Failed to create context\n");
//         return -1;
//     }

//     g_zmq_socket = zmq_socket(g_zmq_context, ZMQ_REQ);
//     if (!g_zmq_socket) {
//         printf("[ZMQ] Failed to create REQ socket\n");
//         return -1;
//     }

//     printf("[ZMQ] Connecting to GUI at %s ...\n", GUI_ADDR);

//     if (zmq_connect(g_zmq_socket, GUI_ADDR) != 0) {
//         printf("[ZMQ] Connection failed: %s\n", zmq_strerror(errno));
//         return -1;
//     }

//     printf("[ZMQ] Connected to GUI.\n");
//     return 0;
// }

// int send_json_command(uint16_t CommandId, uint16_t MSgFlag)
// {
//     // printf("[ZMQ] MSgFlag %d\n", MSgFlag);

//     if (!g_zmq_socket)
//     {
//         printf("[ZMQ] ERROR: GUI socket not initialized! Call zmq_connect_to_gui() first.\n");
//         return -1;
//     }

//     char json_str[256];

//     snprintf(json_str, sizeof(json_str),
//              "{ \"CommandId\": %u, "
//              "\"MsgFlag\": %u, "
//              "\"MsgFooter\": 22136, "
//              "\"MsgHeader\": 4660, "
//              "\"MsgSize\": 1 }",
//              CommandId, MSgFlag);

//     printf("[ZMQ] Sending JSON: %s\n", json_str);

//     int rc = zmq_send(g_zmq_socket, json_str, strlen(json_str), 0);
//     if (rc == -1)
//     {
//         printf("[ZMQ] Send failed: %s\n", zmq_strerror(errno));
//         return -1;
//     }

//     char reply[128] = {0};
//     zmq_recv(g_zmq_socket, reply, sizeof(reply), 0);
//     printf("[ZMQ] GUI Reply: %s\n", reply);

//     return 0;
// }

// /*int send_json_command(uint16_t CommandId, uint16_t MSgFlag)
// {
//     if (!g_zmq_socket) {
//         printf("[ZMQ] ERROR: Socket not initialized. Call zmq_connect_to_gui() first.\n");
//         return -1;
//     }

//     // Create JSON object
//     struct json_object *jobj = json_object_new_object();
//     json_object_object_add(jobj, "CommandId", json_object_new_int(CommandId));
//     json_object_object_add(jobj, "MSgFlag",   json_object_new_int(MSgFlag));
//     json_object_object_add(jobj, "MsgFooter", json_object_new_int(22136));
//     json_object_object_add(jobj, "MsgHeader", json_object_new_int(4660));
//     json_object_object_add(jobj, "MsgSize",   json_object_new_int(1));

//     const char *json_str = json_object_to_json_string(jobj);
//     printf("[ZMQ] Sending: %s\n", json_str);

//     // Send JSON string
//     int rc = zmq_send(g_zmq_socket, json_str, strlen(json_str), 0);
//     if (rc == -1) {
//         printf("[ZMQ] Send failed: %s\n", zmq_strerror(errno));
//         json_object_put(jobj);
//         return -1;
//     }

//     // Receive ACK from GUI
//     char reply[128] = {0};
//     zmq_recv(g_zmq_socket, reply, sizeof(reply), 0);
//     printf("[ZMQ] GUI Reply: %s\n", reply);

//     json_object_put(jobj);
//     return 0;
// }*/


// /* =======================
//  * main()
//  * ======================= */

// int main(void)
// {
//     /*PCIe Initialisation*/
//     DTC_PCIe_Init();

//     /*Connect to GUI*/
//     zmq_connect_to_gui();

//     if (!hBP)
//     {
//         hBP = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "BP");
//         hActual = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Actual");
//         hMode = vs_create(SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y, "Mode");

//         vs_enable_display(hBP, 0);
//         vs_enable_display(hActual, 0);
//         vs_enable_display(hMode, 0);

//         // Serve three HTTP MJPEG streams:
//         vs_start(hBP, /*core*/ 1, /*port*/ 8080);
//         vs_start(hActual, /*core*/ 1, /*port*/ 8081);
//         vs_start(hMode, /*core*/ 1, /*port*/ 8082);

//         vs_enable_streaming(hBP, 1);
//         vs_enable_streaming(hActual, 1);
//         vs_enable_streaming(hMode, 1);
//     }

//     int globals_inited = 0;
//     int core4_started = 0, core5_started = 0;

//     setvbuf(stdout, NULL, _IONBF, 0);
//     setvbuf(stderr, NULL, _IONBF, 0);

//     /* Error log */
//     if (init_error_log(ERROR_LOG_PATH) != 0)
//     {
//         fprintf(stderr, "Failed to open error log at %s\n", ERROR_LOG_PATH);
//     }
//     else
//     {
//         write_error_log("Error Log :\n");
//         fflush(error_log_fp);
//     }

//     /* Signal handling */
//     signal(SIGINT, request_shutdown_from_signal);
//     signal(SIGTERM, request_shutdown_from_signal);

//     uint16_t main_rc_status = MAIN_SUCCESS;

//     /* ===== Init system-wide globals ===== */
//     if (init_globals() != RCP_SUCCESS)
//     {
//         main_rc_status = MAIN_ERR_CONFIG_INIT;
//         goto CLEANUP_MINIMAL;
//     }
//     globals_inited = 1;
//     if (mainRCPInitialize() != RCP_SUCCESS)
//     {
//         main_rc_status = MAIN_ERR_CONFIG_INIT;
//         goto CLEANUP_MINIMAL;
//     }

//     /* ===== Seed local config from shared config ===== */
//     RadarMode new_mode;
//     RadarRange new_range;
//     int new_num_targets;
//     float new_target_ranges[MAX_TARGETS];
//     float new_target_angles[MAX_TARGETS];
//     float new_target_ele_angles[MAX_TARGETS];

//     pthread_mutex_lock(&config_mutex);
//     new_mode = config.mode;
//     new_range = config.range;
//     new_num_targets = SP_NUM_TARGETS;
//     memcpy(new_target_ranges, SP_TARGET_RANGES, sizeof(new_target_ranges));
//     memcpy(new_target_angles, SP_TARGET_ANGLES, sizeof(new_target_angles));
//     memcpy(new_target_ele_angles, SP_TARGET_ELE_ANGLES, sizeof(new_target_ele_angles));
//     pthread_mutex_unlock(&config_mutex);

//     /* ===== Start worker threads ===== */
//     pthread_t core4_thread, core5_thread; // core1_thread,
//     if (pthread_create(&core4_thread, NULL, spCore_Task, NULL) != 0)
//     {
//         MAIN_PRINT_DBG_MSG("Failed to create SP thread\n");
//         main_rc_status = MAIN_ERR_THREAD_CORE4;
//         goto CLEANUP_JOIN_PARTIAL;
//     }
//     core4_started = 1;
//     if (pthread_create(&core5_thread, NULL, PCIe_DataRx_Task, NULL) != 0)
//     {
//         MAIN_PRINT_DBG_MSG("Failed to create PCIe Rx thread\n");
//         main_rc_status = MAIN_ERR_THREAD_CORE5;
//         goto CLEANUP_JOIN_PARTIAL;
//     }
//     core5_started = 1;
//     /* ===== Pin threads to cores (best-effort) ===== */
//     cpu_set_t main_cpuset, cpuset_core4, cpuset_core5; // cpuset_core1
//     CPU_ZERO(&main_cpuset);
//     CPU_SET(0, &main_cpuset);
//     CPU_ZERO(&cpuset_core4);
//     CPU_SET(4, &cpuset_core4);
//     CPU_ZERO(&cpuset_core5);
//     CPU_SET(5, &cpuset_core5);

//     if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &main_cpuset) == 0)
//         printf("Pinned Main thread to Core 0\n");

//     if (pthread_setaffinity_np(core4_thread, sizeof(cpu_set_t), &cpuset_core4) == 0)
//         printf("Core4_Main pinned to Core 4\n");

//     if (pthread_setaffinity_np(core5_thread, sizeof(cpu_set_t), &cpuset_core5) == 0)
//         printf("Core5_Main pinned to Core 5\n");

//     /* Menu loop */
//     int running = 1;
//     RadarMode last_mode = MODE_STANDBY;
//     apply_mode_grid(hBP, hActual, hMode, new_range);

//     while (running && !SP_TERMINATE_FLAG)
//     {
//          int subchoice = 0;

//         /* Mode selection */
//         printf("\n--- Mode Selection ---\n");
//         printf("0. Exit\n");
//         printf("1. Normal Mode\n");
//         printf("2. Tracking Mode\n");
//         printf("3. Doppler Mode\n");
//         printf("4. Standby\n");
//         printf("Enter mode choice: ");
//         fflush(stdout);

// #if 1
//         if (!read_int_menu(&subchoice))
//         {
//             goto CLEANUP_JOIN_PARTIAL;
//         }
// #endif

//         switch (subchoice)
//         {
//         case 0:
//         {
//             printf("Exiting the Radar Controller.\n");
//             running = 0;
//             SP_TERMINATE_FLAG = 1;

//             /* Unblock any possibly waiting threads */
//             sem_post(&shared_rx_buffer.sem_data_ready);
//             sem_post(&render_buffer.sem_image_ready);
//             sem_post(&sem_start_Rx);
//             sem_post(&sem_Rx_next);

//             break;
//         }
//         case 1:
//             new_mode = MODE_NORMAL;
//             printf("Normal Mode selected.\n");
//             break;
//         case 2:
//             new_mode = MODE_TRACKING;
//             printf("Tracking Mode selected.\n");
//             break;
//         case 3:
//             new_mode = MODE_DOPPLER;
//             printf("Doppler Mode selected.\n");
//             break;
//         case 4:
//             new_mode = MODE_STANDBY;
//             printf("Standby Mode is selected.\n");
//             break;
//         case 5:
//             // send 1KB data to zmq publisher for testing
//             {
//                 void *zmq_pub = NULL;
//                 static void *zmq_ctx_pub = NULL;
//                 if (!zmq_ctx_pub)
//                 {
//                     zmq_ctx_pub = zmq_ctx_new();
//                     if (!zmq_ctx_pub)
//                     {
//                         fprintf(stderr, "ZMQ PUB: ctx create failed\n");
//                         break;
//                     }
//                     zmq_pub = zmq_socket(zmq_ctx_pub, ZMQ_PUB);
//                     if (!zmq_pub)
//                     {
//                         fprintf(stderr, "ZMQ PUB: socket create failed\n");
//                         zmq_ctx_destroy(zmq_ctx_pub);
//                         zmq_ctx_pub = NULL;
//                         break;
//                     }
//                     int rc = zmq_bind(zmq_pub, "tcp://*:5560"); // match subscriber endpoint
//                     if (rc != 0)
//                     {
//                         fprintf(stderr, "ZMQ PUB: bind failed: %s\n", zmq_strerror(zmq_errno()));
//                         zmq_close(zmq_pub);
//                         zmq_pub = NULL;
//                         zmq_ctx_destroy(zmq_ctx_pub);
//                         zmq_ctx_pub = NULL;
//                         break;
//                     }
//                 }

//                 // send 1KB data
//                 char data[1024];
//                 memset(data, 'A', sizeof(data));
//                 int rc = zmq_send(zmq_pub, data, sizeof(data), 0);
//                 if (rc < 0)
//                 {
//                     fprintf(stderr, "ZMQ PUB: send failed: %s\n", zmq_strerror(zmq_errno()));
//                 }
//                 else
//                 {
//                     printf("ZMQ PUB: Sent 1KB data\n");
//                 }
//                 return 0;
//                 break;
//             }
//         default:
//             new_mode = MODE_STANDBY;
//             printf("Default mode : MODE_STANDBY\n");
//             break;
//         }

//         if (!running || SP_TERMINATE_FLAG)
//             break;

//         /* If not standby, optionally change range & targets */
//         if (new_mode != MODE_STANDBY)
//         {
//             char R_Sel;
//             if (!read_yn_prompt("Do you want to change Range? (y/n): ", &R_Sel))
//                 break;

//             if (R_Sel == 'y')
//             {
//                 if (!read_int_prompt(
//                         "\n--- Range Selection ---\n"
//                         "1. 4 meters\n"
//                         "2. 8 meters\n"
//                         "3. 20 meters\n"
//                         "Enter range choice: ",
//                         &subchoice))
//                     break;

//                 switch (subchoice)
//                 {
//                 case 1:
//                     new_range = RANGE_4M;
//                     printf("4 m range selected.\n");
//                     break;
//                 case 2:
//                     new_range = RANGE_8M;
//                     printf("8 m range selected.\n");
//                     break;
//                 case 3:
//                     new_range = RANGE_20M;
//                     printf("20 m range selected.\n");
//                     break;
//                 default:
//                     printf("Invalid choice. Keeping previous range: %d m\n",
//                            new_range == RANGE_4M ? 4 : (new_range == RANGE_20M ? 20 : 8));
//                     break;
//                 }
//             }
//             else
//             {
//                 /* keep previous */
//                 pthread_mutex_lock(&config_mutex);
//                 new_range = config.range;
//                 pthread_mutex_unlock(&config_mutex);
//                 printf("Keeping previous range setting: %d m\n",
//                        new_range == RANGE_4M ? 4 : (new_range == RANGE_20M ? 20 : 8));
//             }

//             apply_mode_grid(hBP, hActual, hMode, new_range); // NEW : 22/09/2025

//             char Tgt_Sel;
//             if (!read_yn_prompt("Do you want to change Target values? (y/n): ", &Tgt_Sel))
//                 break;

//             if (Tgt_Sel == 'y')
//             {
//                 if (!read_int_prompt("No.of Tgt: ", &new_num_targets))
//                     break;

//                 if (new_num_targets >= 1 && new_num_targets <= MAX_TARGETS)
//                 {
//                     for (int k = 0; k < new_num_targets; ++k)
//                     {
//                         if (!read_float_prompt("Tgt range (m): ", &new_target_ranges[k]))
//                             break;
//                         if (!read_float_prompt("Tgt angle (deg): ", &new_target_angles[k]))
//                             break;
//                         if (!read_float_prompt("Tgt elevation (deg): ", &new_target_ele_angles[k]))
//                             break;
//                     }
//                 }
//                 else
//                 {
//                     printf("Invalid number of targets. Must be between 1 and %d\n", MAX_TARGETS);
//                     pthread_mutex_lock(&config_mutex);
//                     new_num_targets = SP_NUM_TARGETS;
//                     memcpy(new_target_ranges, SP_TARGET_RANGES, sizeof(new_target_ranges));
//                     memcpy(new_target_angles, SP_TARGET_ANGLES, sizeof(new_target_angles));
//                     memcpy(new_target_ele_angles, SP_TARGET_ELE_ANGLES, sizeof(new_target_ele_angles));
//                     pthread_mutex_unlock(&config_mutex);
//                 }
//             }
//             else
//             {
//                 pthread_mutex_lock(&config_mutex);
//                 memcpy(new_target_ranges, SP_TARGET_RANGES, sizeof(new_target_ranges));
//                 memcpy(new_target_angles, SP_TARGET_ANGLES, sizeof(new_target_angles));
//                 memcpy(new_target_ele_angles, SP_TARGET_ELE_ANGLES, sizeof(new_target_ele_angles));
//                 new_num_targets = SP_NUM_TARGETS;
//                 pthread_mutex_unlock(&config_mutex);
//             }
//             print_targets(new_num_targets, new_target_ranges, new_target_angles, new_target_ele_angles);
//             /* Apply config if changed */
//             int config_changed = is_config_changed(new_mode, new_range, new_num_targets);
//             pthread_mutex_lock(&config_mutex);
//             if (config_changed)
//             {
//                 config.mode = new_mode;
//                 config.range = new_range;
//                 SP_NUM_TARGETS = new_num_targets;
//                 memcpy(SP_TARGET_RANGES, new_target_ranges, sizeof(SP_TARGET_RANGES));
//                 memcpy(SP_TARGET_ANGLES, new_target_angles, sizeof(SP_TARGET_ANGLES));
//                 memcpy(SP_TARGET_ELE_ANGLES, new_target_ele_angles, sizeof(SP_TARGET_ELE_ANGLES));
//                 config.updated = 1;

//                 MAIN_PRINT_DBG_MSG("Radar Config Settings: Mode =%d , Range = %d \n", (int)new_mode, (int)new_range);
//                 printf("Radar Config Settings: Mode =%d \n, Range = %d \n", (int)new_mode, (int)new_range);

//                 MAIN_PRINT_DBG_MSG("MAIN_RC Configuration is updated.\n");
//             }
//             else
//             {
//                 /* still notify standby->non-standby transition */
//                 config.updated = (new_mode == MODE_STANDBY) ? 1 : config.updated;
//             }
//             pthread_mutex_unlock(&config_mutex);

//             /* Post sem_start_Rx once when leaving STANDBY */
//             if (config_changed && new_mode != last_mode && last_mode == MODE_STANDBY)
//             {
//                 sem_post(&sem_start_Rx);
//             }
//             last_mode = new_mode;
//         }
//         else
//         {
//             /* Staying/going into standby */
//             pthread_mutex_lock(&config_mutex);
//             config.mode = new_mode;
//             config.updated = 1; /* handshake with SP thread even in standby */
//             pthread_mutex_unlock(&config_mutex);
//             last_mode = MODE_STANDBY;
//             MAIN_PRINT_DBG_MSG("Radar in Standby Mode.\n");
//         }
//     }

// CLEANUP_JOIN_PARTIAL:
//     void *ret_core4 = NULL, *ret_core5 = NULL;
//     SP_TERMINATE_FLAG = 1;
//     sem_post(&shared_rx_buffer.sem_data_ready);
//     sem_post(&render_buffer.sem_image_ready);
//     sem_post(&sem_start_Rx);
//     sem_post(&sem_Rx_next);

//     if (core4_started)
//     {
//         int thread_status = pthread_join(core4_thread, &ret_core4);
//         if (thread_status == 0)
//         {
//             printf("pthread_join of core4 thread is successful\n");
//         }
//         else
//         {
//             fprintf(stderr, "pthread_join of core 4 failed ; %s\n", strerror(thread_status));
//         }
//     }

//     if (core5_started)
//     {
//         int thread_status = pthread_join(core5_thread, &ret_core5);
//         if (thread_status == 0)
//         {
//             printf("pthread_join of core5 thread is successful\n");
//         }
//         else
//         {
//             fprintf(stderr, "pthread_join of core 5 failed ; %s\n", strerror(thread_status));
//         }
//     }

//     if (globals_inited)
//         destroy_globals();
//     mainRCPDeinitialize();
//     // vs_integ_stop();
//     close_error_log();
//     printf("CLEANUP_JOIN_PARTIAL DONE\n");

//     return (int)main_rc_status;

// CLEANUP_MINIMAL:
//     close_error_log();
//     printf("CLEANUP_MINIMAL DONE\n");

//     return (int)main_rc_status;
// }
