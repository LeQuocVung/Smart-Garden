#include "light.h"
#include "logger.h"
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
    g_light.config.power_watt = 60;

    pthread_mutex_unlock(&light_mutex);
    return 0;
}

int light_set_power(int enabled) {
    pthread_mutex_lock(&light_mutex);
    g_light.power_on = enabled;
    if (!enabled) {
        g_light.light_on = 0;
        log_event("LIGHT", "COMMAND", "LIGHT_OFF", "POWER_OFF");
    }
    pthread_mutex_unlock(&light_mutex);
    return 0;
}

int light_set_param(const char *key, const char *value) {
    pthread_mutex_lock(&light_mutex);
    int ret = 0;

    if (strcmp(key, PARAM_POWER_WATT) == 0) {
        int val = atoi(value);
        if (val > 0) g_light.config.power_watt = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_SCHEDULE_ENABLED) == 0) {
        g_light.config.schedule_enabled = (strcmp(value, VAL_ON) == 0) ? 1 : 0;
    }
    else if (strcmp(key, PARAM_SCHEDULE) == 0) {
        // Parse chuỗi "18:00-22:00"
        int sh, sm, eh, em;
        if (sscanf(value, "%d:%d-%d:%d", &sh, &sm, &eh, &em) == 4) {
            if (sh >= 0 && sh < 24 && eh >= 0 && eh < 24 && sm >= 0 && sm < 60 && em >= 0 && em < 60) {
                g_light.config.start_hour = sh;
                g_light.config.start_minute = sm;
                g_light.config.end_hour = eh;
                g_light.config.end_minute = em;
            } else {
                ret = -1;
            }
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
        log_event("LIGHT", "MANUAL", "LIGHT_ON", "SUCCESS");
    }
    else if (strcmp(action, MANUAL_ACT_LIGHT_OFF) == 0) {
        g_light.light_on = 0;
        g_light.manual_override_until = now + MANUAL_OVERRIDE_SEC;
        log_event("LIGHT", "MANUAL", "LIGHT_OFF", "SUCCESS");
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
        "POWER=%s;LIGHT_STATE=%s;POWER_WATT=%d;SCHEDULE_ENABLED=%s;SCHEDULE=%02d:%02d-%02d:%02d",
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
            log_event("LIGHT", "SCHEDULE", "LIGHT_ON", "START_TIME");
        } else if (!should_on && g_light.light_on) {
            g_light.light_on = 0;
            log_event("LIGHT", "SCHEDULE", "LIGHT_OFF", "END_TIME");
        }
    }

    pthread_mutex_unlock(&light_mutex);
    return 0;
}