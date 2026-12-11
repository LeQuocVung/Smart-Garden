#include "device_logic.h"
#include "logger.h"
#include <stdio.h>
#include <string.h>

// Biến toàn cục (static) giữ cấu hình thiết bị
static DeviceConfig g_config;

int device_logic_init(const DeviceConfig *config) {
    if (!config) return -1;
    
    // Lưu cấu hình
    memcpy(&g_config, config, sizeof(DeviceConfig));
    
    // Ghi log khởi động
    log_event(g_config.device_id, "SYSTEM", "INIT", "SUCCESS");

    // Tùy theo loại thiết bị, gọi hàm init tương ứng (sẽ làm ở bước sau)
    switch (g_config.type) {
        case DEVICE_SENSOR:
            // TODO: sensor_init();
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
    
    return 0; // 0 = PROTO_OK
}

int device_logic_get_info(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    
    // Tạm thời trả về chuỗi rỗng hoặc dữ liệu giả để test
    snprintf(buffer, capacity, "POWER=OFF;STATUS=MOCK_DATA");
    return 0;
}

int device_logic_set_power(int enabled) {
    log_event(g_config.device_id, "COMMAND", "SET_POWER", enabled ? "ON" : "OFF");
    return 0;
}

int device_logic_set_param(const char *key, const char *value) {
    log_event(g_config.device_id, "COMMAND", "SET_PARAM", key);
    return 0;
}

int device_logic_manual(const char *action, const char *argument) {
    log_event(g_config.device_id, "COMMAND", "MANUAL", action);
    return 0;
}

int device_logic_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample) return -1;
    return 0;
}

void device_logic_update(void) {
    // Hàm này Server sẽ gọi mỗi 1 giây. 
    // Tạm thời để trống.
}

void device_logic_cleanup(void) {
    log_event(g_config.device_id, "SYSTEM", "CLEANUP", "SUCCESS");
}