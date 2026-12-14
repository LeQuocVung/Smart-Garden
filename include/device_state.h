#ifndef DEVICE_STATE_H
#define DEVICE_STATE_H

#include "protocol.h"

// Lưu trạng thái nguồn dùng chung cho mọi thiết bị
typedef struct {
    int power_on;
} DeviceState;

// Các hàm tiện ích
void device_state_init(void);
void device_state_set_power(int enabled);
int  device_state_get_power(void);

#endif // DEVICE_STATE_H