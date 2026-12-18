#include "fertilizer.h"
#include "logger.h"
#include "param_parse.h"
#include "logic_clock.h"
#include "device_state.h"
#include "automatic_controller.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static FertilizerDevice g_fert;
static pthread_mutex_t fert_mutex = PTHREAD_MUTEX_INITIALIZER;

// Bat dau mot chu ky bon FERTILIZE_DURATION_SEC; goi khi dang giu fert_mutex
static void start_cycle(const char *source, time_t now) {
    char result[64];
    g_fert.fertilizing = 1;
    g_fert.fertilize_start_time = now;
    snprintf(result, sizeof(result), "STARTED mass_g=%g",
             g_fert.config.concentration_g_per_l * g_fert.config.volume_l);
    log_dev(source, "FERTILIZE", result);
}

int fertilizer_init(void) {
    pthread_mutex_lock(&fert_mutex);
    memset(&g_fert, 0, sizeof(g_fert)); // Xoa sach trang thai (N/P/K, mau, timer...)
    g_fert.fertilizing = 0;
    g_fert.sensor_data_valid = 0;
    g_fert.fertilize_start_time = 0;
    g_fert.cooldown_until = 0;
    snapshot_tracker_init(&g_fert.sample);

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
    else if (strcmp(key, PARAM_SENSOR_SOURCE_ID) == 0) {
        // Sensor cung vuon duoc phep gui SENSOR_SAMPLE (file 00 muc 3.8)
        if (snapshot_set_source(&g_fert.sample, value) == 0) {
            if (!g_fert.sample.has_sample) g_fert.sensor_data_valid = 0;
        } else {
            ret = -1;
        }
    }
    else {
        ret = -2;
    }

    pthread_mutex_unlock(&fert_mutex);
    return ret;
}

// Bat dau mot chu ky bon theo lenh tay; -4 neu tat nguon, dang bon hoac dang nghi
int fertilizer_manual_fertilize(void) {
    pthread_mutex_lock(&fert_mutex);
    int ret = 0;
    time_t now = logic_mono_now();
    if (!device_state_get_power()) {
        ret = -4; // Thiết bị đang tắt
    } else if (g_fert.fertilizing || now < g_fert.cooldown_until) {
        ret = -4; // Đang bón hoặc đang trong thời gian nghỉ (file 031 muc 6.6)
    } else {
        start_cycle("MANUAL", now);
    }
    pthread_mutex_unlock(&fert_mutex);
    return ret;
}

int fertilizer_busy_reason(char *out, size_t capacity) {
    pthread_mutex_lock(&fert_mutex);
    time_t now = logic_mono_now();
    int busy = 1;
    if (g_fert.fertilizing) {
        snprintf(out, capacity, "Fertilizing in progress");
    } else if (now < g_fert.cooldown_until) {
        snprintf(out, capacity, "Resting between cycles, try again in %ld s",
                 (long)(g_fert.cooldown_until - now));
    } else {
        busy = 0;
    }
    pthread_mutex_unlock(&fert_mutex);
    return busy;
}

int fertilizer_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample) return -1;
    time_t now = logic_mono_now();

    pthread_mutex_lock(&fert_mutex);

    // Kiem tra nguon, SAMPLE_ID, tuoi mau, du ca N/P/K hop le va mau lap.
    // Mau sai thi giu nguyen snapshot cu (file 031 muc 6.4).
    int rc = snapshot_accept(&g_fert.sample, sample, SNAPSHOT_NEED_NPK, now);
    if (rc == SNAPSHOT_NEW) {
        g_fert.current_n = sample->nitrogen;
        g_fert.current_p = sample->phosphorus;
        g_fert.current_k = sample->potassium;
        g_fert.sensor_data_valid = 1;
        log_dev("RELAY", "SAMPLE_ACCEPTED", sample->sample_id);

        // Snapshot hop le duoc xet mot lan (file 031 muc 6.5, file 00 muc 4.5):
        // kich hoat toi da mot chu ky. Mau den luc dang bon, cooldown hoac
        // override khong duoc de danh de bon sau.
        int below = sample->nitrogen < g_fert.config.nmin ||
                    sample->phosphorus < g_fert.config.pmin ||
                    sample->potassium < g_fert.config.kmin;
        if (below && automatic_controller_allowed(g_fert.config.auto_enabled) &&
            !g_fert.fertilizing && now >= g_fert.cooldown_until) {
            start_cycle("AUTO", now);
        }
        rc = 0;
    } else if (rc == SNAPSHOT_DUPLICATE) {
        rc = 0; // ACK nhung khong gia han, khong kich hoat lai
    } else {
        log_dev("RELAY", "SAMPLE_REJECTED", rc == -4 ? "NO_SENSOR_SOURCE_ID" : "INVALID_SAMPLE");
    }

    pthread_mutex_unlock(&fert_mutex);
    return rc;
}

int fertilizer_get_info(char *buffer, size_t capacity) {
    pthread_mutex_lock(&fert_mutex);
    double mass = g_fert.config.concentration_g_per_l * g_fert.config.volume_l;
    char n[32], p[32], k[32];
    // Chua nhan mau nao thi N/P/K la '-' (file 00 muc 3.7)
    if (g_fert.sample.has_sample) {
        snprintf(n, sizeof(n), "%g", g_fert.current_n);
        snprintf(p, sizeof(p), "%g", g_fert.current_p);
        snprintf(k, sizeof(k), "%g", g_fert.current_k);
    } else {
        snprintf(n, sizeof(n), "%s", VAL_NONE);
        snprintf(p, sizeof(p), "%s", VAL_NONE);
        snprintf(k, sizeof(k), "%s", VAL_NONE);
    }
    // Khoa INFO theo file 031 muc 6.7: C, V va khoi luong phan
    snprintf(buffer, capacity,
        "POWER=%s;FERTILIZING=%s;AUTO_ENABLED=%s;NMIN=%g;PMIN=%g;KMIN=%g;"
        "CURRENT_N=%s;CURRENT_P=%s;CURRENT_K=%s;"
        "CONCENTRATION_G_PER_L=%g;VOLUME_L=%g;FERTILIZER_MASS_G=%g;"
        "RUN_ID=%s;FERTILIZED_TOTAL_G=%g",
        device_state_get_power() ? "ON" : "OFF",
        g_fert.fertilizing ? "YES" : "NO",
        g_fert.config.auto_enabled ? "ON" : "OFF",
        g_fert.config.nmin, g_fert.config.pmin, g_fert.config.kmin,
        n, p, k,
        g_fert.config.concentration_g_per_l, g_fert.config.volume_l, mass,
        device_state_run_id(), g_fert.fertilized_total_g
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
            // m = C x V cua chu ky vua xong; Controller chuyen tong nay sang Sensor
            g_fert.fertilized_total_g += g_fert.config.concentration_g_per_l * g_fert.config.volume_l;
            log_dev("TIMER", "FERTILIZE", "COMPLETED");
        }
    }

    // Khong xet nguong o day: moi mau chi duoc xet mot lan trong apply_snapshot,
    // neu khong cu het cooldown mau cu lai kich hoat them mot chu ky bon.

    pthread_mutex_unlock(&fert_mutex);
    return 0;
}
// Tham so can luu de giu sau khi chay lai (file 031 muc 13), dang "KEY=VALUE\n"
int fertilizer_export_params(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    pthread_mutex_lock(&fert_mutex);
    int n = snprintf(buffer, capacity,
        "NMIN=%.15g\nPMIN=%.15g\nKMIN=%.15g\nCONCENTRATION_G_PER_L=%.15g\nVOLUME_L=%.15g\nAUTO_ENABLED=%s\n",
        g_fert.config.nmin, g_fert.config.pmin, g_fert.config.kmin,
        g_fert.config.concentration_g_per_l, g_fert.config.volume_l,
        g_fert.config.auto_enabled ? "ON" : "OFF");
    pthread_mutex_unlock(&fert_mutex);
    return (n < 0 || (size_t)n >= capacity) ? -1 : 0;
}
