#ifndef FAKE_CLOCK_H
#define FAKE_CLOCK_H

#include <time.h>

// Dong ho gia thay cho src/device_logic/logic_clock.c khi chay test
void fake_clock_set(time_t mono, time_t wall);
void fake_clock_advance(int seconds);

#endif // FAKE_CLOCK_H
