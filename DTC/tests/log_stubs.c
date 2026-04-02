#include <stdio.h>
#include <stdint.h>

// spCore.c references this global (via MAIN_PRINT_DBG_MSG macros etc.)
FILE* error_log_fp = NULL;

#ifdef __cplusplus
extern "C" {
#endif
// spCore.c calls saveImage(...) in the save_interim_outputs block.
void saveImage(const char* path, const float* img, int w, int h, int normalize) {
    (void)path; (void)img; (void)w; (void)h; (void)normalize;
    // no-op for tests; add a real dump if you want files
}
#ifdef __cplusplus
}
#endif
