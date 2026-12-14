#include "device_logic.h"
#include "logger.h"
#include "param_parse.h"
#include "sensor.h"
#include "irrigation.h"
#include "fertilizer.h"
#include "light.h"
#include "device_config.h"
#include "device_state.h" // Thêm include này
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static DeviceConfig g_config;

int device_logic_init(const DeviceConfig *config) {
    if (!config) return -1;
    memcpy(&g_config, config, sizeof(DeviceConfig));
    logger_set_device_id(g_config.device_id);
    log_dev("SYSTEM", "INIT", "SUCCESS");

    // Khởi tạo trạng thái chung
    device_state_init(); // Thêm dòng này

    // 1. Khởi tạo mặc định cho từng thiết bị
    switch (g_config.type) {
        case DEVICE_SENSOR:
            sensor_init(DEFAULT_SAMPLE_INTERVAL_MIN);
            break;
        case DEVICE_IRRIGATION:
            irrigation_init();
            break;
        case DEVICE_FERTILIZER:
            fertilizer_init(); 
            break;
        case DEVICE_LIGHT:
            light_init();
            break;
        default:
            return -1;
    }

    // 2. Nạp cấu hình từ file (nếu có truyền đường dẫn)
    if (strlen(g_config.config_path) > 0) {
        load_device_config(g_config.config_path, g_config.type);
    }

    return 0;
}

int device_logic_get_info(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    
    buffer[0] = '\0';

    if (g_config.type == DEVICE_SENSOR) {
        SensorData data;
        if (sensor_get_data(&data) != 0) {
            return -3;
        }
        snprintf(buffer, capacity, 
            "HUMIDITY=%.1f;N=%.1f;P=%.1f;K=%.1f;SAMPLE_INTERVAL_MIN=%d;LAST_UPDATE=%ld", 
            data.humidity, data.nitrogen, data.phosphorus, data.potassium, 
            data.sample_interval_min, (long)data.last_update
        );
    } 
    else if (g_config.type == DEVICE_IRRIGATION) {
        irrigation_get_info(buffer, capacity);
    }
    else if (g_config.type == DEVICE_FERTILIZER) {
        fertilizer_get_info(buffer, capacity); 
    }
    else if (g_config.type == DEVICE_LIGHT) {
        light_get_info(buffer, capacity);
    }
    else {
        return DL_ERR_INTERNAL; // Chua khoi tao hoac loai thiet bi khong hop le
    }

    return DL_OK;
}

int device_logic_set_power(int enabled) {
    if (enabled != 0 && enabled != 1) return DL_ERR_INVALID_ARG;
    log_dev("COMMAND", "SET_POWER", enabled ? "ON" : "OFF");
    device_state_set_power(enabled); // Lưu vào trạng thái chung
    
    if (g_config.type == DEVICE_IRRIGATION) return irrigation_set_power(enabled);
    if (g_config.type == DEVICE_FERTILIZER) return fertilizer_set_power(enabled);
    if (g_config.type == DEVICE_LIGHT)      return light_set_power(enabled);
    return 0;
}

int device_logic_set_param(const char *key, const char *value) {
    if (!key || !value) return DL_ERR_INVALID_ARG;
    if (g_config.type == DEVICE_SENSOR) {
        if (strcmp(key, PARAM_SAMPLE_INTERVAL_MIN) == 0) {
            int interval;
            if (parse_int_range(value, MIN_SAMPLE_INTERVAL_MIN, MAX_SAMPLE_INTERVAL_MIN, &interval) != 0) return DL_ERR_INVALID_ARG;
            return (sensor_set_interval(interval) == 0) ? DL_OK : DL_ERR_INVALID_ARG;
        }
    }
    if (g_config.type == DEVICE_IRRIGATION) 
        return irrigation_set_param(key, value);
    if (g_config.type == DEVICE_FERTILIZER) 
        return fertilizer_set_param(key, value);
    if (g_config.type == DEVICE_LIGHT) 
        return light_set_param(key, value);
    
    return DL_ERR_UNSUPPORTED;
}

int device_logic_manual(const char *action, const char *argument) {
    if (!action) return DL_ERR_INVALID_ARG;
    // Cac action hien co (PUMP_ON, PUMP_OFF, FERTILIZE, LIGHT_ON, LIGHT_OFF) khong co tham so: chi nhan "-"
    if (argument && strcmp(argument, VAL_NONE) != 0 && argument[0] != '\0') return DL_ERR_INVALID_ARG;
    if (g_config.type == DEVICE_IRRIGATION)
        return irrigation_manual(action);
    if (g_config.type == DEVICE_FERTILIZER) 
        return fertilizer_manual(action);
    if (g_config.type == DEVICE_LIGHT) 
        return light_manual(action);
    return DL_ERR_UNSUPPORTED; // Sensor khong ho tro MANUAL
}

int device_logic_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample) return DL_ERR_INVALID_ARG;
    if (g_config.type == DEVICE_IRRIGATION)
        return irrigation_apply_snapshot(sample);
    if (g_config.type == DEVICE_FERTILIZER)
        return fertilizer_apply_snapshot(sample);
    return DL_ERR_UNSUPPORTED; // Light va Sensor khong nhan SENSOR_SAMPLE
}

void device_logic_update(void) {
    if (g_config.type == DEVICE_SENSOR) {
        sensor_update();
    }
    if (g_config.type == DEVICE_IRRIGATION) 
        irrigation_update();
    if (g_config.type == DEVICE_FERTILIZER) 
        fertilizer_update();
    if (g_config.type == DEVICE_LIGHT) 
        light_update();
}

void device_logic_cleanup(void) {
    log_dev("SYSTEM", "CLEANUP", "SUCCESS");
}