#include "fertilizer.h"
#include "logger.h"
#include "param_parse.h"
#include "logic_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static FertilizerDevice g_fert;
static pthread_mutex_t fert_mutex = PTHREAD_MUTEX_INITIALIZER;

int fertilizer_init(void) {
    pthread_mutex_lock(&fert_mutex);
    
    g_fert.power_on = 0;
    g_fert.fertilizing = 0;
    g_fert.sensor_data_valid = 0;
    g_fert.fertilize_start_time = 0;
    g_fert.cooldown_until = 0;
    g_fert.manual_override_until = 0;
    memset(g_fert.last_sample_id, 0, sizeof(g_fert.last_sample_id));

    // Cấu hình mặc định
    g_fert.config.nmin = 20.0;
    g_fert.config.pmin = 15.0;
    g_fert.config.kmin = 25.0;
    g_fert.config.concentration_g_per_l = 2.5;
    g_fert.config.volume_l = 5.0;
    g_fert.config.auto_enabled = 0;

    pthread_mutex_unlock(&fert_mutex);
    return 0;
}

int fertilizer_set_power(int enabled) {
    pthread_mutex_lock(&fert_mutex);
    g_fert.power_on = enabled;
    if (!enabled) {
        if (g_fert.fertilizing) {
            g_fert.fertilizing = 0;
            log_dev("COMMAND", "FERTILIZE", "ABORTED_POWER_OFF");
        }
    }
    pthread_mutex_unlock(&fert_mutex);
    return 0;
}

int fertilizer_set_param(const char *key, const char *value) {
    pthread_mutex_lock(&fert_mutex);
    int ret = 0;

    double val;
    int flag;

    // N/P/K va nguong dung mg/kg, mien 0-1000 (file 00 muc 3.7)
    if (strcmp(key, PARAM_NMIN) == 0) {
        if (parse_double_range(value, NPK_MIN_MG_KG, NPK_MAX_MG_KG, &val) == 0) g_fert.config.nmin = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_PMIN) == 0) {
        if (parse_double_range(value, NPK_MIN_MG_KG, NPK_MAX_MG_KG, &val) == 0) g_fert.config.pmin = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_KMIN) == 0) {
        if (parse_double_range(value, NPK_MIN_MG_KG, NPK_MAX_MG_KG, &val) == 0) g_fert.config.kmin = val; else ret = -1;
    }
    // C > 0 va V > 0; gioi han tren de khoi luong m = C*V nam trong mien mo phong
    else if (strcmp(key, PARAM_CONCENTRATION) == 0) {
        if (parse_double_range(value, 0.0, MAX_CONCENTRATION_G_PER_L, &val) == 0 && val > 0) g_fert.config.concentration_g_per_l = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_VOLUME) == 0) {
        if (parse_double_range(value, 0.0, MAX_VOLUME_L, &val) == 0 && val > 0) g_fert.config.volume_l = val; else ret = -1;
    }
    else if (strcmp(key, PARAM_AUTO_ENABLED) == 0) {
        if (parse_on_off(value, &flag) == 0) g_fert.config.auto_enabled = flag; else ret = -1;
    }
    else {
        ret = -2;
    }

    pthread_mutex_unlock(&fert_mutex);
    return ret;
}

int fertilizer_manual(const char *action) {
    pthread_mutex_lock(&fert_mutex);
    int ret = 0;
    time_t now = logic_mono_now();

    if (!g_fert.power_on) {
        ret = -4; // Thiết bị đang tắt
    } 
    else if (strcmp(action, MANUAL_ACT_FERTILIZE) == 0) {
        if (g_fert.fertilizing || now < g_fert.cooldown_until) {
            ret = -4; // Đang bón hoặc đang trong thời gian nghỉ
        } else {
            g_fert.fertilizing = 1;
            g_fert.fertilize_start_time = now;
            g_fert.manual_override_until = now + MANUAL_OVERRIDE_SEC;
            log_dev("MANUAL", "FERTILIZE", "STARTED");
        }
    } 
    else {
        ret = -2;
    }

    pthread_mutex_unlock(&fert_mutex);
    return ret;
}

int fertilizer_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample || !sample->valid) return -1;
    
    pthread_mutex_lock(&fert_mutex);
    
    // Chống lặp
    if (strcmp(g_fert.last_sample_id, sample->sample_id) == 0) {
        pthread_mutex_unlock(&fert_mutex);
        return 0; 
    }

    g_fert.current_n = sample->nitrogen;
    g_fert.current_p = sample->phosphorus;
    g_fert.current_k = sample->potassium;
    g_fert.sensor_data_valid = 1;
    g_fert.last_sensor_update = logic_mono_now();
    strncpy(g_fert.last_sample_id, sample->sample_id, sizeof(g_fert.last_sample_id) - 1);

    pthread_mutex_unlock(&fert_mutex);
    return 0;
}

int fertilizer_get_info(char *buffer, size_t capacity) {
    pthread_mutex_lock(&fert_mutex);
    double mass = g_fert.config.concentration_g_per_l * g_fert.config.volume_l;
    
    snprintf(buffer, capacity, 
        "POWER=%s;FERTILIZING=%s;AUTO_ENABLED=%s;NMIN=%.1f;PMIN=%.1f;KMIN=%.1f;CURRENT_N=%.1f;CURRENT_P=%.1f;CURRENT_K=%.1f;MASS_G=%.1f",
        g_fert.power_on ? "ON" : "OFF",
        g_fert.fertilizing ? "YES" : "NO",
        g_fert.config.auto_enabled ? "ON" : "OFF",
        g_fert.config.nmin, g_fert.config.pmin, g_fert.config.kmin,
        g_fert.current_n, g_fert.current_p, g_fert.current_k,
        mass
    );
    pthread_mutex_unlock(&fert_mutex);
    return 0;
}

// Hàm xử lý chu kỳ bón và tự động
int fertilizer_update(void) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&fert_mutex);

    // 1. Kiểm tra kết thúc chu trình bón (kéo dài 5 giây)
    if (g_fert.fertilizing && g_fert.fertilize_start_time > 0) {
        if (now - g_fert.fertilize_start_time >= FERTILIZE_DURATION_SEC) {
            g_fert.fertilizing = 0;
            g_fert.fertilize_start_time = 0;
            g_fert.cooldown_until = now + FERTILIZER_COOLDOWN_SEC; // Bắt đầu nghỉ 60s
            log_dev("TIMER", "FERTILIZE", "COMPLETED");
        }
    }

    // 2. Logic tự động (chỉ chạy khi thỏa mãn điều kiện)
    if (g_fert.power_on && g_fert.config.auto_enabled && !g_fert.fertilizing) {
        
        // Nếu đang trong thời gian override hoặc cooldown -> Không làm gì
        if (now < g_fert.manual_override_until || now < g_fert.cooldown_until) {
            pthread_mutex_unlock(&fert_mutex);
            return 0;
        }

        // Kiểm tra dữ liệu cảm biến
        if (g_fert.sensor_data_valid && (now - g_fert.last_sensor_update <= SENSOR_FRESH_SEC)) {
            
            // Nếu bất kỳ chỉ số nào dưới ngưỡng -> Kích hoạt bón
            if (g_fert.current_n < g_fert.config.nmin || 
                g_fert.current_p < g_fert.config.pmin || 
                g_fert.current_k < g_fert.config.kmin) {
                
                g_fert.fertilizing = 1;
                g_fert.fertilize_start_time = now;
                log_dev("AUTO", "FERTILIZE", "STARTED_LOW_NPK");
            }
        }
    }

    pthread_mutex_unlock(&fert_mutex);
    return 0;
}