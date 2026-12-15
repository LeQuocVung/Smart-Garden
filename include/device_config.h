#ifndef DEVICE_CONFIG_H
#define DEVICE_CONFIG_H

<<<<<<< HEAD
#include "protocol.h"

=======
#include "protocol.h" // Sử dụng chung DeviceType, các hằng số MAX_LEN từ Người 1

/* Cấu trúc cấu hình khởi tạo thiết bị do Server truyền vào */
>>>>>>> origin/Hoang1
typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    char device_name[MAX_DEVICE_NAME_LEN];
    DeviceType type;
<<<<<<< HEAD
    char config_path[256];
    char runtime_path[256];
} DeviceConfig;

// Hàm đọc file cấu hình (trả về 0 nếu thành công)
int load_device_config(const char *filepath, DeviceType type);

// Doc data/devices/<id>/settings.conf (tham so da doi qua SET_PARAM); -1 neu chua co file
int load_runtime_settings(const char *filepath);

=======
    
    char config_path[256];      // Đường dẫn file config gốc (vd: config/sensor.conf)
    char runtime_path[256];     // Đường dẫn file config runtime (vd: data/devices/DEV-S01/settings.conf)
} DeviceConfig;

>>>>>>> origin/Hoang1
#endif // DEVICE_CONFIG_H