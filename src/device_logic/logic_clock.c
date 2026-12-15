#define _POSIX_C_SOURCE 200809L
#include "logic_clock.h"

time_t logic_mono_now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return ts.tv_sec;
}

time_t logic_wall_now(void) {
    return time(NULL);
}
