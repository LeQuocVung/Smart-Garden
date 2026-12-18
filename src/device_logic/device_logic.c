#include "device_logic.h"
#include "logger.h"
#include "param_parse.h"
#include "sensor.h"
#include "irrigation.h"
#include "fertilizer.h"
#include "light.h"
#include "device_config.h"
#include "device_state.h"
#include "settings_store.h"
#include "manual_controller.h"
#include "automatic_controller.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static DeviceConfig g_config;
static char g_runtime_path[sizeof(((DeviceConfig *)0)->runtime_path)];
static int g_loading = 0; // Dang doc file luc khoi dong: khong ghi lai

#define PARAMS_BUF_SIZE 1024

int device_logic_init(const DeviceConfig *config) {
    if (!config) return -1;
    memcpy(&g_config, config, sizeof(DeviceConfig));
    logger_set_device_id(g_config.device_id);
    log_dev("SYSTEM", "INIT", "SUCCESS");

    // Trang thai chung: nguon tat, chua co override
    device_state_init(g_config.device_id, g_config.device_name, g_config.type);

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

    // 2. Thu tu: mac dinh -> file khoi dong -> settings.conf (file 00 muc 4.6)
    if (g_config.runtime_path[0] != '\0') {
        snprintf(g_runtime_path, sizeof(g_runtime_path), "%s", g_config.runtime_path);
    } else if (settings_default_path(g_config.device_id, g_runtime_path, sizeof(g_runtime_path)) != 0) {
        g_runtime_path[0] = '\0';
    }

    g_loading = 1;
    if (g_config.config_path[0] != '\0') {
        load_device_config(g_config.config_path, g_config.type);
    }
    if (g_runtime_path[0] != '\0') {
        load_runtime_settings(g_runtime_path); // Chua co file thi bo qua
    }
    g_loading = 0;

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
    // device_state giu trang thai nguon; module chi xu ly khi nguon thuc su doi
    // (tat: dung co cau; Sensor bat: lay mau moi). Bat lai khi dang bat: khong lam gi.
    int before = device_state_set_power(enabled);
    if (before == enabled) return DL_OK;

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

    if (strcmp(key, SENSOR_KEY_WATER_GAIN) == 0 || strcmp(key, SENSOR_KEY_SOIL_MASS) == 0 ||
        strcmp(key, SENSOR_KEY_NPK_PCT) == 0) {
        if (parse_double_range(value, 0.0, 1000000.0, &v) != 0) return DL_ERR_INVALID_ARG;
        return sensor_set_model(key, v) == 0 ? DL_OK : DL_ERR_INVALID_ARG;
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

// Dat tham so runtime vao module, khong luu file
static int dispatch_set_param(const char *key, const char *value) {
    if (g_config.type == DEVICE_SENSOR) {
        if (strcmp(key, PARAM_SAMPLE_INTERVAL_MIN) == 0) {
            int interval;
            if (parse_int_range(value, MIN_SAMPLE_INTERVAL_MIN, MAX_SAMPLE_INTERVAL_MIN, &interval) != 0) return DL_ERR_INVALID_ARG;
            return (sensor_set_interval(interval) == 0) ? DL_OK : DL_ERR_INVALID_ARG;
        }
        return DL_ERR_UNSUPPORTED;
    }
    if (g_config.type == DEVICE_IRRIGATION)
        return irrigation_set_param(key, value);
    if (g_config.type == DEVICE_FERTILIZER)
        return fertilizer_set_param(key, value);
    if (g_config.type == DEVICE_LIGHT)
        return light_set_param(key, value);
    return DL_ERR_UNSUPPORTED;
}

static int export_params(char *buffer, size_t capacity) {
    switch (g_config.type) {
        case DEVICE_SENSOR:     return sensor_export_params(buffer, capacity);
        case DEVICE_IRRIGATION: return irrigation_export_params(buffer, capacity);
        case DEVICE_FERTILIZER: return fertilizer_export_params(buffer, capacity);
        case DEVICE_LIGHT:      return light_export_params(buffer, capacity);
        default:                return -1;
    }
}

// Dat lai cac dong "KEY=VALUE" da export (hoan tac khi luu file that bai)
static void restore_params(char *lines) {
    char *save = NULL;
    for (char *line = strtok_r(lines, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        dispatch_set_param(line, eq + 1);
    }
}

// Ghi log lenh SET_PARAM tu Controller: "HMIN=35" hoac "REJECTED HMIN=90"
static void log_set_param(const char *prefix, const char *key, const char *value) {
    char msg[MAX_KEY_LEN + MAX_VALUE_LEN + 32];
    snprintf(msg, sizeof(msg), "%s%s=%s", prefix, key, value);
    log_dev("COMMAND", "SET_PARAM", msg);
}

// "<DEVICE_ID>,<RUN_ID>,<tong>" tu Controller: luong nuoc / phan da dung (Sensor)
static int apply_effect(SensorEffect effect, const char *value) {
    char buf[MAX_VALUE_LEN];
    if (strlen(value) >= sizeof(buf)) return DL_ERR_INVALID_ARG;
    strcpy(buf, value);
    char *run = strchr(buf, ',');
    char *total = run ? strchr(run + 1, ',') : NULL;
    if (!run || !total || strchr(total + 1, ',')) return DL_ERR_INVALID_ARG;
    *run++ = '\0';
    *total++ = '\0';
    if (!buf[0] || strlen(buf) >= MAX_DEVICE_ID_LEN || !run[0] || strlen(run) > 16) return DL_ERR_INVALID_ARG;
    for (const char *p = buf; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '-' && *p != '_') return DL_ERR_INVALID_ARG;
    }
    for (const char *p = run; *p; p++) {
        if (!isxdigit((unsigned char)*p)) return DL_ERR_INVALID_ARG;
    }
    double amount;
    if (parse_double_range(total, 0.0, 1000000000.0, &amount) != 0) return DL_ERR_INVALID_ARG;
    return sensor_apply_effect(effect, buf, run, amount) == 0 ? DL_OK : DL_ERR_INVALID_ARG;
}

int device_logic_set_param(const char *key, const char *value) {
    if (!key || !value) return DL_ERR_INVALID_ARG;
    // Luong nuoc / phan da dung, Controller chuyen sang Sensor: cap nhat dat,
    // khong luu file va khong ghi log SET_PARAM (Sensor tu ghi WATER_APPLIED...)
    if (g_config.type == DEVICE_SENSOR && strcmp(key, PARAM_WATER_APPLIED) == 0) {
        return apply_effect(SENSOR_EFFECT_WATER, value);
    }
    if (g_config.type == DEVICE_SENSOR && strcmp(key, PARAM_FERTILIZER_APPLIED) == 0) {
        return apply_effect(SENSOR_EFFECT_FERTILIZER, value);
    }
    // Key chi danh cho file khoi dong, khong doi qua SET_PARAM tu mang
    if (strcmp(key, PARAM_SENSOR_SOURCE_ID) == 0) return DL_ERR_UNSUPPORTED;

    // Dang doc file khi khoi dong: chi ap dung, khong ghi lai
    if (g_loading) return dispatch_set_param(key, value);

    char before[PARAMS_BUF_SIZE];
    int have_before = export_params(before, sizeof(before)) == 0;

    int rc = dispatch_set_param(key, value);
    if (rc != DL_OK) {
        log_set_param("REJECTED ", key, value);
        return rc;
    }

    // Luu ngay de giu sau khi chay lai (file 00 muc 4.6). Ghi that bai thi
    // giu gia tri hien hanh truoc lenh va bao loi noi bo.
    char after[PARAMS_BUF_SIZE];
    if (export_params(after, sizeof(after)) != 0 || settings_save(g_runtime_path, after) != 0) {
        if (have_before) restore_params(before);
        log_dev("CONFIG", "SAVE_FAILED", g_runtime_path);
        return DL_ERR_INTERNAL;
    }
    log_set_param("", key, value);
    return DL_OK;
}

int device_logic_manual(const char *action, const char *argument) {
    return manual_controller_apply(g_config.type, action, argument);
}

void device_logic_manual_reason(char *out, size_t capacity) {
    if (!device_state_get_power()) {
        snprintf(out, capacity, "Power is off, turn it on first");
    } else if (g_config.type != DEVICE_FERTILIZER || !fertilizer_busy_reason(out, capacity)) {
        snprintf(out, capacity, "Invalid state");
    }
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
    automatic_controller_tick(g_config.type);
}

void device_logic_cleanup(void) {
    log_dev("SYSTEM", "CLEANUP", "SUCCESS");
}