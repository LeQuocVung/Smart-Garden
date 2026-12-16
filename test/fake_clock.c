#include "fake_clock.h"
#include "logic_clock.h"

static time_t g_mono = 1000;
static time_t g_wall = 1796821200;

void fake_clock_set(time_t mono, time_t wall) {
    g_mono = mono;
    g_wall = wall;
}

void fake_clock_advance(int seconds) {
    g_mono += seconds;
    g_wall += seconds;
}

time_t logic_mono_now(void) { return g_mono; }
time_t logic_wall_now(void) { return g_wall; }
