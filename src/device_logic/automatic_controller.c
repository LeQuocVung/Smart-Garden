#include "automatic_controller.h"
#include "device_state.h"
#include "logic_clock.h"
#include "sensor.h"
#include "irrigation.h"
#include "fertilizer.h"
#include "light.h"
#include <time.h>

int automatic_controller_allowed(int auto_enabled) {
    if (!device_state_get_power()) return 0;        // 1. Tat nguon: dung moi thu
    if (device_state_override_active()) return 0;   // 2. Giu trang thai lenh tay
    return auto_enabled ? 1 : 0;                    // 3. Tu dong neu duoc bat
}

void automatic_controller_tick(DeviceType type) {
    // Lich dung gio he thong (file 031 muc 4.4); moi thoi luong dung monotonic
    time_t wall = logic_wall_now();
    struct tm local;
    int have_local = localtime_r(&wall, &local) != NULL;

    switch (type) {
        case DEVICE_SENSOR:
            sensor_update();            // Lay mau khi den chu ky
            break;
        case DEVICE_IRRIGATION:
            irrigation_update();        // Timer WATER_DURATION_SEC, mau het han
            if (have_local) irrigation_run_schedule(&local);
            break;
        case DEVICE_FERTILIZER:
            fertilizer_update();        // Ket thuc chu ky bon, bat dau nghi
            break;
        case DEVICE_LIGHT:
            if (have_local) light_run_schedule(&local);
            break;
        default:
            break;
    }
    // Nguong do am va N/P/K duoc xet khi nhan mau moi (apply_snapshot),
    // khong xet lai moi giay (file 031 muc 5.4, 6.5).
}
