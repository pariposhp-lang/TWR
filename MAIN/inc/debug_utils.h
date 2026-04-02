#ifndef DEBUG_UTILS_H
#define DEBUG_UTILS_H

#include <stdio.h>

// Global error log file pointer
extern FILE *error_log_fp;

// Function declarations
int ensure_dir(const char *path);
int init_error_log(const char *filename);
void write_error_log(const char *fmt, ...);
void close_error_log(void);

#endif // DEBUG_UTILS_H
