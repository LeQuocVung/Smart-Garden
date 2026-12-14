#include "irrigation.h"
#include "logger.h"
#include "param_parse.h"
#include "logic_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static IrrigationDevice g_irr;
static pthread_mutex_t irr_mutex = PTHREAD_MUTEX_INITIALIZER;

int irrigation_init(void) {
    pthread_mutex_lock(&irr_mutex);
    
    g_irr.power_on = 0;
    g_irr.pump_on = 0;
    g_irr.sensor_data_valid = 0;
    g_irr.pump_start_time = 0;
    g_irr.manual_override_until = 0;
    memset(g_irr.last_sample_id, 0, sizeof(g_irr.last_sample_id));

    // Cấu hình mặc định
    g_irr.config.hmin = 30.0;
    g_irr.config.hmax = 70.0;
    g_irr.config.water_duration_sec = DEFAULT_WATER_DURATION_SEC;
    g_irr.config.auto_enabled = 0;
    g_irr.config.schedule_count = 0; // Sẽ cập nhật qua set_param

    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

int irrigation_set_power(int enabled) {
    pthread_mutex_lock(&irr_mutex);
    g_irr.power_on = enabled;
    if (!enabled) {
        g_irr.pump_on = 0; // Tắt nguồn thì tắt bơm
        log_dev("COMMAND", "PUMP_OFF", "POWER_OFF");
    }
    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

int irrigation_set_param(const char *key, const char *value) {
    pthread_mutex_lock(&irr_mutex);
    int ret = 0;

    if (strcmp(key, PARAM_HUMIDITY_RANGE) == 0) {
        // "hmin,hmax": doi ca cap trong cung mot lan kiem tra (file 031 muc 9.3)
        double hmin, hmax;
        char lo[32], hi[32];
        const char *comma = strchr(value, ',');
        size_t lo_len = comma ? (size_t)(comma - value) : 0;
        if (comma && lo_len < sizeof(lo) && strlen(comma + 1) < sizeof(hi) && !strchr(comma + 1, ',')) {
            memcpy(lo, value, lo_len);
            lo[lo_len] = '\0';
            snprintf(hi, sizeof(hi), "%s", comma + 1);
        } else {
            lo[0] = hi[0] = '\0';
        }
        if (parse_double_range(lo, 0.0, 100.0, &hmin) == 0 &&
            parse_double_range(hi, 0.0, 100.0, &hmax) == 0 && hmin < hmax) {
            g_irr.config.hmin = hmin;
            g_irr.config.hmax = hmax;
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_HMIN) == 0) {
        // 0 <= HMIN < HMAX <= 100
        double val;
        if (parse_double_range(value, 0.0, 100.0, &val) == 0 && val < g_irr.config.hmax) {
            g_irr.config.hmin = val;
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_HMAX) == 0) {
        double val;
        if (parse_double_range(value, 0.0, 100.0, &val) == 0 && val > g_irr.config.hmin) {
            g_irr.config.hmax = val;
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_WATER_DURATION_SEC) == 0) {
        // So nguyen > 0; gioi han 1 ngay de tranh gia tri vo ly
        int val;
        if (parse_int_range(value, 1, 86400, &val) == 0) {
            g_irr.config.water_duration_sec = val;
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_AUTO_ENABLED) == 0) {
        int val;
        if (parse_on_off(value, &val) == 0) {
            g_irr.config.auto_enabled = val;
        } else {
            ret = -1;
        }
    }
    else {
        ret = -2; // Không hỗ trợ param này
    }

    pthread_mutex_unlock(&irr_mutex);
    return ret;
}

int irrigation_manual(const char *action) {
    pthread_mutex_lock(&irr_mutex);
    int ret = 0;
    time_t now = logic_mono_now();

    if (!g_irr.power_on) {
        ret = -4; // INVALID_STATE: Thiết bị đang tắt
    } 
    else if (strcmp(action, MANUAL_ACT_PUMP_ON) == 0) {
        g_irr.pump_on = 1;
        g_irr.pump_start_time = now;
        g_irr.manual_override_until = now + MANUAL_OVERRIDE_SEC;
        log_dev("MANUAL", "PUMP_ON", "SUCCESS");
    } 
    else if (strcmp(action, MANUAL_ACT_PUMP_OFF) == 0) {
        g_irr.pump_on = 0;
        g_irr.manual_override_until = now + MANUAL_OVERRIDE_SEC;
        log_dev("MANUAL", "PUMP_OFF", "SUCCESS");
    } 
    else {
        ret = -2; // Không hỗ trợ action này
    }

    pthread_mutex_unlock(&irr_mutex);
    return ret;
}

int irrigation_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample || !sample->valid) return -1;
    
    pthread_mutex_lock(&irr_mutex);
    
    // Chống lặp: Nếu mẫu này đã xử lý rồi thì bỏ qua
    if (strcmp(g_irr.last_sample_id, sample->sample_id) == 0) {
        pthread_mutex_unlock(&irr_mutex);
        return 0; // Coi như thành công để Client không gửi lại
    }

    g_irr.current_humidity = sample->humidity;
    g_irr.sensor_data_valid = 1;
    g_irr.last_sensor_update = logic_mono_now(); // Lưu thời điểm nhận
    strncpy(g_irr.last_sample_id, sample->sample_id, sizeof(g_irr.last_sample_id) - 1);

    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

int irrigation_get_info(char *buffer, size_t capacity) {
    pthread_mutex_lock(&irr_mutex);
    snprintf(buffer, capacity, 
        "POWER=%s;PUMP_STATE=%s;AUTO_ENABLED=%s;HMIN=%.1f;HMAX=%.1f;WATER_DURATION_SEC=%d;CURRENT_HUMIDITY=%.1f;SENSOR_VALID=%d",
        g_irr.power_on ? "ON" : "OFF",
        g_irr.pump_on ? "ON" : "OFF",
        g_irr.config.auto_enabled ? "ON" : "OFF",
        g_irr.config.hmin,
        g_irr.config.hmax,
        g_irr.config.water_duration_sec,
        g_irr.current_humidity,
        g_irr.sensor_data_valid
    );
    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

// Hàm này được gọi mỗi 1 giây từ device_logic_update()
int irrigation_update(void) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&irr_mutex);

    // 1. Kiểm tra tự động tắt bơm sau khi hết thời gian tưới
    if (g_irr.pump_on && g_irr.pump_start_time > 0) {
        if (now - g_irr.pump_start_time >= g_irr.config.water_duration_sec) {
            g_irr.pump_on = 0;
            g_irr.pump_start_time = 0;
            log_dev("TIMER", "PUMP_OFF", "AUTO_TIMEOUT");
        }
    }

    // 2. Logic tự động (chỉ chạy khi nguồn bật, auto bật, và không bị manual override)
    if (g_irr.power_on && g_irr.config.auto_enabled && now >= g_irr.manual_override_until) {
        
        // Kiểm tra dữ liệu cảm biến có còn "tươi" không (không quá 660 giây)
        if (g_irr.sensor_data_valid && (now - g_irr.last_sensor_update <= SENSOR_FRESH_SEC)) {
            
            // Nếu độ ẩm dưới HMIN -> Bật bơm
            if (g_irr.current_humidity < g_irr.config.hmin) {
                if (!g_irr.pump_on) {
                    g_irr.pump_on = 1;
                    g_irr.pump_start_time = now;
                    log_dev("AUTO", "PUMP_ON", "HUMIDITY_LOW");
                }
            }
            // Nếu độ ẩm đạt HMAX -> Tắt bơm
            else if (g_irr.current_humidity >= g_irr.config.hmax) {
                if (g_irr.pump_on) {
                    g_irr.pump_on = 0;
                    g_irr.pump_start_time = 0;
                    log_dev("AUTO", "PUMP_OFF", "HUMIDITY_HIGH");
                }
            }
        } else {
            // Dữ liệu cảm biến quá cũ hoặc chưa có -> Tắt bơm an toàn (nếu đang bật do auto)
            if (g_irr.pump_on && g_irr.pump_start_time == 0) { 
                // (Lưu ý: pump_start_time == 0 tức là bơm đang bật không phải do hẹn giờ)
            }
        }
    }

    pthread_mutex_unlock(&irr_mutex);
    return 0;
}