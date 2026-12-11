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
    
    buffer[0] = '\0'; // Đảm bảo chuỗi rỗng ban đầu

    if (g_config.type == DEVICE_SENSOR) {
        SensorData data;
        if (sensor_get_data(&data) != 0) {
            return -3; // Lỗi nội bộ
        }

        // Tạo chuỗi theo đúng định dạng Protocol
        snprintf(buffer, capacity, 
            "HUMIDITY=%.1f;N=%.1f;P=%.1f;K=%.1f;SAMPLE_INTERVAL_MIN=%d;LAST_UPDATE=%ld", 
            data.humidity, 
            data.nitrogen, 
            data.phosphorus, 
            data.potassium, 
            data.sample_interval_min,
            (long)data.last_update
        );
    } 
    else if (g_config.type == DEVICE_IRRIGATION) {
        // Sẽ làm ở bước sau
        snprintf(buffer, capacity, "POWER=OFF");
    }
    else if (g_config.type == DEVICE_FERTILIZER) {
        // Sẽ làm ở bước sau
        snprintf(buffer, capacity, "POWER=OFF");
    }
    else if (g_config.type == DEVICE_LIGHT) {
        // Sẽ làm ở bước sau
        snprintf(buffer, capacity, "POWER=OFF");
    }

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