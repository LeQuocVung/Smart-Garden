#include "light.h"
#include "logger.h"
#include "param_parse.h"
#include "logic_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static LightDevice g_light;
static pthread_mutex_t light_mutex = PTHREAD_MUTEX_INITIALIZER;

int light_init(void) {
    pthread_mutex_lock(&light_mutex);
    
    g_light.power_on = 0;
    g_light.light_on = 0;
    g_light.manual_override_until = 0;

    // Cấu hình mặc định
    g_light.config.start_hour = 18;
    g_light.config.start_minute = 0;
    g_light.config.end_hour = 22;
    g_light.config.end_minute = 0;
    g_light.config.schedule_enabled = 0;
    g_light.config.power_watt = 60.0;

    pthread_mutex_unlock(&light_mutex);
    return 0;
}

int light_set_power(int enabled) {
    pthread_mutex_lock(&light_mutex);
    g_light.power_on = enabled;
    if (!enabled) {
        g_light.light_on = 0;
        log_dev("COMMAND", "LIGHT_OFF", "POWER_OFF");
    }
    pthread_mutex_unlock(&light_mutex);
    return 0;
}

int light_set_param(const char *key, const char *value) {
    pthread_mutex_lock(&light_mutex);
    int ret = 0;

    if (strcmp(key, PARAM_POWER_WATT) == 0) {
        // Kieu Float, > 0 (file 00 muc 3.7)
        double val;
        if (parse_double_range(value, 0.0, MAX_POWER_WATT, &val) == 0 && val > 0) {
            g_light.config.power_watt = val;
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_SCHEDULE_ENABLED) == 0) {
        int val;
        if (parse_on_off(value, &val) == 0) g_light.config.schedule_enabled = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_SCHEDULE) == 0) {
        // Dung dinh dang "HH:MM-HH:MM"; gio bat va gio tat phai khac nhau
        int sh, sm, eh, em;
        char start[8], end[8];
        const char *dash = strchr(value, '-');
        if (dash && dash - value == 5 && strlen(dash + 1) == 5) {
            memcpy(start, value, 5); start[5] = '\0';
            memcpy(end, dash + 1, 5); end[5] = '\0';
        } else {
            start[0] = end[0] = '\0';
        }
        if (parse_hhmm(start, &sh, &sm) == 0 && parse_hhmm(end, &eh, &em) == 0 &&
            (sh != eh || sm != em)) {
            g_light.config.start_hour = sh;
            g_light.config.start_minute = sm;
            g_light.config.end_hour = eh;
            g_light.config.end_minute = em;
        } else {
            ret = -1;
        }
    }
    else {
        ret = -2;
    }

    pthread_mutex_unlock(&light_mutex);
    return ret;
}

int light_manual(const char *action) {
    pthread_mutex_lock(&light_mutex);
    int ret = 0;
    time_t now = logic_mono_now();

    if (!g_light.power_on) {
        ret = -4; // Thiết bị đang tắt
    }
    else if (strcmp(action, MANUAL_ACT_LIGHT_ON) == 0) {
        g_light.light_on = 1;
        g_light.manual_override_until = now + MANUAL_OVERRIDE_SEC;
        log_dev("MANUAL", "LIGHT_ON", "SUCCESS");
    }
    else if (strcmp(action, MANUAL_ACT_LIGHT_OFF) == 0) {
        g_light.light_on = 0;
        g_light.manual_override_until = now + MANUAL_OVERRIDE_SEC;
        log_dev("MANUAL", "LIGHT_OFF", "SUCCESS");
    }
    else {
        ret = -2;
    }

    pthread_mutex_unlock(&light_mutex);
    return ret;
}

int light_get_info(char *buffer, size_t capacity) {
    pthread_mutex_lock(&light_mutex);
    snprintf(buffer, capacity, 
        "POWER=%s;LIGHT_STATE=%s;POWER_WATT=%g;SCHEDULE_ENABLED=%s;SCHEDULE=%02d:%02d-%02d:%02d",
        g_light.power_on ? "ON" : "OFF",
        g_light.light_on ? "ON" : "OFF",
        g_light.config.power_watt,
        g_light.config.schedule_enabled ? "ON" : "OFF",
        g_light.config.start_hour, g_light.config.start_minute,
        g_light.config.end_hour, g_light.config.end_minute
    );
    pthread_mutex_unlock(&light_mutex);
    return 0;
}

// Hàm xử lý tự động theo lịch (gọi mỗi 1 giây)
int light_update(void) {
    time_t now = logic_mono_now();
    time_t wall = logic_wall_now();
    struct tm local_time;
    localtime_r(&wall, &local_time);
    int current_mins = local_time.tm_hour * 60 + local_time.tm_min;

    pthread_mutex_lock(&light_mutex);

    // Nếu đang trong thời gian Override (vừa bấm tay) hoặc đang tắt nguồn -> Không can thiệp
    if (now < g_light.manual_override_until || !g_light.power_on) {
        pthread_mutex_unlock(&light_mutex);
        return 0;
    }

    // Xử lý logic theo lịch
    if (g_light.config.schedule_enabled) {
        int start_mins = g_light.config.start_hour * 60 + g_light.config.start_minute;
        int end_mins = g_light.config.end_hour * 60 + g_light.config.end_minute;

        int should_on = 0;

        if (start_mins <= end_mins) {
            // Lịch bình thường (vd: 18:00 - 22:00)
            if (current_mins >= start_mins && current_mins < end_mins) {
                should_on = 1;
            }
        } else {
            // Lịch qua nửa đêm (vd: 22:00 - 06:00)
            if (current_mins >= start_mins || current_mins < end_mins) {
                should_on = 1;
            }
        }

        // Áp dụng trạng thái đèn
        if (should_on && !g_light.light_on) {
            g_light.light_on = 1;
            log_dev("SCHEDULE", "LIGHT_ON", "START_TIME");
        } else if (!should_on && g_light.light_on) {
            g_light.light_on = 0;
            log_dev("SCHEDULE", "LIGHT_OFF", "END_TIME");
        }
    }

    pthread_mutex_unlock(&light_mutex);
    return 0;
}
// Tham so can luu de giu sau khi chay lai (file 031 muc 13), dang "KEY=VALUE\n"
int light_export_params(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    pthread_mutex_lock(&light_mutex);
    int n = snprintf(buffer, capacity,
        "POWER_WATT=%.15g\nSCHEDULE=%02d:%02d-%02d:%02d\nSCHEDULE_ENABLED=%s\n",
        g_light.config.power_watt,
        g_light.config.start_hour, g_light.config.start_minute,
        g_light.config.end_hour, g_light.config.end_minute,
        g_light.config.schedule_enabled ? "ON" : "OFF");
    pthread_mutex_unlock(&light_mutex);
    return (n < 0 || (size_t)n >= capacity) ? -1 : 0;
}
