#include <cstdio>
#include <cmath>
#include <cstdint>
#include "vs_integ.h"   // for StreamerHandle typedef
#include "spDefines.h"

// Return non-null handles so spCore doesn't branch away
extern "C" StreamerHandle vs_integ_bp()  { return (StreamerHandle)0x1; }
extern "C" StreamerHandle vs_integ_act() { return (StreamerHandle)0x2; }

static void print_checksum(const char* tag, const float* img, int w, int h) {
    // tiny checksum: sum and RMS
    double sum = 0.0, sq = 0.0;
    size_t N = (size_t)w * (size_t)h;
    for (size_t i=0;i<N;i++){ double v = img[i]; sum += v; sq += v*v; }
    double mean = sum / (double)N;
    double rms  = std::sqrt(sq / (double)N);
    std::printf("[VS-PROBE] %s: mean=%g rms=%g\n", tag, mean, rms);
}

extern "C" void vs_update_frame(StreamerHandle h, const float* img) {
    // we don’t know which handle is which? tag it by handle value
    if (h == (StreamerHandle)0x1) print_checksum("BP_MAG  (NORMAL/DOPPLER feed)", img, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y);
    else if (h == (StreamerHandle)0x2) print_checksum("ACT_IMG (thresholded)",      img, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y);
    else print_checksum("UNKNOWN", img, SP_GRID_PIXELS_X, SP_GRID_PIXELS_Y);
}
