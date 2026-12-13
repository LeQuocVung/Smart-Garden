#ifndef DEVICE_LOGIC_H
#define DEVICE_LOGIC_H

#include <stddef.h>
#include "device_config.h"
#include "sensor_snapshot.h"

int device_logic_init(const DeviceConfig *config);
int device_logic_get_info(char *buffer, size_t capacity);
int device_logic_set_power(int enabled);
int device_logic_set_param(const char *key, const char *value);
int device_logic_manual(const char *action, const char *argument);
int device_logic_apply_snapshot(const SensorSnapshot *sample);
void device_logic_update(void);
void device_logic_cleanup(void);

#endif // DEVICE_LOGIC_H