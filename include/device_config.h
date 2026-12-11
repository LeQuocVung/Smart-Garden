#ifndef DEVICE_CONFIG_H
#define DEVICE_CONFIG_H

#include "protocol.h" // Sử dụng chung DeviceType, các hằng số MAX_LEN từ Người 1

/* Cấu trúc cấu hình khởi tạo thiết bị do Server truyền vào */
typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    char device_name[MAX_DEVICE_NAME_LEN];
    DeviceType type;
    
    char config_path[256];      // Đường dẫn file config gốc (vd: config/sensor.conf)
    char runtime_path[256];     // Đường dẫn file config runtime (vd: data/devices/DEV-S01/settings.conf)
} DeviceConfig;

#endif // DEVICE_CONFIG_H