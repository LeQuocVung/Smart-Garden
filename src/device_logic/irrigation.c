#include "irrigation.h"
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

static IrrigationDevice g_irr;
static pthread_mutex_t irr_mutex = PTHREAD_MUTEX_INITIALIZER;

// Doc "HH:MM[,HH:MM...]" (toi da MAX_SCHEDULES moc, khong trung nhau).
// Tra so moc, -1 neu sai dinh dang.
static int parse_schedule_list(const char *value, IrrigationTime *out) {
    if (!value || value[0] == '\0') return -1;
    int count = 0;
    const char *p = value;
    for (;;) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        char slot[8];
        int hour, minute;
        if (len != 5 || count >= MAX_SCHEDULES) return -1;
        memcpy(slot, p, len);
        slot[len] = '\0';
        if (parse_hhmm(slot, &hour, &minute) != 0) return -1;
        for (int i = 0; i < count; i++) {
            if (out[i].hour == hour && out[i].minute == minute) return -1;
        }
        out[count].hour = hour;
        out[count].minute = minute;
        count++;
        if (!comma) break;
        p = comma + 1;
    }
    return count;
}

static void format_schedule_list(char *buf, size_t cap) {
    size_t used = 0;
    buf[0] = '\0';
    for (int i = 0; i < g_irr.config.schedule_count && used < cap; i++) {
        int n = snprintf(buf + used, cap - used, "%s%02d:%02d", i ? "," : "",
                         g_irr.config.schedules[i].hour, g_irr.config.schedules[i].minute);
        if (n < 0) break;
        used += (size_t)n;
    }
    if (g_irr.config.schedule_count == 0) snprintf(buf, cap, "-");
}

static const char *source_name(int source) {
    switch (source) {
        case PUMP_SRC_AUTO:     return "AUTO";
        case PUMP_SRC_SCHEDULE: return "SCHEDULE";
        case PUMP_SRC_MANUAL:   return "MANUAL";
        default:                return "NONE";
    }
}

// Ham bat bom duy nhat cho moi nguon (file 00 muc 4.5). Goi khi dang giu irr_mutex.
// Bom dang chay thi khong mo them chu ky moi; rieng lenh tay tinh lai thoi luong.
static void start_watering(int source, time_t now, const char *reason) {
    if (g_irr.pump_on && source != PUMP_SRC_MANUAL) return;
    // Lenh tay khi bom dang chay: cong phan da tuoi truoc khi tinh lai thoi luong
    if (g_irr.pump_on) g_irr.watered_total_sec += (long)(now - g_irr.pump_start_time);
    g_irr.pump_on = 1;
    g_irr.pump_source = source;
    g_irr.pump_start_time = now;
    log_dev(source_name(source), "PUMP_ON", reason);
}

static void stop_pump(const char *source, const char *reason) {
    if (!g_irr.pump_on) return;
    // Cong so giay bom da chay; Controller chuyen tong nay sang Sensor
    g_irr.watered_total_sec += (long)(logic_mono_now() - g_irr.pump_start_time);
    g_irr.pump_on = 0;
    g_irr.pump_source = PUMP_SRC_NONE;
    log_dev(source, "PUMP_OFF", reason);
}

// Tu dong chi chay khi bat nguon, AUTO_ENABLED=ON va het override (file 031 muc 11.3)
static int auto_allowed(void) {
    return automatic_controller_allowed(g_irr.config.auto_enabled);
}

int irrigation_init(void) {
    pthread_mutex_lock(&irr_mutex);
    memset(&g_irr, 0, sizeof(g_irr)); // Xoa sach trang thai (do am, mau, timer...)
    g_irr.pump_on = 0;
    g_irr.sensor_data_valid = 0;
    g_irr.pump_start_time = 0;
    g_irr.pump_source = PUMP_SRC_NONE;
    snapshot_tracker_init(&g_irr.sample);

    // Cấu hình mặc định
    g_irr.config.hmin = 30.0;
    g_irr.config.hmax = 70.0;
    g_irr.config.water_duration_sec = DEFAULT_WATER_DURATION_SEC;
    g_irr.config.auto_enabled = 0;
    // SCHEDULE mac dinh 06:00,17:30 (file 031 muc 5.3)
    g_irr.config.schedules[0].hour = 6;
    g_irr.config.schedules[0].minute = 0;
    g_irr.config.schedules[1].hour = 17;
    g_irr.config.schedules[1].minute = 30;
    g_irr.config.schedule_count = 2;

    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

int irrigation_set_power(int enabled) {
    pthread_mutex_lock(&irr_mutex);
    if (!enabled) {
        stop_pump("COMMAND", "POWER_OFF"); // Tắt nguồn thì tắt bơm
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
    else if (strcmp(key, PARAM_SCHEDULE) == 0) {
        // "HH:MM,HH:MM": cac moc kiem tra va tuoi trong ngay (file 031 muc 5.5)
        IrrigationTime parsed[MAX_SCHEDULES];
        int count = parse_schedule_list(value, parsed);
        if (count > 0) {
            memcpy(g_irr.config.schedules, parsed, sizeof(parsed));
            g_irr.config.schedule_count = count;
            memset(g_irr.schedule_last_day, 0, sizeof(g_irr.schedule_last_day));
        } else {
            ret = -1;
        }
    }
    else if (strcmp(key, PARAM_SENSOR_SOURCE_ID) == 0) {
        // Sensor cung vuon duoc phep gui SENSOR_SAMPLE (file 00 muc 3.8)
        if (snapshot_set_source(&g_irr.sample, value) == 0) {
            if (!g_irr.sample.has_sample) g_irr.sensor_data_valid = 0;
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

// Bat/tat bom theo lenh tay; kiem tra action va override do manual_controller lam
int irrigation_manual_pump(int on) {
    pthread_mutex_lock(&irr_mutex);
    int ret = 0;
    if (!device_state_get_power()) {
        ret = -4; // INVALID_STATE: Thiết bị đang tắt
    } else if (on) {
        start_watering(PUMP_SRC_MANUAL, logic_mono_now(), "SUCCESS");
    } else {
        stop_pump("MANUAL", "SUCCESS");
    }
    pthread_mutex_unlock(&irr_mutex);
    return ret;
}

int irrigation_apply_snapshot(const SensorSnapshot *sample) {
    if (!sample) return -1;
    time_t now = logic_mono_now();

    pthread_mutex_lock(&irr_mutex);

    // Kiem tra nguon, SAMPLE_ID, tuoi mau, mien do am va mau lap
    int rc = snapshot_accept(&g_irr.sample, sample, SNAPSHOT_NEED_HUMIDITY, now);
    if (rc == SNAPSHOT_NEW) {
        g_irr.current_humidity = sample->humidity;
        g_irr.sensor_data_valid = 1;
        log_dev("RELAY", "SAMPLE_ACCEPTED", sample->sample_id);

        // Moi mau chi xet nguong mot lan, ngay khi nhan (file 031 muc 5.4, 5.5).
        // Mau den luc tat nguon, AUTO_ENABLED=OFF hoac dang override thi bo qua.
        if (auto_allowed()) {
            if (sample->humidity < g_irr.config.hmin) {
                start_watering(PUMP_SRC_AUTO, now, "HUMIDITY_LOW");
            } else if (sample->humidity >= g_irr.config.hmax) {
                stop_pump("AUTO", "HUMIDITY_HIGH");
            }
            // Giua hai nguong: giu trang thai bom
        }
        rc = 0;
    } else if (rc == SNAPSHOT_DUPLICATE) {
        rc = 0; // ACK nhung khong gia han, khong kich hoat lai
    } else {
        log_dev("RELAY", "SAMPLE_REJECTED", rc == -4 ? "NO_SENSOR_SOURCE_ID" : "INVALID_SAMPLE");
    }

    pthread_mutex_unlock(&irr_mutex);
    return rc;
}

int irrigation_get_info(char *buffer, size_t capacity) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&irr_mutex);
    char schedule[MAX_SCHEDULES * 6 + 1];
    char humidity[32];
    format_schedule_list(schedule, sizeof(schedule));
    // Chua nhan mau nao thi do am la '-' (file 00 muc 3.7)
    if (g_irr.sample.has_sample) {
        snprintf(humidity, sizeof(humidity), "%g", g_irr.current_humidity);
    } else {
        snprintf(humidity, sizeof(humidity), "%s", VAL_NONE);
    }
    // Khoa INFO theo file 031 muc 5.7
    snprintf(buffer, capacity,
        "POWER=%s;PUMP_STATE=%s;AUTO_ENABLED=%s;HMIN=%g;HMAX=%g;SCHEDULE=%s;"
        "WATER_DURATION_SEC=%d;CURRENT_HUMIDITY=%s;SENSOR_DATA_VALID=%s;"
        "RUN_ID=%s;WATERED_TOTAL_SEC=%ld",
        device_state_get_power() ? "ON" : "OFF",
        g_irr.pump_on ? "ON" : "OFF",
        g_irr.config.auto_enabled ? "ON" : "OFF",
        g_irr.config.hmin,
        g_irr.config.hmax,
        schedule,
        g_irr.config.water_duration_sec,
        humidity,
        snapshot_is_fresh(&g_irr.sample, now) ? "YES" : "NO",
        device_state_run_id(), g_irr.watered_total_sec
    );
    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

// Hàm này được gọi mỗi 1 giây từ device_logic_update()
int irrigation_update(void) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&irr_mutex);

    // Bom bat bang bat ky cach nao deu tu tat sau WATER_DURATION_SEC (file 031 muc 5.6).
    // Nguong khong duoc xet lai o day: moi mau chi xet mot lan trong apply_snapshot,
    // neu khong mot mau do am thap se bat lai bom ngay sau khi timer tat.
    if (g_irr.pump_on && now - g_irr.pump_start_time >= g_irr.config.water_duration_sec) {
        stop_pump("TIMER", "DURATION_ELAPSED");
    }

    // Mau het han: dung bom dang chay do tu dong hoac lich (file 031 muc 10.3).
    // Bom bat bang tay khong phu thuoc mau nen giu nguyen.
    if (g_irr.pump_on &&
        (g_irr.pump_source == PUMP_SRC_AUTO || g_irr.pump_source == PUMP_SRC_SCHEDULE) &&
        !snapshot_is_fresh(&g_irr.sample, now)) {
        stop_pump("AUTO", "SAMPLE_EXPIRED");
    }

    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

// Tuoi theo lich, goi moi giay tu automatic_controller voi gio dia phuong.
// Moi moc chi xu ly mot lan trong ngay. Den moc: can nguon bat,
// AUTO_ENABLED=ON, het override, mau con han va do am <= HMAX
// (file 031 muc 5.5, 5.6). Bom dang chay thi khong mo them chu ky (file 00 muc 4.5).
int irrigation_run_schedule(const struct tm *local) {
    if (!local) return -1;
    time_t now = logic_mono_now();
    int today = (local->tm_year + 1900) * 1000 + local->tm_yday + 1;

    pthread_mutex_lock(&irr_mutex);
    for (int i = 0; i < g_irr.config.schedule_count; i++) {
        const IrrigationTime *slot = &g_irr.config.schedules[i];
        if (slot->hour != local->tm_hour || slot->minute != local->tm_min) continue;
        if (g_irr.schedule_last_day[i] == today) continue;
        g_irr.schedule_last_day[i] = today;

        if (!auto_allowed()) continue;
        if (!g_irr.sensor_data_valid || !snapshot_is_fresh(&g_irr.sample, now)) {
            log_dev("SCHEDULE", "SKIP", "NO_FRESH_SAMPLE");
        } else if (g_irr.current_humidity > g_irr.config.hmax) {
            log_dev("SCHEDULE", "SKIP", "HUMIDITY_ABOVE_HMAX");
        } else if (g_irr.pump_on) {
            log_dev("SCHEDULE", "SKIP", "PUMP_ALREADY_ON");
        } else {
            start_watering(PUMP_SRC_SCHEDULE, now, "SCHEDULED");
        }
    }
    pthread_mutex_unlock(&irr_mutex);
    return 0;
}

// Tham so can luu de giu sau khi chay lai (file 031 muc 13), dang "KEY=VALUE\n"
int irrigation_export_params(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    pthread_mutex_lock(&irr_mutex);
    char schedule[MAX_SCHEDULES * 6 + 1];
    format_schedule_list(schedule, sizeof(schedule));
    int n = snprintf(buffer, capacity,
        "HUMIDITY_RANGE=%.15g,%.15g\nSCHEDULE=%s\nWATER_DURATION_SEC=%d\nAUTO_ENABLED=%s\n",
        g_irr.config.hmin, g_irr.config.hmax, schedule,
        g_irr.config.water_duration_sec, g_irr.config.auto_enabled ? "ON" : "OFF");
    pthread_mutex_unlock(&irr_mutex);
    return (n < 0 || (size_t)n >= capacity) ? -1 : 0;
}
