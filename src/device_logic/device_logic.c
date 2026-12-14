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
        if (sensor_get_info(buffer, capacity) != 0) return DL_ERR_INTERNAL;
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
    if (g_config.type == DEVICE_SENSOR)     return sensor_set_power(enabled);
    return 0;
}

// Gia tri khoi dong cua Sensor: HUMIDITY, N, P, K va FIXTURE_HUMIDITY=25,75
static int sensor_startup_param(const char *key, const char *value) {
    SensorData data;
    double v;
    if (strcmp(key, SENSOR_KEY_FIXTURE_HUMIDITY) == 0) {
        double values[SENSOR_MAX_FIXTURE];
        int count = 0;
        char buf[256];
        if (strlen(value) >= sizeof(buf)) return DL_ERR_INVALID_ARG;
        strcpy(buf, value);
        char *save = NULL;
        // Dau phay lien tiep hoac o cuoi tao phan tu rong -> sai
        size_t len = strlen(buf);
        if (len == 0 || buf[0] == ',' || buf[len - 1] == ',' || strstr(buf, ",,")) return DL_ERR_INVALID_ARG;
        for (char *tok = strtok_r(buf, ",", &save); tok; tok = strtok_r(NULL, ",", &save)) {
            if (count >= SENSOR_MAX_FIXTURE ||
                parse_double_range(tok, HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT, &values[count]) != 0) {
                return DL_ERR_INVALID_ARG;
            }
            count++;
        }
        return sensor_set_fixture_humidity(values, count) == 0 ? DL_OK : DL_ERR_INVALID_ARG;
    }

    int is_h = strcmp(key, SENSOR_KEY_HUMIDITY) == 0;
    int is_n = strcmp(key, SENSOR_KEY_N) == 0;
    int is_p = strcmp(key, SENSOR_KEY_P) == 0;
    int is_k = strcmp(key, SENSOR_KEY_K) == 0;
    if (!is_h && !is_n && !is_p && !is_k) return device_logic_set_param(key, value);

    if (is_h ? parse_double_range(value, HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT, &v)
             : parse_double_range(value, NPK_MIN_MG_KG, NPK_MAX_MG_KG, &v)) {
        return DL_ERR_INVALID_ARG;
    }
    if (sensor_get_data(&data) != 0) return DL_ERR_INTERNAL;
    if (is_h) data.humidity = v;
    if (is_n) data.nitrogen = v;
    if (is_p) data.phosphorus = v;
    if (is_k) data.potassium = v;
    return sensor_set_simulated_value(&data) == 0 ? DL_OK : DL_ERR_INVALID_ARG;
}

int device_logic_set_startup_param(const char *key, const char *value) {
    if (!key || !value) return DL_ERR_INVALID_ARG;
    if (g_config.type == DEVICE_SENSOR) return sensor_startup_param(key, value);
    // SENSOR_SOURCE_ID chi doc tu file khoi dong cua thiet bi dich (file 00 muc 3.8)
    if (strcmp(key, PARAM_SENSOR_SOURCE_ID) == 0) {
        if (g_config.type == DEVICE_IRRIGATION) return irrigation_set_param(key, value);
        if (g_config.type == DEVICE_FERTILIZER) return fertilizer_set_param(key, value);
        return DL_ERR_UNSUPPORTED;
    }
    return device_logic_set_param(key, value);
}

int device_logic_set_param(const char *key, const char *value) {
    if (!key || !value) return DL_ERR_INVALID_ARG;
    // Key chi danh cho file khoi dong, khong doi qua SET_PARAM tu mang
    if (strcmp(key, PARAM_SENSOR_SOURCE_ID) == 0) return DL_ERR_UNSUPPORTED;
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