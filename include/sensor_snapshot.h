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

// Mien gia tri dung chung (file 00 muc 3.7): do am %, N/P/K mg/kg
#define HUMIDITY_MIN_PCT 0.0
#define HUMIDITY_MAX_PCT 100.0
#define NPK_MIN_MG_KG 0.0
#define NPK_MAX_MG_KG 1000.0

#endif // SENSOR_SNAPSHOT_H