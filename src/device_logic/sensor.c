#include "sensor.h"
#include "logger.h"
#include "logic_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static SensorData g_sensor;
static pthread_mutex_t sensor_mutex = PTHREAD_MUTEX_INITIALIZER;
static time_t g_last_sample_time = 0;

// Sinh số thực ngẫu nhiên trong khoảng [min, max]
static double random_double(double min, double max) {
    double scale = rand() / (double)RAND_MAX;
    return min + scale * (max - min);
}

// Giới hạn giá trị
static double clamp(double val, double min, double max) {
    if (val < min) return min;
    if (val > max) return max;
    return val;
}

int sensor_init(int sample_interval_min) {
    pthread_mutex_lock(&sensor_mutex);
    
    g_sensor.humidity = 45.0;
    g_sensor.nitrogen = 30.0;
    g_sensor.phosphorus = 20.0;
    g_sensor.potassium = 25.0;
    
    if (sample_interval_min < MIN_SAMPLE_INTERVAL_MIN || sample_interval_min > MAX_SAMPLE_INTERVAL_MIN) {
        g_sensor.sample_interval_min = DEFAULT_SAMPLE_INTERVAL_MIN;
    } else {
        g_sensor.sample_interval_min = sample_interval_min;
    }
    
    g_sensor.last_update = logic_wall_now();
    g_sensor.valid = 1;
    g_last_sample_time = logic_mono_now();
    
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}

int sensor_get_data(SensorData *out_data) {
    if (!out_data) return -1;
    
    pthread_mutex_lock(&sensor_mutex);
    memcpy(out_data, &g_sensor, sizeof(SensorData));
    pthread_mutex_unlock(&sensor_mutex);
    
    return 0;
}

int sensor_set_interval(int interval_min) {
    if (interval_min < MIN_SAMPLE_INTERVAL_MIN || interval_min > MAX_SAMPLE_INTERVAL_MIN) {
        return -1; 
    }
    
    pthread_mutex_lock(&sensor_mutex);
    g_sensor.sample_interval_min = interval_min;
    pthread_mutex_unlock(&sensor_mutex);
    
    return 0;
}

int sensor_update(void) {
    time_t now = logic_mono_now();
    
    pthread_mutex_lock(&sensor_mutex);
    
    // Kiểm tra xem đã đến chu kỳ lấy mẫu mới chưa
    if (now - g_last_sample_time >= (g_sensor.sample_interval_min * 60)) {
        
        // Biến động nhẹ quanh giá trị cũ
        g_sensor.humidity = clamp(g_sensor.humidity + random_double(-2.0, 2.0), 0.0, 100.0);
        g_sensor.nitrogen = clamp(g_sensor.nitrogen + random_double(-1.0, 1.0), 0.0, 1000.0);
        g_sensor.phosphorus = clamp(g_sensor.phosphorus + random_double(-1.0, 1.0), 0.0, 1000.0);
        g_sensor.potassium = clamp(g_sensor.potassium + random_double(-1.0, 1.0), 0.0, 1000.0);
        
        g_sensor.last_update = logic_wall_now();
        g_last_sample_time = now;
        
        char log_msg[128];
        snprintf(log_msg, sizeof(log_msg), "H=%.1f N=%.1f P=%.1f K=%.1f", 
                 g_sensor.humidity, g_sensor.nitrogen, g_sensor.phosphorus, g_sensor.potassium);
        log_event("SENSOR", "SCHEDULER", "NEW_SAMPLE", log_msg);
    }
    
    pthread_mutex_unlock(&sensor_mutex);
    return 0;
}