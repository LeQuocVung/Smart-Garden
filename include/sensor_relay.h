#ifndef SMART_GARDEN_SENSOR_RELAY_H
#define SMART_GARDEN_SENSOR_RELAY_H
#include "device_manager.h"

typedef struct {
    const GardenManager *gardens;
    DeviceManager *devices;
    atomic_bool stop;
    pthread_t poll_thread;
    pthread_t keepalive_thread;
} SensorRelay;

/* Garden membership is immutable from start until stop returns. */
int sensor_relay_start(SensorRelay *relay, const GardenManager *gardens, DeviceManager *devices);
void sensor_relay_stop(SensorRelay *relay);
#endif
