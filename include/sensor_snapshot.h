#ifndef SENSOR_SNAPSHOT_H
#define SENSOR_SNAPSHOT_H

#include <time.h>
<<<<<<< HEAD
#include "protocol.h" // De dung MAX_DEVICE_ID_LEN

#define SAMPLE_ID_LEN 54

typedef struct {
    char source_id[MAX_DEVICE_ID_LEN];
    char sample_id[SAMPLE_ID_LEN];
=======
#include "protocol.h" // Để dùng MAX_DEVICE_ID_LEN

typedef struct {
    char source_id[MAX_DEVICE_ID_LEN];
    char sample_id[54];
>>>>>>> origin/Hoang1
    double humidity;
    double nitrogen;
    double phosphorus;
    double potassium;
    time_t timestamp;
    unsigned int age_sec;
    int valid;
} SensorSnapshot;

<<<<<<< HEAD
// Mien gia tri dung chung (file 00 muc 3.7): do am %, N/P/K mg/kg
#define HUMIDITY_MIN_PCT 0.0
#define HUMIDITY_MAX_PCT 100.0
#define NPK_MIN_MG_KG 0.0
#define NPK_MAX_MG_KG 1000.0

// Key do Nguoi 3 dinh nghia; Nguoi 1 nen bo sung vao protocol.h (file 00 muc 3.8)
#ifndef PARAM_SENSOR_SAMPLE
#define PARAM_SENSOR_SAMPLE "SENSOR_SAMPLE"
#endif
#ifndef PARAM_SENSOR_SOURCE_ID
#define PARAM_SENSOR_SOURCE_ID "SENSOR_SOURCE_ID"
#endif

/*
 * Kiem tra mau tai thiet bi nhan (Irrigation, Fertilizer), file 00 muc 3.8
 * va file 031 muc 10:
 * - nguon phai trung SENSOR_SOURCE_ID trong cau hinh khoi dong;
 * - SAMPLE_ID dang boot_id.sequence (boot_id hex, sequence nguyen duong);
 * - tuoi mau duoi SENSOR_FRESH_SEC, han cuc bo = thoi gian con lai khi nhan;
 * - gia tri huu han va nam trong mien;
 * - mau lap (cung boot_id, sequence <= mau da nhan) duoc ACK nhung khong
 *   gia han va khong kich hoat lai.
 */
typedef struct {
    char source_id[MAX_DEVICE_ID_LEN]; // SENSOR_SOURCE_ID, rong = chua cau hinh
    int has_sample;
    char boot_id[SAMPLE_ID_LEN];
    unsigned long sequence;
    char sample_id[SAMPLE_ID_LEN];
    time_t expires_at;                 // Theo dong ho monotonic
} SampleTracker;

#define SNAPSHOT_NEED_HUMIDITY 1
#define SNAPSHOT_NEED_NPK      2

#define SNAPSHOT_NEW        1  // Mau moi hop le: cap nhat va danh gia mot lan
#define SNAPSHOT_DUPLICATE  0  // Mau da nhan: ACK, khong lam gi them

void snapshot_tracker_init(SampleTracker *tracker);

// Dat SENSOR_SOURCE_ID; 0 neu hop le, -1 neu sai
int snapshot_set_source(SampleTracker *tracker, const char *source_id);

// Tra SNAPSHOT_NEW, SNAPSHOT_DUPLICATE, -1 (mau sai) hoac -4 (chua cau hinh nguon)
int snapshot_accept(SampleTracker *tracker, const SensorSnapshot *sample,
                    int need, time_t now_mono);

// Mau gan nhat con han khong
int snapshot_is_fresh(const SampleTracker *tracker, time_t now_mono);

// Tach "boot_id.sequence"; 0 neu dung dinh dang
int snapshot_parse_sample_id(const char *sample_id, char *boot_id, size_t boot_cap,
                             unsigned long *sequence);

#endif // SENSOR_SNAPSHOT_H
=======
#endif // SENSOR_SNAPSHOT_H
>>>>>>> origin/Hoang1
