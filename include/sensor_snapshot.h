#ifndef SENSOR_SNAPSHOT_H
#define SENSOR_SNAPSHOT_H

#include <time.h>
#include "protocol.h" // Để dùng MAX_DEVICE_ID_LEN

typedef struct {
    char source_id[MAX_DEVICE_ID_LEN];
    char sample_id[54];
    double humidity;
    double nitrogen;
    double phosphorus;
    double potassium;
    time_t timestamp;
    unsigned int age_sec;
    int valid;
} SensorSnapshot;

#endif // SENSOR_SNAPSHOT_H