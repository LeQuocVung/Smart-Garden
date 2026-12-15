#include "sensor.h"
#include "logger.h"
<<<<<<< HEAD
#include "logic_clock.h"
#include "device_state.h"
#include <math.h>
=======
>>>>>>> origin/Hoang1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
<<<<<<< HEAD
#include <unistd.h>

#define BOOT_ID_HEX_LEN 16

static SensorData g_sensor;
static pthread_mutex_t sensor_mutex = PTHREAD_MUTEX_INITIALIZER;

// ID lan chay: tao mot lan cho moi tien trinh, de SAMPLE_ID khong trung
// sau khi Sensor khoi dong lai (file 00 muc 3.7)
static char g_boot_id[BOOT_ID_HEX_LEN + 1];
static unsigned long g_sequence = 0;
static unsigned int g_rand_seed = 1;

// Mau tiep theo lay dung gia tri da dat (gia tri khoi dong hoac dat tay khi test)
static int g_exact_next = 1;
// Fixture do am cho demo (file 031 muc 21): cac mau lan luot lay tung gia tri,
// het danh sach thi giu gia tri cuoi; khi co fixture thi khong sinh ngau nhien.
static double g_fixture[SENSOR_MAX_FIXTURE];
static int g_fixture_count = 0;
static int g_fixture_pos = 0;

static void ensure_boot_id(void) {
    if (g_boot_id[0] != '\0') return;
    unsigned long long value = 0;
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(&value, sizeof(value), 1, f) != 1) {
        value = ((unsigned long long)time(NULL) << 20) ^ (unsigned long long)getpid();
    }
    if (f) fclose(f);
    if (value == 0) value = 1;
    snprintf(g_boot_id, sizeof(g_boot_id), "%016llx", value);
    g_rand_seed = (unsigned int)(value ^ (value >> 32));
}

// So thuc ngau nhien trong [min, max]; du lieu mo phong, khong dung cho bao mat
static double random_double(double min, double max) {
    double scale = rand_r(&g_rand_seed) / (double)RAND_MAX;
    return min + scale * (max - min);
}

=======

static SensorData g_sensor;
static pthread_mutex_t sensor_mutex = PTHREAD_MUTEX_INITIALIZER;
static time_t g_last_sample_time = 0;

// Sinh số thực ngẫu nhiên trong khoảng [min, max]
static double random_double(double min, double max) {
    double scale = rand() / (double)RAND_MAX;
    return min + scale * (max - min);
}

// Giới hạn giá trị
>>>>>>> origin/Hoang1
static double clamp(double val, double min, double max) {
    if (val < min) return min;
    if (val > max) return max;
    return val;
}

<<<<<<< HEAD
static double round1(double val) {
    return round(val * 10.0) / 10.0;
}

// Lay mot mau; goi khi dang giu sensor_mutex
static void take_sample(time_t now_mono) {
    if (g_fixture_count > 0) {
        g_sensor.humidity = g_fixture[g_fixture_pos];
        if (g_fixture_pos < g_fixture_count - 1) g_fixture_pos++;
    } else if (g_sensor.valid && !g_exact_next) {
        // Bien dong nhe quanh gia tri cu (file 031 muc 4.3)
        g_sensor.humidity   = g_sensor.humidity + random_double(-2.0, 2.0);
        g_sensor.nitrogen   = g_sensor.nitrogen + random_double(-1.0, 1.0);
        g_sensor.phosphorus = g_sensor.phosphorus + random_double(-1.0, 1.0);
        g_sensor.potassium  = g_sensor.potassium + random_double(-1.0, 1.0);
    }
    g_sensor.humidity   = round1(clamp(g_sensor.humidity, HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT));
    g_sensor.nitrogen   = round1(clamp(g_sensor.nitrogen, NPK_MIN_MG_KG, NPK_MAX_MG_KG));
    g_sensor.phosphorus = round1(clamp(g_sensor.phosphorus, NPK_MIN_MG_KG, NPK_MAX_MG_KG));
    g_sensor.potassium  = round1(clamp(g_sensor.potassium, NPK_MIN_MG_KG, NPK_MAX_MG_KG));

    g_exact_next = 0;
    g_sequence++;
    snprintf(g_sensor.sample_id, sizeof(g_sensor.sample_id), "%s.%lu", g_boot_id, g_sequence);
    g_sensor.last_update = logic_wall_now();
    g_sensor.sample_mono = now_mono;
    g_sensor.valid = 1;

    char log_msg[160];
    snprintf(log_msg, sizeof(log_msg), "%s H=%g N=%g P=%g K=%g", g_sensor.sample_id,
             g_sensor.humidity, g_sensor.nitrogen, g_sensor.phosphorus, g_sensor.potassium);
    log_dev("SCHEDULER", "NEW_SAMPLE", log_msg);
}

int sensor_init(int sample_interval_min) {
    pthread_mutex_lock(&sensor_mutex);
    ensure_boot_id();
    memset(&g_sensor, 0, sizeof(g_sensor));
    g_exact_next = 1;
    g_fixture_count = 0;
    g_fixture_pos = 0;

    // Gia tri ban dau cua mau dau tien
=======
int sensor_init(int sample_interval_min) {
    pthread_mutex_lock(&sensor_mutex);
    
>>>>>>> origin/Hoang1
    g_sensor.humidity = 45.0;
    g_sensor.nitrogen = 30.0;
    g_sensor.phosphorus = 20.0;
    g_sensor.potassium = 25.0;
<<<<<<< HEAD

=======
    
>>>>>>> origin/Hoang1
    if (sample_interval_min < MIN_SAMPLE_INTERVAL_MIN || sample_interval_min > MAX_SAMPLE_INTERVAL_MIN) {
        g_sensor.sample_interval_min = DEFAULT_SAMPLE_INTERVAL_MIN;
    } else {
        g_sensor.sample_interval_min = sample_interval_min;
    }
<<<<<<< HEAD

    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

int sensor_set_power(int enabled) {
    if (enabled != 0 && enabled != 1) return -1;
    time_t now = logic_mono_now();
    pthread_mutex_lock(&sensor_mutex);
    // Trang thai nguon nam o device_state; ham nay chi xu ly lay mau khi doi nguon
    if (enabled) {
        take_sample(now); // Bat lai: lay mau moi ngay
    } else {
        log_dev("COMMAND", "SAMPLING", "STOPPED_POWER_OFF");
    }
=======
    
    g_sensor.last_update = time(NULL);
    g_sensor.valid = 1;
    g_last_sample_time = time(NULL);
    
>>>>>>> origin/Hoang1
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

int sensor_get_data(SensorData *out_data) {
    if (!out_data) return -1;
<<<<<<< HEAD
    pthread_mutex_lock(&sensor_mutex);
    memcpy(out_data, &g_sensor, sizeof(SensorData));
    pthread_mutex_unlock(&sensor_mutex);
=======
    
    pthread_mutex_lock(&sensor_mutex);
    memcpy(out_data, &g_sensor, sizeof(SensorData));
    pthread_mutex_unlock(&sensor_mutex);
    
>>>>>>> origin/Hoang1
    return 0;
}

int sensor_set_interval(int interval_min) {
    if (interval_min < MIN_SAMPLE_INTERVAL_MIN || interval_min > MAX_SAMPLE_INTERVAL_MIN) {
<<<<<<< HEAD
        return -1;
    }
    pthread_mutex_lock(&sensor_mutex);
    g_sensor.sample_interval_min = interval_min;
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

static int value_ok(double v, double lo, double hi) {
    return isfinite(v) && v >= lo && v <= hi;
}

int sensor_set_simulated_value(const SensorData *data) {
    if (!data ||
        !value_ok(data->humidity, HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT) ||
        !value_ok(data->nitrogen, NPK_MIN_MG_KG, NPK_MAX_MG_KG) ||
        !value_ok(data->phosphorus, NPK_MIN_MG_KG, NPK_MAX_MG_KG) ||
        !value_ok(data->potassium, NPK_MIN_MG_KG, NPK_MAX_MG_KG)) {
        return -1;
    }
    pthread_mutex_lock(&sensor_mutex);
    g_sensor.humidity = data->humidity;
    g_sensor.nitrogen = data->nitrogen;
    g_sensor.phosphorus = data->phosphorus;
    g_sensor.potassium = data->potassium;
    g_exact_next = 1;
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

int sensor_set_fixture_humidity(const double *values, int count) {
    if (count < 0 || count > SENSOR_MAX_FIXTURE || (count > 0 && !values)) return -1;
    for (int i = 0; i < count; i++) {
        if (!value_ok(values[i], HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT)) return -1;
    }
    pthread_mutex_lock(&sensor_mutex);
    for (int i = 0; i < count; i++) g_fixture[i] = values[i];
    g_fixture_count = count;
    g_fixture_pos = 0;
    pthread_mutex_unlock(&sensor_mutex);
    log_dev("SIMULATION", "FIXTURE_HUMIDITY", count > 0 ? "ON" : "OFF");
    return 0;
}

int sensor_get_info(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    time_t now = logic_mono_now();
    pthread_mutex_lock(&sensor_mutex);
    if (device_state_get_power() && g_sensor.valid) {
        long age = (long)(now - g_sensor.sample_mono);
        if (age < 0) age = 0;
        snprintf(buffer, capacity,
            "POWER=ON;SENSOR_DATA_VALID=%s;HUMIDITY=%g;N=%g;P=%g;K=%g;"
            "SAMPLE_INTERVAL_MIN=%d;LAST_UPDATE=%ld;SAMPLE_ID=%s;SAMPLE_AGE_SEC=%ld",
            age < SENSOR_FRESH_SEC ? "YES" : "NO",
            g_sensor.humidity, g_sensor.nitrogen, g_sensor.phosphorus, g_sensor.potassium,
            g_sensor.sample_interval_min, (long)g_sensor.last_update,
            g_sensor.sample_id, age);
    } else {
        // Sensor tat: dung lay mau, cac truong mau la '-' (file 00 muc 3.7)
        snprintf(buffer, capacity,
            "POWER=%s;SENSOR_DATA_VALID=NO;HUMIDITY=-;N=-;P=-;K=-;"
            "SAMPLE_INTERVAL_MIN=%d;LAST_UPDATE=-;SAMPLE_ID=-;SAMPLE_AGE_SEC=-",
            device_state_get_power() ? "ON" : "OFF", g_sensor.sample_interval_min);
    }
    pthread_mutex_unlock(&sensor_mutex);
=======
        return -1; 
    }
    
    pthread_mutex_lock(&sensor_mutex);
    g_sensor.sample_interval_min = interval_min;
    pthread_mutex_unlock(&sensor_mutex);
    
>>>>>>> origin/Hoang1
    return 0;
}

int sensor_update(void) {
<<<<<<< HEAD
    time_t now = logic_mono_now();
    pthread_mutex_lock(&sensor_mutex);
    // Chi lay mau khi bat nguon va den chu ky (do bang dong ho monotonic)
    if (device_state_get_power() && g_sensor.valid &&
        now - g_sensor.sample_mono >= (time_t)g_sensor.sample_interval_min * 60) {
        take_sample(now);
    }
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

// Tham so can luu de giu sau khi chay lai (file 031 muc 13), dang "KEY=VALUE\n"
int sensor_export_params(char *buffer, size_t capacity) {
    if (!buffer || capacity == 0) return -1;
    pthread_mutex_lock(&sensor_mutex);
    int n = snprintf(buffer, capacity, "SAMPLE_INTERVAL_MIN=%d\n", g_sensor.sample_interval_min);
    pthread_mutex_unlock(&sensor_mutex);
    return (n < 0 || (size_t)n >= capacity) ? -1 : 0;
}
=======
    time_t now = time(NULL);
    
    pthread_mutex_lock(&sensor_mutex);
    
    // Kiểm tra xem đã đến chu kỳ lấy mẫu mới chưa
    if (now - g_last_sample_time >= (g_sensor.sample_interval_min * 60)) {
        
        // Biến động nhẹ quanh giá trị cũ
        g_sensor.humidity = clamp(g_sensor.humidity + random_double(-2.0, 2.0), 0.0, 100.0);
        g_sensor.nitrogen = clamp(g_sensor.nitrogen + random_double(-1.0, 1.0), 0.0, 1000.0);
        g_sensor.phosphorus = clamp(g_sensor.phosphorus + random_double(-1.0, 1.0), 0.0, 1000.0);
        g_sensor.potassium = clamp(g_sensor.potassium + random_double(-1.0, 1.0), 0.0, 1000.0);
        
        g_sensor.last_update = now;
        g_last_sample_time = now;
        
        char log_msg[128];
        snprintf(log_msg, sizeof(log_msg), "H=%.1f N=%.1f P=%.1f K=%.1f", 
                 g_sensor.humidity, g_sensor.nitrogen, g_sensor.phosphorus, g_sensor.potassium);
        log_event("SENSOR", "SCHEDULER", "NEW_SAMPLE", log_msg);
    }
    
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}
>>>>>>> origin/Hoang1
