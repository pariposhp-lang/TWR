#include "debug_utils.h"
#include <stdarg.h>
#include <time.h>
#include <unistd.h>   // getcwd
#include <limits.h>   // PATH_MAX
#include <sys/stat.h> // mkdir
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>   // for strerror()

FILE *error_log_fp = NULL;

int ensure_dir(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) return 0;              // exists
    if (mkdir(path, 0755) == 0) return 0;            // created
    return -1;                                       // failed
}

int init_error_log(const char *filename) {
    char cwd[PATH_MAX] = {0};

    if (!filename || !*filename) {
        fprintf(stderr, "[LOG] no filename provided to init_error_log\n");
        return -1;
    }

    if (!getcwd(cwd, sizeof(cwd))) {
        perror("[LOG] getcwd failed");
    }
	// Open for append so multiple runs keep history
    error_log_fp = fopen(filename, "a");
    if (!error_log_fp) {
        fprintf(stderr, "[LOG] fopen('%s') failed in CWD '%s': %s\n",
                filename, cwd[0] ? cwd : "(unknown)", strerror(errno));
        return -1;
    }

    // Also redirect stderr so any fprintf(stderr, ...) lands in the same file
    if (!freopen(NULL, "a", stderr)) {
        // If freopen(NULL, "a", stderr) isn’t supported, fallback:
        // freopen(filename, "a", stderr);
    }

    // Unbuffer or line-buffer error file for immediate writes
    setvbuf(error_log_fp, NULL, _IOLBF, 0);

    fprintf(error_log_fp, "[LOG] opened at CWD '%s'\n", cwd[0] ? cwd : "(unknown)");
    fflush(error_log_fp);
    return 0;
}


void write_error_log(const char *fmt, ...) {
    if (!error_log_fp) return;
    va_list args;
    va_start(args, fmt);

    // Add timestamp
    time_t t = time(NULL);
    fprintf(error_log_fp, "[%s] ", ctime(&t));

    vfprintf(error_log_fp, fmt, args);
    fprintf(error_log_fp, "\n");
    fflush(error_log_fp);

    va_end(args);
}

void close_error_log(void) {
    if (error_log_fp) {
		fflush(error_log_fp);
        fclose(error_log_fp);
        error_log_fp = NULL;
    }
}
