#ifndef SMART_GARDEN_SENSOR_RELAY_H
#define SMART_GARDEN_SENSOR_RELAY_H
#include "device_manager.h"

#define RELAY_MAX_EFFECTS 64

/* What the sensor last accepted from one irrigation or fertilizer device. */
typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    char sensor_id[MAX_DEVICE_ID_LEN];
    char run_id[24];
    char total[32];
} RelayEffect;

typedef struct {
    const GardenManager *gardens;
    DeviceManager *devices;
    atomic_bool stop;
    pthread_t poll_thread;
    pthread_t keepalive_thread;
    /* Only the poll thread touches these. */
    RelayEffect effects[RELAY_MAX_EFFECTS];
    size_t effect_count;
} SensorRelay;

/* Garden membership is immutable from start until stop returns. */
int sensor_relay_start(SensorRelay *relay, const GardenManager *gardens, DeviceManager *devices);
void sensor_relay_stop(SensorRelay *relay);
#endif
