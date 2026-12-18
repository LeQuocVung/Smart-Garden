#ifndef IRRIGATION_H
#define IRRIGATION_H

#include <time.h>
#include "protocol.h"
#include "sensor_snapshot.h"

#define MAX_SCHEDULES 10

// Nguon bat bom
#define PUMP_SRC_NONE     0
#define PUMP_SRC_AUTO     1
#define PUMP_SRC_SCHEDULE 2
#define PUMP_SRC_MANUAL   3

// Key do Nguoi 3 dinh nghia; Nguoi 1 nen bo sung vao protocol.h (file 00 muc 3.7)
#ifndef PARAM_HUMIDITY_RANGE
#define PARAM_HUMIDITY_RANGE "HUMIDITY_RANGE"
#endif

typedef struct {
    int hour;
    int minute;
} IrrigationTime;

typedef struct {
    double hmin;
    double hmax;
    int water_duration_sec;
    IrrigationTime schedules[MAX_SCHEDULES];
    int schedule_count;
    int auto_enabled;
} IrrigationConfig;

typedef struct {
    int pump_on;
    
    double current_humidity;
    int sensor_data_valid;
    
    time_t pump_start_time;      // Thời điểm bật bơm (để đếm ngược thời gian tưới)
    int pump_source;             // PUMP_SRC_*: bom dang chay do dau
    long watered_total_sec;      // Tong so giay bom da chay tu khi khoi dong
    SampleTracker sample;        // Nguon, SAMPLE_ID va han cua mau gan nhat
    int schedule_last_day[MAX_SCHEDULES]; // Ngay (nam*1000+yday) moc lich da chay
    
    IrrigationConfig config;
} IrrigationDevice;

// API cho Server gọi
int irrigation_init(void);
int irrigation_get_info(char *buffer, size_t capacity);
int irrigation_set_param(const char *key, const char *value);
int irrigation_manual_pump(int on);
int irrigation_apply_snapshot(const SensorSnapshot *sample);
int irrigation_update(void); // Hàm gọi mỗi 1 giây
int irrigation_run_schedule(const struct tm *local); // Goi tu automatic_controller
int irrigation_export_params(char *buffer, size_t capacity);
int irrigation_set_power(int enabled);

#endif // IRRIGATION_H