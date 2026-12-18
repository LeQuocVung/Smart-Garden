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
#define SENSOR_MAX_FIXTURE          10
// Mo hinh dat (chi doc tu file khoi dong): tuoi va bon lam doi do am, N, P, K
#define SENSOR_KEY_WATER_GAIN      "WATER_GAIN_PCT_PER_SEC" // Do am tang moi giay bom chay (%)
#define SENSOR_KEY_SOIL_MASS       "SOIL_MASS_KG"           // Khoi luong dat cam bien do (kg)
#define SENSOR_KEY_NPK_PCT         "FERTILIZER_NPK_PCT"     // Ti le N, P, K trong phan (%)
#define SENSOR_DEFAULT_WATER_GAIN  5.0
#define SENSOR_DEFAULT_SOIL_MASS   100.0
#define SENSOR_DEFAULT_NPK_PCT     20.0
#define SENSOR_MAX_EFFECT_SOURCES  8

typedef enum { SENSOR_EFFECT_WATER, SENSOR_EFFECT_FERTILIZER } SensorEffect;

// Khoi tao: nguon tat, chua co mau. Mau dau lay ngay khi bat nguon.
int sensor_init(int sample_interval_min);
// Goi khi nguon doi (device_state giu trang thai). Tat: dung lay mau, INFO
// tra '-'. Bat: lay mau moi ngay.
int sensor_set_power(int enabled);
int sensor_get_data(SensorData *out_data);
int sensor_set_interval(int interval_min);
// Dat gia tri cho mau tiep theo (che do mo phong/kiem thu). 0 neu hop le.
int sensor_set_simulated_value(const SensorData *data);
// Fixture do am cho demo, vd {25, 75}; count = 0 de tat. 0 neu hop le.
int sensor_set_fixture_humidity(const double *values, int count);
// Dat tham so mo hinh dat (key SENSOR_KEY_WATER_GAIN/SOIL_MASS/NPK_PCT). 0 neu hop le.
int sensor_set_model(const char *key, double value);
// Tong luong ma thiet bi device_id (lan chay run_id) da tuoi (giay) hoac bon (gam).
// Sensor chi cong phan tang them so voi lan bao truoc cua cung thiet bi, cung lan chay:
//   do am: dH = so giay tang them x WATER_GAIN_PCT_PER_SEC
//   N, P, K: dX = so gam tang them x FERTILIZER_NPK_PCT/100 x 1000 / SOIL_MASS_KG (mg/kg)
// Mau tiep theo se lay gia tri moi. 0 neu hop le.
int sensor_apply_effect(SensorEffect effect, const char *device_id, const char *run_id, double total);
// Chuoi INFO "POWER=..;SENSOR_DATA_VALID=..;HUMIDITY=..;..;SAMPLE_AGE_SEC=.."
int sensor_get_info(char *buffer, size_t capacity);
int sensor_update(void); // Hàm này được gọi mỗi 1 giây
int sensor_export_params(char *buffer, size_t capacity);

#endif // SENSOR_H
