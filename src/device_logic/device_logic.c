#include "device_logic.h"
#include "logger.h"
#include "sensor.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static DeviceConfig g_config;

int device_logic_init(const DeviceConfig *config) {
    if (!config) return -1;
    memcpy(&g_config, config, sizeof(DeviceConfig));
    log_event(g_config.device_id, "SYSTEM", "INIT", "SUCCESS");

    switch (g_config.type) {
        case DEVICE_SENSOR:
            sensor_init(DEFAULT_SAMPLE_INTERVAL_MIN);
            break;
        case DEVICE_IRRIGATION:
            // TODO: irrigation_init();
            break;
        case DEVICE_FERTILIZER:
            // TODO: fertilizer_init();
            break;
        case DEVICE_LIGHT:
            // TODO: light_init();
            break;
        default:
            return -1;
    }
    return 0;
}

int device_logic_get_info(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    snprintf(buffer, capacity, "POWER=OFF;STATUS=MOCK_DATA"); // Sẽ nâng cấp sau
    return 0;
}

int device_logic_set_power(int enabled) {
    log_event(g_config.device_id, "COMMAND", "SET_POWER", enabled ? "ON" : "OFF");
    return 0;
}

int device_logic_set_param(const char *key, const char *value) {
    if (g_config.type == DEVICE_SENSOR) {
        if (strcmp(key, PARAM_SAMPLE_INTERVAL_MIN) == 0) {
            int interval = atoi(value);
            return (sensor_set_interval(interval) == 0) ? 0 : -1;
        }
    }
    return -2; 
}

int device_logic_manual(const char *action, const char *argument) {
    (void)action; (void)argument;
    return -2; // Sensor không hỗ trợ
}

int device_logic_apply_snapshot(const SensorSnapshot *sample) {
    (void)sample;
    return -1;
}

void device_logic_update(void) {
    if (g_config.type == DEVICE_SENSOR) {
        sensor_update();
    }
}

void device_logic_cleanup(void) {
    log_event(g_config.device_id, "SYSTEM", "CLEANUP", "SUCCESS");
}