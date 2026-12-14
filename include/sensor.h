#ifndef SENSOR_H
#define SENSOR_H

#include <stddef.h>
#include <time.h>
#include "protocol.h"
#include "sensor_snapshot.h"

// Snapshot moi nhat cua Sensor (file 00 muc 3.7, file 031 muc 4)
typedef struct {
    int power_on;
    double humidity;
    double nitrogen;
    double phosphorus;
    double potassium;
    int sample_interval_min;
    time_t last_update;            // Gio he thong luc lay mau (Unix UTC)
    time_t sample_mono;            // Dong ho monotonic luc lay mau
    char sample_id[SAMPLE_ID_LEN]; // boot_id.sequence
    int valid;                     // Da co mau chua
} SensorData;

// Khoi tao: nguon tat, chua co mau. Mau dau lay ngay khi bat nguon.
int sensor_init(int sample_interval_min);
// Tat: dung lay mau, INFO tra '-'. Bat lai: lay mau moi ngay.
int sensor_set_power(int enabled);
int sensor_get_data(SensorData *out_data);
int sensor_set_interval(int interval_min);
// Chuoi INFO "POWER=..;SENSOR_DATA_VALID=..;HUMIDITY=..;..;SAMPLE_AGE_SEC=.."
int sensor_get_info(char *buffer, size_t capacity);
int sensor_update(void); // Hàm này được gọi mỗi 1 giây

#endif // SENSOR_H
