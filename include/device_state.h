#ifndef DEVICE_STATE_H
#define DEVICE_STATE_H

#include <time.h>
#include "protocol.h"

/* Trang thai chung cua thiet bi (file 031 muc 3.2, 16.2). Day la noi duy
 * nhat giu trang thai nguon va thoi han Manual Override; cac module chi
 * giu trang thai co cau rieng (pump_on, light_on, fertilizing).
 * Moi ham deu an toan da luong. */
typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    char device_name[MAX_DEVICE_NAME_LEN];
    DeviceType type;
    int power_on;
    time_t manual_override_until; // Dong ho monotonic
    char run_id[17];              // Ma ngau nhien cua lan chay nay (hex)
} DeviceState;

void device_state_init(const char *device_id, const char *device_name, DeviceType type);
int  device_state_get(DeviceState *out);
// Ma lan chay (16 ky tu hex), doi moi lan khoi dong tien trinh
const char *device_state_run_id(void);

// Tra trang thai nguon truoc khi doi (de biet co chuyen OFF->ON hay khong)
int  device_state_set_power(int enabled);
int  device_state_get_power(void);

// Lenh tay hop le: tu dong khong ghi de trong MANUAL_OVERRIDE_SEC (file 031 muc 11.2)
// Tra thoi han cu de manual_controller tra lai neu lenh bi tu choi.
time_t device_state_start_override(void);
void   device_state_restore_override(time_t previous_until);
int    device_state_override_active(void);

#endif // DEVICE_STATE_H
