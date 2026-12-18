#ifndef FERTILIZER_H
#define FERTILIZER_H

#include <time.h>
#include "protocol.h"
#include "sensor_snapshot.h"

// Gioi han tren cua C va V de m = C * V nam trong mien mo phong
#define MAX_CONCENTRATION_G_PER_L 1000.0
#define MAX_VOLUME_L 1000.0

typedef struct {
    double nmin;
    double pmin;
    double kmin;
    double concentration_g_per_l;
    double volume_l;
    int auto_enabled;
} FertilizerConfig;

typedef struct {
    int fertilizing;
    
    double current_n;
    double current_p;
    double current_k;
    int sensor_data_valid;
    
    time_t fertilize_start_time;  // Thời điểm bắt đầu bón
    time_t cooldown_until;        // Thời điểm hết cooldown
    double fertilized_total_g;    // Tong khoi luong phan da bon xong tu khi khoi dong
    
    SampleTracker sample;        // Nguon, SAMPLE_ID va han cua mau gan nhat
    
    FertilizerConfig config;
} FertilizerDevice;

// API cho Server gọi
int fertilizer_init(void);
int fertilizer_get_info(char *buffer, size_t capacity);
int fertilizer_set_param(const char *key, const char *value);
int fertilizer_manual_fertilize(void);
// Ly do chua bon duoc: ghi vao out va tra 1; 0 neu khong vuong gi
int fertilizer_busy_reason(char *out, size_t capacity);
int fertilizer_apply_snapshot(const SensorSnapshot *sample);
int fertilizer_update(void);
int fertilizer_export_params(char *buffer, size_t capacity);
int fertilizer_set_power(int enabled);

#endif // FERTILIZER_H