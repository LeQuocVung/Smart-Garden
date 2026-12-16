#ifndef DEVICE_CONFIG_H
#define DEVICE_CONFIG_H

#include "protocol.h"

typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    char device_name[MAX_DEVICE_NAME_LEN];
    DeviceType type;
    char config_path[256];
    char runtime_path[256];
} DeviceConfig;

// Hàm đọc file cấu hình (trả về 0 nếu thành công)
int load_device_config(const char *filepath, DeviceType type);

// Doc data/devices/<id>/settings.conf (tham so da doi qua SET_PARAM); -1 neu chua co file
int load_runtime_settings(const char *filepath);

#endif // DEVICE_CONFIG_H