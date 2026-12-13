#ifndef SENSOR_H
#define SENSOR_H

#include <time.h>
#include "protocol.h"

typedef struct {
    double humidity;
    double nitrogen;
    double phosphorus;
    double potassium;
    int sample_interval_min;
    time_t last_update;
    int valid;
} SensorData;

int sensor_init(int sample_interval_min);
int sensor_get_data(SensorData *out_data);
int sensor_set_interval(int interval_min);
int sensor_update(void); // Hàm này được gọi mỗi 1 giây

#endif // SENSOR_H