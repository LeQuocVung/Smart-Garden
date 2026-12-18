#ifndef SENSOR_H
#define SENSOR_H

#include <stddef.h>
#include <time.h>
#include "protocol.h"
#include "sensor_snapshot.h"

// Snapshot moi nhat cua Sensor (file 00 muc 3.7, file 031 muc 4)
typedef struct {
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

// Key chi doc tu file khoi dong cua Sensor (file 031 muc 4.5), khong nhan qua SET_PARAM
#define SENSOR_KEY_HUMIDITY         "HUMIDITY"
#define SENSOR_KEY_N                "N"
#define SENSOR_KEY_P                "P"
#define SENSOR_KEY_K                "K"
#define SENSOR_KEY_FIXTURE_HUMIDITY "FIXTURE_HUMIDITY"
#define SENSOR_KEY_FIXTURE_N        "FIXTURE_N"
#define SENSOR_KEY_FIXTURE_P        "FIXTURE_P"
#define SENSOR_KEY_FIXTURE_K        "FIXTURE_K"
#define SENSOR_MAX_FIXTURE          10

// Khoi tao: nguon tat, chua co mau. Mau dau lay ngay khi bat nguon.
int sensor_init(int sample_interval_min);
// Goi khi nguon doi (device_state giu trang thai). Tat: dung lay mau, INFO
// tra '-'. Bat: lay mau moi ngay.
int sensor_set_power(int enabled);
int sensor_get_data(SensorData *out_data);
int sensor_set_interval(int interval_min);
// Dat gia tri cho mau tiep theo (che do mo phong/kiem thu). 0 neu hop le.
int sensor_set_simulated_value(const SensorData *data);
// Kenh cua fixture demo: moi kenh mot danh sach gia tri rieng
typedef enum { SENSOR_FIXTURE_HUMIDITY, SENSOR_FIXTURE_N, SENSOR_FIXTURE_P, SENSOR_FIXTURE_K,
               SENSOR_FIXTURE_CHANNELS } SensorFixtureChannel;
// Fixture cho demo, vd do am {25, 75} hoac N {15, 30}; count = 0 de tat. 0 neu hop le.
int sensor_set_fixture(SensorFixtureChannel channel, const double *values, int count);
int sensor_set_fixture_humidity(const double *values, int count);
// Chuoi INFO "POWER=..;SENSOR_DATA_VALID=..;HUMIDITY=..;..;SAMPLE_AGE_SEC=.."
int sensor_get_info(char *buffer, size_t capacity);
int sensor_update(void); // Hàm này được gọi mỗi 1 giây
int sensor_export_params(char *buffer, size_t capacity);

#endif // SENSOR_H
