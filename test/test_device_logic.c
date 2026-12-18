// Test tu dong cho Device Logic (Nguoi 3). Chay: make test
// Dung dong ho gia (test/fake_clock.c) de chay nhanh hang tram giay.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "device_logic.h"
#include "fake_clock.h"
#include "device_state.h"
#include "automatic_controller.h"
#include "sensor.h"

static void write_file(const char *path, const char *text);

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond) do { \
    g_checks++; \
    if (!(cond)) { \
        g_failures++; \
        printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

// 2026-12-15 05:59:00 UTC; test dat TZ=UTC nen gio cuc bo = UTC
#define WALL_0559 ((time_t)1797314340)

static char g_info[2048];

// Lay gia tri cua key trong chuoi INFO "K=V;K=V"
static const char *info_get(const char *key) {
    static char value[256];
    char buf[2048];
    if (device_logic_get_info(buf, sizeof(buf)) != 0) return NULL;
    snprintf(g_info, sizeof(g_info), "%s", buf);
    size_t key_len = strlen(key);
    char *save = NULL;
    for (char *tok = strtok_r(buf, ";", &save); tok; tok = strtok_r(NULL, ";", &save)) {
        if (strncmp(tok, key, key_len) == 0 && tok[key_len] == '=') {
            snprintf(value, sizeof(value), "%s", tok + key_len + 1);
            return value;
        }
    }
    return NULL;
}

static int info_is(const char *key, const char *expected) {
    const char *v = info_get(key);
    if (!v || strcmp(v, expected) != 0) {
        printf("  INFO %s=%s (mong doi %s) | %s\n", key, v ? v : "(khong co)", expected, g_info);
        return 0;
    }
    return 1;
}

static void tick(int seconds) {
    for (int i = 0; i < seconds; i++) {
        fake_clock_advance(1);
        device_logic_update();
    }
}

// Khoi dong lai thiet bi, giu file settings.conf (test_runtime/<id>.conf)
static void restart_device(const char *id, DeviceType type, const char *startup_path) {
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "%s", id);
    snprintf(cfg.device_name, sizeof(cfg.device_name), "Test %s", id);
    cfg.type = type;
    if (startup_path) snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", startup_path);
    snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "test_runtime/%s.conf", id);
    fake_clock_set(1000, WALL_0559);
    device_logic_init(&cfg);
    if (type == DEVICE_IRRIGATION || type == DEVICE_FERTILIZER) {
        device_logic_set_startup_param("SENSOR_SOURCE_ID", "DEV-S01");
    }
}

// Thiet bi moi: xoa settings.conf cu roi khoi dong
static void start_device(const char *id, DeviceType type) {
    char path[96];
    snprintf(path, sizeof(path), "test_runtime/%s.conf", id);
    remove(path);
    restart_device(id, type, NULL);
}

static SensorSnapshot make_sample(const char *sample_id, unsigned age,
                                  double h, double n, double p, double k) {
    SensorSnapshot s;
    memset(&s, 0, sizeof(s));
    snprintf(s.source_id, sizeof(s.source_id), "DEV-S01");
    snprintf(s.sample_id, sizeof(s.sample_id), "%s", sample_id);
    s.humidity = h;
    s.nitrogen = n;
    s.phosphorus = p;
    s.potassium = k;
    s.age_sec = age;
    s.timestamp = 0;
    s.valid = 1;
    return s;
}

// ---------------------------------------------------------------- Irrigation

static void test_irrigation_manual_and_timer(void) {
    printf("irrigation: manual, timer, power off\n");
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_manual("PUMP_ON", "-") == -4); // dang tat nguon
    device_logic_set_power(1);
    CHECK(device_logic_set_param("WATER_DURATION_SEC", "10") == 0);
    CHECK(device_logic_manual("PUMP_ON", "-") == 0);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(9);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(1);
    CHECK(info_is("PUMP_STATE", "OFF")); // tu tat sau WATER_DURATION_SEC
    CHECK(info_is("WATERED_TOTAL_SEC", "10"));
    CHECK(info_get("RUN_ID") && strlen(info_get("RUN_ID")) == 16);
    CHECK(device_logic_manual("PUMP_ON", "-") == 0);
    tick(3);
    CHECK(device_logic_manual("PUMP_ON", "-") == 0);   // bat lai: cong 3 giay da tuoi
    tick(2);
    device_logic_set_power(0);
    CHECK(info_is("PUMP_STATE", "OFF"));
    CHECK(info_is("WATERED_TOTAL_SEC", "15"));        // 10 + 3 + 2
    CHECK(device_logic_manual("BAD_ACTION", "-") != 0);
}

static void test_irrigation_duplicate_sample(void) {
    printf("irrigation: mau lap duoc ACK\n");
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    SensorSnapshot s = make_sample("a1b2.1", 2, 45, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == 0);
    CHECK(device_logic_apply_snapshot(&s) == 0);
    CHECK(info_get("CURRENT_HUMIDITY") != NULL && atof(info_get("CURRENT_HUMIDITY")) == 45.0);
}

// ---------------------------------------------------------------- Fertilizer

static void test_fertilizer_manual_cycle(void) {
    printf("fertilizer: manual cycle va cooldown\n");
    start_device("DEV-F01", DEVICE_FERTILIZER);
    device_logic_set_power(1);
    CHECK(device_logic_manual("FERTILIZE", "-") == 0);
    CHECK(info_is("FERTILIZING", "YES"));
    CHECK(device_logic_manual("FERTILIZE", "-") == -4); // dang bon
    CHECK(info_is("FERTILIZED_TOTAL_G", "0"));
    tick(5);
    CHECK(info_is("FERTILIZING", "NO"));
    CHECK(info_is("FERTILIZED_TOTAL_G", "12.5"));     // m = C x V = 2.5 x 5
    CHECK(device_logic_manual("FERTILIZE", "-") == -4); // dang nghi 60s
    tick(60);
    CHECK(device_logic_manual("FERTILIZE", "-") == 0);
    device_logic_set_power(0);
    CHECK(info_is("FERTILIZING", "NO"));
    CHECK(info_is("FERTILIZED_TOTAL_G", "12.5"));     // chu ky bi ngat khong tinh
}

// ---------------------------------------------------------------- Sensor: tuoi va bon

static void test_soil_effects(void) {
    printf("sensor: tuoi va bon cap nhat do am, N, P, K theo cong thuc\n");
    const char *path = "test_soil.conf";
    write_file(path, "HUMIDITY=25\nN=15\nP=10\nK=20\n"
                     "WATER_GAIN_PCT_PER_SEC=5\nSOIL_MASS_KG=100\nFERTILIZER_NPK_PCT=20\n");
    remove("test_runtime/DEV-S01.conf");
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "DEV-S01");
    cfg.type = DEVICE_SENSOR;
    snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", path);
    snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "test_runtime/DEV-S01.conf");
    fake_clock_set(1000, WALL_0559);
    CHECK(device_logic_init(&cfg) == DL_OK);
    device_logic_set_power(1);
    CHECK(info_is("HUMIDITY", "25") && info_is("N", "15"));

    SensorData d;
    // Do am: 10 giay x 5 %/giay = +50
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,10") == DL_OK);
    CHECK(sensor_get_data(&d) == 0 && d.humidity == 75);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,10") == DL_OK); // bao lai: khong cong
    CHECK(sensor_get_data(&d) == 0 && d.humidity == 75);
    // N, P, K: 12.5 g x 20% x 1000 / 100 kg = +25 mg/kg
    CHECK(device_logic_set_param("FERTILIZER_APPLIED", "DEV-F01,00cd,12.5") == DL_OK);
    CHECK(sensor_get_data(&d) == 0 && d.nitrogen == 40 && d.phosphorus == 35 && d.potassium == 45);
    CHECK(device_logic_set_param("FERTILIZER_APPLIED", "DEV-F01,00cd,25") == DL_OK); // them 12.5 g
    CHECK(sensor_get_data(&d) == 0 && d.nitrogen == 65);
    CHECK(device_logic_set_param("FERTILIZER_APPLIED", "DEV-F01,00cd,20") == DL_ERR_INVALID_ARG); // tong giam
    CHECK(device_logic_set_param("FERTILIZER_APPLIED", "DEV-F01,99ee,12.5") == DL_OK); // may bon chay lai
    CHECK(sensor_get_data(&d) == 0 && d.nitrogen == 90);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,30") == DL_OK); // +100, chan o 100
    CHECK(sensor_get_data(&d) == 0 && d.humidity == 100);

    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV I01,00ab,1") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,xyz,1") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,-1") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,1,2") == DL_ERR_INVALID_ARG);

    // Mau tiep theo lay gia tri moi (dao dong +-1 quanh N=90)
    tick(300);
    CHECK(info_get("N") && atof(info_get("N")) >= 89 && atof(info_get("N")) <= 91);

    // Tham so mo hinh chi doc tu file khoi dong
    CHECK(device_logic_set_param("SOIL_MASS_KG", "50") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_startup_param("SOIL_MASS_KG", "0") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("FERTILIZER_NPK_PCT", "101") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("WATER_GAIN_PCT_PER_SEC", "abc") == DL_ERR_INVALID_ARG);
    remove(path);

    // Chi Sensor nhan luong nuoc / phan
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,1") != DL_OK);
}

// ---------------------------------------------------------------- Light

static void test_light_schedule(void) {
    printf("light: lich, qua nua dem, manual override\n");
    start_device("DEV-L01", DEVICE_LIGHT);
    device_logic_set_power(1);
    CHECK(device_logic_set_param("SCHEDULE", "06:00-07:00") == 0);
    CHECK(device_logic_set_param("SCHEDULE_ENABLED", "ON") == 0);
    tick(1); // 05:59:01
    CHECK(info_is("LIGHT_STATE", "OFF"));
    tick(60); // 06:00:01
    CHECK(info_is("LIGHT_STATE", "ON"));

    CHECK(device_logic_manual("LIGHT_OFF", "-") == 0);
    tick(30);
    CHECK(info_is("LIGHT_STATE", "OFF")); // dang override
    tick(31);
    CHECK(info_is("LIGHT_STATE", "ON"));  // het override, theo lich

    CHECK(device_logic_set_param("SCHEDULE", "22:00-06:30") == 0); // qua nua dem
    tick(1);
    CHECK(info_is("LIGHT_STATE", "ON"));  // 06:02 < 06:30
    tick(30 * 60);
    CHECK(info_is("LIGHT_STATE", "OFF")); // 06:32

    CHECK(device_logic_set_param("SCHEDULE", "25:00-07:00") != 0);
    device_logic_set_power(0);
    CHECK(info_is("LIGHT_STATE", "OFF"));
}

// ---------------------------------------------------------------- Ma ket qua

static void test_return_codes(void) {
    printf("ma ket qua theo file 011 muc 7.4\n");
    SensorSnapshot s = make_sample("a1b2.1", 2, 45, 30, 20, 25);
    char buf[16];

    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_param("HMIN", "30") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_param(NULL, "30") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_power(2) == DL_ERR_INVALID_ARG);
    device_logic_set_power(1);
    CHECK(device_logic_manual("LIGHT_ON", "-") == DL_OK);
    CHECK(device_logic_manual("LIGHT_ON", "abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_manual("PUMP_ON", "-") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_get_info(buf, 0) == DL_ERR_INVALID_ARG);

    start_device("DEV-S01", DEVICE_SENSOR);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_manual("PUMP_ON", "-") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_param("HMIN", "30") == DL_ERR_UNSUPPORTED);

    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_apply_snapshot(NULL) == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("NO_SUCH_KEY", "1") == DL_ERR_UNSUPPORTED);
}

// ---------------------------------------------------------------- Tham so

static void test_param_validation(void) {
    printf("tham so: tu choi gia tri sai\n");
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_set_param("HMIN", "abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "20x") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "-1") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "nan") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "80") == DL_ERR_INVALID_ARG);  // >= HMAX 70
    CHECK(device_logic_set_param("HMAX", "101") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HMIN", "25.5") == DL_OK);
    CHECK(info_is("HMIN", "25.5"));
    CHECK(device_logic_set_param("AUTO_ENABLED", "abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("AUTO_ENABLED", "on") == DL_ERR_INVALID_ARG);
    CHECK(info_is("AUTO_ENABLED", "OFF"));
    CHECK(device_logic_set_param("AUTO_ENABLED", "ON") == DL_OK);
    CHECK(device_logic_set_param("WATER_DURATION_SEC", "0") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("WATER_DURATION_SEC", "1.5") == DL_ERR_INVALID_ARG);

    start_device("DEV-F01", DEVICE_FERTILIZER);
    CHECK(device_logic_set_param("NMIN", "5000") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("NMIN", "-1") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("NMIN", "1000") == DL_OK);
    CHECK(device_logic_set_param("CONCENTRATION_G_PER_L", "inf") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("CONCENTRATION_G_PER_L", "0") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("VOLUME_L", "abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("VOLUME_L", "2") == DL_OK);

    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(device_logic_set_param("POWER_WATT", "60.5") == DL_OK);
    CHECK(info_is("POWER_WATT", "60.5"));
    CHECK(device_logic_set_param("POWER_WATT", "0") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "6:00-7:00") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "06:00-07:00x") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "06:00-06:00") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE_ENABLED", "YES") == DL_ERR_INVALID_ARG);

    start_device("DEV-S01", DEVICE_SENSOR);
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "0") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "11") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "5abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "1") == DL_OK);
}

static void test_humidity_range(void) {
    printf("irrigation: HUMIDITY_RANGE doi ca cap\n");
    start_device("DEV-I01", DEVICE_IRRIGATION);              // 30,70
    CHECK(device_logic_set_param("HMIN", "80") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "80,90") == DL_OK);
    CHECK(info_is("HMIN", "80") && info_is("HMAX", "90"));
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "50,40") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "50,50") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "10") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "10,20,30") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "-1,20") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "10,abc") == DL_ERR_INVALID_ARG);
    CHECK(info_is("HMIN", "80") && info_is("HMAX", "90")); // giu nguyen khi sai
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "0,100") == DL_OK);
}

// ---------------------------------------------------------------- SENSOR_SAMPLE

static void test_sample_validation(void) {
    printf("SENSOR_SAMPLE: nguon, SAMPLE_ID, tuoi, mien gia tri, mau lap\n");
    SensorSnapshot s;

    start_device("DEV-I01", DEVICE_IRRIGATION);
    s = make_sample("a1b2.1", 2, 45, 0, 0, 0);
    s.valid = 0;
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 2, 45, 0, 0, 0);
    snprintf(s.source_id, sizeof(s.source_id), "DEV-S02");          // vuon khac
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("abc", 2, 45, 0, 0, 0);                          // sai SAMPLE_ID
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("xyz.1", 2, 45, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.0", 2, 45, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 700, 45, 0, 0, 0);                     // qua 660s
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 2, 150, 0, 0, 0);                      // do am > 100
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 2, -1, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    CHECK(info_is("CURRENT_HUMIDITY", "-") && info_is("SENSOR_DATA_VALID", "NO")); // chua co mau hop le

    s = make_sample("a1b2.5", 600, 45, 0, 0, 0);                     // con han 60s
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    s = make_sample("a1b2.5", 0, 10, 0, 0, 0);                       // lap: ACK, khong doi
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    s = make_sample("a1b2.4", 0, 10, 0, 0, 0);                       // cu hon: ACK, khong doi
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(atof(info_get("CURRENT_HUMIDITY")) == 45.0);
    s = make_sample("ffff.1", 0, 20, 0, 0, 0);                       // Sensor chay lai
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(atof(info_get("CURRENT_HUMIDITY")) == 20.0);

    // Chua cau hinh SENSOR_SOURCE_ID: khong the kiem tra nguon
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "DEV-I01");
    cfg.type = DEVICE_IRRIGATION;
    device_logic_init(&cfg);
    s = make_sample("a1b2.1", 2, 45, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_STATE);
    CHECK(device_logic_set_startup_param("SENSOR_SOURCE_ID", "DEV|S01") == DL_ERR_INVALID_ARG);

    start_device("DEV-F01", DEVICE_FERTILIZER);
    s = make_sample("a1b2.1", 2, 0, 15, 10, 1500);                   // K > 1000
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 2, 0, 15, NAN, 20);
    CHECK(device_logic_apply_snapshot(&s) == DL_ERR_INVALID_ARG);
    s = make_sample("a1b2.1", 2, 0, 15, 10, 20);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(atof(info_get("CURRENT_K")) == 20.0);
}

// ---------------------------------------------------------------- Tuoi tu dong

static void setup_auto_irrigation(void) {
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("HUMIDITY_RANGE", "30,70");
    device_logic_set_param("WATER_DURATION_SEC", "90");
    device_logic_set_param("AUTO_ENABLED", "ON");
    device_logic_set_param("SCHEDULE", "23:00");      // tach khoi test lich luc 06:00
}

static void test_irrigation_sample_evaluated_once(void) {
    printf("irrigation: moi mau chi xet nguong mot lan\n");
    SensorSnapshot s;

    // Mot mau 25%: tuoi dung 90s roi dung, khong bat lai tu mau cu
    setup_auto_irrigation();
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(89);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(1);
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(300);
    CHECK(info_is("PUMP_STATE", "OFF"));
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);   // gui lai sau mat ACK
    CHECK(info_is("PUMP_STATE", "OFF"));               // khong kich hoat lan hai

    // Kich ban demo file 031 muc 21: 25% -> bom ON, 75% (mau moi) -> bom OFF
    setup_auto_irrigation();
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    tick(60);
    CHECK(info_is("PUMP_STATE", "ON"));
    s = make_sample("a1b2.2", 2, 75, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Giua hai nguong: giu trang thai
    setup_auto_irrigation();
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    s = make_sample("a1b2.2", 2, 50, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("PUMP_STATE", "ON"));
    s = make_sample("a1b2.3", 2, 25, 0, 0, 0);       // bom dang chay: khong mo chu ky moi
    device_logic_apply_snapshot(&s);
    tick(90);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // AUTO_ENABLED=OFF: khong tu tuoi
    setup_auto_irrigation();
    device_logic_set_param("AUTO_ENABLED", "OFF");
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Mau den luc override khong duoc de danh tuoi sau
    setup_auto_irrigation();
    CHECK(device_logic_manual("PUMP_OFF", "-") == DL_OK);
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(120);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Tat nguon: mau thap khong bat bom
    setup_auto_irrigation();
    device_logic_set_power(0);
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("PUMP_STATE", "OFF"));
}

static void test_irrigation_stale_sample_stops_pump(void) {
    printf("irrigation: mau het han dung bom tu dong\n");
    SensorSnapshot s;

    setup_auto_irrigation();
    device_logic_set_param("WATER_DURATION_SEC", "3600");
    s = make_sample("a1b2.1", 600, 25, 0, 0, 0);   // con han 60s
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(59);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(1);
    CHECK(info_is("PUMP_STATE", "OFF"));
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);  // gui lai khong gia han
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Bom bat tay van chay den het thoi luong du mau het han
    setup_auto_irrigation();
    device_logic_set_param("WATER_DURATION_SEC", "3600");
    s = make_sample("a1b2.1", 600, 50, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(device_logic_manual("PUMP_ON", "-") == DL_OK);
    tick(120);
    CHECK(info_is("PUMP_STATE", "ON"));
}

// ---------------------------------------------------------------- Bon tu dong

static void setup_auto_fertilizer(void) {
    start_device("DEV-F01", DEVICE_FERTILIZER);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");   // NMIN 20, PMIN 15, KMIN 25
}

static void test_info_keys(void) {
    printf("INFO: khoa va dinh dang theo file 031\n");
    SensorSnapshot s;

    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(info_is("POWER", "OFF") && info_is("PUMP_STATE", "OFF"));
    CHECK(info_is("HMIN", "30") && info_is("HMAX", "70"));
    CHECK(info_is("SCHEDULE", "06:00,17:30") && info_is("WATER_DURATION_SEC", "10"));
    CHECK(info_is("CURRENT_HUMIDITY", "-") && info_is("SENSOR_DATA_VALID", "NO"));
    CHECK(info_get("SENSOR_VALID") == NULL);
    s = make_sample("a1b2.1", 650, 45.5, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("CURRENT_HUMIDITY", "45.5") && info_is("SENSOR_DATA_VALID", "YES"));
    tick(10);                                            // het han
    CHECK(info_is("CURRENT_HUMIDITY", "45.5") && info_is("SENSOR_DATA_VALID", "NO"));

    start_device("DEV-F01", DEVICE_FERTILIZER);
    CHECK(info_is("FERTILIZING", "NO") && info_is("AUTO_ENABLED", "OFF"));
    CHECK(info_is("NMIN", "20") && info_is("PMIN", "15") && info_is("KMIN", "25"));
    CHECK(info_is("CURRENT_N", "-") && info_is("CURRENT_P", "-") && info_is("CURRENT_K", "-"));
    CHECK(info_is("CONCENTRATION_G_PER_L", "2.5") && info_is("VOLUME_L", "5"));
    CHECK(info_is("FERTILIZER_MASS_G", "12.5"));
    CHECK(info_get("MASS_G") == NULL);
    s = make_sample("a1b2.1", 2, 0, 30, 20, 25);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("CURRENT_N", "30") && info_is("CURRENT_P", "20") && info_is("CURRENT_K", "25"));
}

static int count_cycles(int seconds) {
    int cycles = 0;
    int was = 0;
    for (int i = 0; i < seconds; i++) {
        tick(1);
        const char *v = info_get("FERTILIZING");
        int now = v && strcmp(v, "YES") == 0;
        if (now && !was) cycles++;
        was = now;
    }
    return cycles;
}

static void test_fertilizer_sample_evaluated_once(void) {
    printf("fertilizer: moi mau chi kich hoat toi da mot chu ky\n");
    SensorSnapshot s;

    // Mot mau 15/10/20 trong 600s: dung 1 chu ky (truoc day 10 chu ky)
    setup_auto_fertilizer();
    s = make_sample("a1b2.1", 2, 0, 15, 10, 20);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(info_is("FERTILIZING", "YES"));
    tick(5);
    CHECK(info_is("FERTILIZING", "NO"));
    CHECK(count_cycles(600) == 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);   // gui lai sau mat ACK
    CHECK(info_is("FERTILIZING", "NO"));

    // Mau moi den luc cooldown bi bo, khong bon sau khi het cooldown
    setup_auto_fertilizer();
    s = make_sample("a1b2.1", 2, 0, 15, 10, 20);
    device_logic_apply_snapshot(&s);
    tick(10);                                          // xong chu ky, dang nghi
    s = make_sample("a1b2.2", 2, 0, 15, 10, 20);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(count_cycles(120) == 0);
    s = make_sample("a1b2.3", 2, 0, 15, 10, 20);       // het cooldown: mau moi bon tiep
    device_logic_apply_snapshot(&s);
    CHECK(info_is("FERTILIZING", "YES"));

    // Du nguong: khong bon
    setup_auto_fertilizer();
    s = make_sample("a1b2.1", 2, 0, 30, 20, 25);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("FERTILIZING", "NO"));

    // Mau den luc override (sau FERTILIZE tay) khong de danh
    setup_auto_fertilizer();
    CHECK(device_logic_manual("FERTILIZE", "-") == DL_OK);
    tick(30);
    s = make_sample("a1b2.1", 2, 0, 15, 10, 20);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(count_cycles(200) == 0);
}

// ---------------------------------------------------------------- Lich tuoi

static void test_irrigation_schedule(void) {
    printf("irrigation: lich tuoi HH:MM,HH:MM\n");
    SensorSnapshot s;

    // Dinh dang
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(info_is("SCHEDULE", "06:00,17:30"));             // mac dinh
    CHECK(device_logic_set_param("SCHEDULE", "05:30") == DL_OK);
    CHECK(info_is("SCHEDULE", "05:30"));
    CHECK(device_logic_set_param("SCHEDULE", "00:00,23:59") == DL_OK);
    CHECK(device_logic_set_param("SCHEDULE", "6:00") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "24:00") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "06:00,") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "06:00,06:00") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE", "") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_param("SCHEDULE",
          "01:00,02:00,03:00,04:00,05:00,06:00,07:00,08:00,09:00,10:00") == DL_OK);
    CHECK(device_logic_set_param("SCHEDULE",
          "01:00,02:00,03:00,04:00,05:00,06:00,07:00,08:00,09:00,10:00,11:00") == DL_ERR_INVALID_ARG);
    CHECK(info_is("SCHEDULE", "01:00,02:00,03:00,04:00,05:00,06:00,07:00,08:00,09:00,10:00"));

    // 05:59, do am 50% (giua nguong): den 06:00 tuoi dung mot chu ky
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");
    device_logic_set_param("WATER_DURATION_SEC", "10");
    s = make_sample("a1b2.1", 0, 50, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(59);
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(1);                                               // 06:00:00
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(10);
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(50);                                              // het phut 06:00
    CHECK(info_is("PUMP_STATE", "OFF"));                   // chi mot lan

    // Ngay hom sau: mau moi luc 05:59, 06:00 tuoi lai
    tick(24 * 3600 - 120);
    s = make_sample("a1b2.2", 0, 70, 0, 0, 0);             // = HMAX van tuoi
    device_logic_apply_snapshot(&s);
    tick(60);
    CHECK(info_is("PUMP_STATE", "ON"));

    // Do am > HMAX: khong tuoi
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");
    s = make_sample("a1b2.1", 0, 75, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    tick(120);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Khong co mau con han: khong tuoi
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");
    tick(120);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // AUTO_ENABLED=OFF: khong tuoi theo lich
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    s = make_sample("a1b2.1", 0, 50, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    tick(120);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Dang override luc 06:00: bo qua moc do, khong tuoi bu
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");
    s = make_sample("a1b2.1", 0, 50, 0, 0, 0);
    device_logic_apply_snapshot(&s);
    tick(30);
    device_logic_manual("PUMP_OFF", "-");                  // override toi 06:00:30
    tick(120);
    CHECK(info_is("PUMP_STATE", "OFF"));

    // Bom tu dong dang chay luc 06:00: khong mo them chu ky
    start_device("DEV-I01", DEVICE_IRRIGATION);
    device_logic_set_power(1);
    device_logic_set_param("AUTO_ENABLED", "ON");
    device_logic_set_param("WATER_DURATION_SEC", "90");
    s = make_sample("a1b2.1", 0, 25, 0, 0, 0);             // 05:59 bat bom
    device_logic_apply_snapshot(&s);
    tick(89);
    CHECK(info_is("PUMP_STATE", "ON"));
    tick(1);                                               // 06:00:30 het 90s
    CHECK(info_is("PUMP_STATE", "OFF"));
    tick(30);
    CHECK(info_is("PUMP_STATE", "OFF"));
}

// ---------------------------------------------------------------- Sensor

static void test_sensor(void) {
    printf("sensor: nguon, SAMPLE_ID, tuoi mau, INFO\n");
    char first_id[64], boot[64];
    unsigned long seq = 0;

    start_device("DEV-S01", DEVICE_SENSOR);
    CHECK(info_is("POWER", "OFF") && info_is("SENSOR_DATA_VALID", "NO"));
    CHECK(info_is("HUMIDITY", "-") && info_is("N", "-") && info_is("SAMPLE_ID", "-"));
    CHECK(info_is("SAMPLE_AGE_SEC", "-") && info_is("LAST_UPDATE", "-"));
    CHECK(info_is("SAMPLE_INTERVAL_MIN", "5"));
    tick(600);
    CHECK(info_is("SAMPLE_ID", "-"));                       // tat thi khong lay mau

    CHECK(device_logic_set_power(1) == DL_OK);              // bat: lay mau ngay
    CHECK(info_is("POWER", "ON") && info_is("SENSOR_DATA_VALID", "YES"));
    CHECK(info_is("HUMIDITY", "45") && info_is("N", "30") && info_is("P", "20") && info_is("K", "25"));
    CHECK(info_is("SAMPLE_AGE_SEC", "0"));
    CHECK(info_get("LAST_UPDATE") && atol(info_get("LAST_UPDATE")) == (long)WALL_0559 + 600);
    snprintf(first_id, sizeof(first_id), "%s", info_get("SAMPLE_ID") ? info_get("SAMPLE_ID") : "");
    CHECK(snapshot_parse_sample_id(first_id, boot, sizeof(boot), &seq) == 0);

    tick(2);
    CHECK(info_is("SAMPLE_AGE_SEC", "2") && info_is("SAMPLE_ID", first_id));
    tick(297);
    CHECK(info_is("SAMPLE_ID", first_id));                   // chua toi 5 phut
    tick(1);
    {
        char b2[64];
        unsigned long s2 = 0;
        const char *id = info_get("SAMPLE_ID");
        CHECK(id && snapshot_parse_sample_id(id, b2, sizeof(b2), &s2) == 0);
        CHECK(strcmp(b2, boot) == 0 && s2 == seq + 1);
        CHECK(info_is("SAMPLE_AGE_SEC", "0"));
        double h = atof(info_get("HUMIDITY"));
        CHECK(h >= 43.0 && h <= 47.0);                      // bien dong nho
        CHECK(h * 10 == (double)(long)(h * 10));            // lam tron 0.1
    }

    // Doi chu ky
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "1") == DL_OK);
    tick(60);
    {
        char b3[64];
        unsigned long s3 = 0;
        CHECK(snapshot_parse_sample_id(info_get("SAMPLE_ID"), b3, sizeof(b3), &s3) == 0 && s3 == seq + 2);
    }

    // Tat: '-' va dung lay mau; bat lai: mau moi ngay
    CHECK(device_logic_set_power(0) == DL_OK);
    CHECK(info_is("POWER", "OFF") && info_is("HUMIDITY", "-") && info_is("SAMPLE_ID", "-"));
    tick(300);
    CHECK(device_logic_set_power(1) == DL_OK);
    {
        char b4[64];
        unsigned long s4 = 0;
        CHECK(snapshot_parse_sample_id(info_get("SAMPLE_ID"), b4, sizeof(b4), &s4) == 0 && s4 == seq + 3);
        CHECK(info_is("SAMPLE_AGE_SEC", "0"));
    }

    CHECK(device_logic_manual("PUMP_ON", "-") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_param("HMIN", "10") == DL_ERR_UNSUPPORTED);
}

// ---------------------------------------------------------------- File khoi dong

static void write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static void test_startup_config(void) {
    printf("khoi dong: gia tri Sensor, fixture, SENSOR_SOURCE_ID\n");
    const char *path = "test_startup.conf";
    DeviceConfig cfg;

    // Sensor doc HUMIDITY/N/P/K va fixture 25 -> 75 tu file (file 031 muc 4.5, 21)
    write_file(path,
        "# demo\n"
        "SAMPLE_INTERVAL_MIN = 1\n"
        "HUMIDITY=25\n"
        "N=15\nP=10\nK=20\n"
        "FIXTURE_HUMIDITY=25,75\n"
        "BAD_KEY=1\n");
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "DEV-S01");
    cfg.type = DEVICE_SENSOR;
    snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", path);
    fake_clock_set(1000, WALL_0559);
    CHECK(device_logic_init(&cfg) == DL_OK);
    CHECK(info_is("SAMPLE_INTERVAL_MIN", "1"));
    device_logic_set_power(1);
    CHECK(info_is("HUMIDITY", "25") && info_is("N", "15") && info_is("P", "10") && info_is("K", "20"));
    tick(60);
    CHECK(info_is("HUMIDITY", "75") && info_is("N", "15") && info_is("K", "20"));
    tick(60);
    CHECK(info_is("HUMIDITY", "75"));                        // giu gia tri cuoi

    // Key khoi dong khong doi duoc qua SET_PARAM
    CHECK(device_logic_set_param("HUMIDITY", "50") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_param("FIXTURE_HUMIDITY", "50") == DL_ERR_UNSUPPORTED);
    CHECK(device_logic_set_startup_param("HUMIDITY", "150") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("N", "abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("FIXTURE_HUMIDITY", "25,abc") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("FIXTURE_HUMIDITY", "25,,75") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_set_startup_param("FIXTURE_HUMIDITY", "1,2,3,4,5,6,7,8,9,10,11") == DL_ERR_INVALID_ARG);

    // Irrigation: SENSOR_SOURCE_ID tu file, SET_PARAM khong doi duoc
    write_file(path, "SENSOR_SOURCE_ID=DEV-S01\nHUMIDITY_RANGE=30,70\nWATER_DURATION_SEC=90\nAUTO_ENABLED=ON\n");
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "DEV-I01");
    cfg.type = DEVICE_IRRIGATION;
    snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", path);
    CHECK(device_logic_init(&cfg) == DL_OK);
    CHECK(info_is("AUTO_ENABLED", "ON") && info_is("WATER_DURATION_SEC", "90"));
    CHECK(device_logic_set_param("SENSOR_SOURCE_ID", "DEV-S02") == DL_ERR_UNSUPPORTED);
    device_logic_set_power(1);
    SensorSnapshot s = make_sample("a1b2.1", 2, 25, 0, 0, 0);
    CHECK(device_logic_apply_snapshot(&s) == DL_OK);
    CHECK(info_is("PUMP_STATE", "ON"));

    remove(path);
}

// ---------------------------------------------------------------- Luu tham so

static void test_persistence(void) {
    printf("luu tham so: settings.conf, thu tu doc, ghi loi\n");

    // Irrigation: doi tham so roi chay lai van giu
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "40,80") == DL_OK);
    CHECK(device_logic_set_param("SCHEDULE", "07:15,18:00") == DL_OK);
    CHECK(device_logic_set_param("WATER_DURATION_SEC", "50") == DL_OK);
    CHECK(device_logic_set_param("AUTO_ENABLED", "ON") == DL_OK);
    CHECK(device_logic_set_param("HMIN", "abc") == DL_ERR_INVALID_ARG);
    restart_device("DEV-I01", DEVICE_IRRIGATION, NULL);
    CHECK(info_is("HMIN", "40") && info_is("HMAX", "80"));
    CHECK(info_is("SCHEDULE", "07:15,18:00") && info_is("WATER_DURATION_SEC", "50"));
    CHECK(info_is("AUTO_ENABLED", "ON") && info_is("POWER", "OFF"));

    // Thu tu: mac dinh -> file khoi dong -> settings.conf
    write_file("test_startup.conf", "DEVICE_ID=DEV-I01\nTCP_PORT=9001\nPASSWORD=x\n"
                                    "WATER_DURATION_SEC=20\nHUMIDITY_RANGE=10,20\n");
    restart_device("DEV-I01", DEVICE_IRRIGATION, "test_startup.conf");
    CHECK(info_is("WATER_DURATION_SEC", "50") && info_is("HMIN", "40"));
    start_device("DEV-I01", DEVICE_IRRIGATION);              // xoa settings.conf
    restart_device("DEV-I01", DEVICE_IRRIGATION, "test_startup.conf");
    CHECK(info_is("WATER_DURATION_SEC", "20") && info_is("HMIN", "10"));
    remove("test_startup.conf");

    // Fertilizer, Light, Sensor
    start_device("DEV-F01", DEVICE_FERTILIZER);
    CHECK(device_logic_set_param("NMIN", "12.5") == DL_OK);
    CHECK(device_logic_set_param("CONCENTRATION_G_PER_L", "3") == DL_OK);
    CHECK(device_logic_set_param("VOLUME_L", "4") == DL_OK);
    restart_device("DEV-F01", DEVICE_FERTILIZER, NULL);
    CHECK(info_is("NMIN", "12.5") && info_is("FERTILIZER_MASS_G", "12"));

    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(device_logic_set_param("POWER_WATT", "75.5") == DL_OK);
    CHECK(device_logic_set_param("SCHEDULE", "19:00-23:30") == DL_OK);
    CHECK(device_logic_set_param("SCHEDULE_ENABLED", "ON") == DL_OK);
    restart_device("DEV-L01", DEVICE_LIGHT, NULL);
    CHECK(info_is("POWER_WATT", "75.5") && info_is("SCHEDULE", "19:00-23:30"));
    CHECK(info_is("SCHEDULE_ENABLED", "ON"));

    start_device("DEV-S01", DEVICE_SENSOR);
    CHECK(device_logic_set_param("SAMPLE_INTERVAL_MIN", "2") == DL_OK);
    restart_device("DEV-S01", DEVICE_SENSOR, NULL);
    CHECK(info_is("SAMPLE_INTERVAL_MIN", "2"));

    // Ghi file that bai: giu gia tri hien hanh, tra INTERNAL_ERROR
    write_file("test_runtime/blocker", "x");
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "DEV-I01");
    cfg.type = DEVICE_IRRIGATION;
    snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "test_runtime/blocker/settings.conf");
    CHECK(device_logic_init(&cfg) == DL_OK);
    CHECK(device_logic_set_param("HUMIDITY_RANGE", "40,80") == DL_ERR_INTERNAL);
    CHECK(info_is("HMIN", "30") && info_is("HMAX", "70"));
    CHECK(device_logic_set_param("SCHEDULE", "08:00") == DL_ERR_INTERNAL);
    CHECK(info_is("SCHEDULE", "06:00,17:30"));
    CHECK(device_logic_set_param("HMIN", "abc") == DL_ERR_INVALID_ARG); // sai van la -1
    remove("test_runtime/blocker");
}

// ---------------------------------------------------------------- config/*.conf

static void test_sample_config_files(void) {
    printf("config/*.conf: doc duoc va dung gia tri\n");
    SensorSnapshot s;

    start_device("DEV-I01", DEVICE_IRRIGATION);
    restart_device("DEV-I01", DEVICE_IRRIGATION, "config/irrigation.conf");
    CHECK(info_is("HMIN", "30") && info_is("HMAX", "70") && info_is("WATER_DURATION_SEC", "10"));
    CHECK(info_is("SCHEDULE", "06:00,17:30") && info_is("AUTO_ENABLED", "ON"));
    device_logic_set_power(1);
    s = make_sample("a1b2.1", 2, 25, 0, 0, 0);               // nguon DEV-S01 tu file
    CHECK(device_logic_apply_snapshot(&s) == DL_OK && info_is("PUMP_STATE", "ON"));

    start_device("DEV-F01", DEVICE_FERTILIZER);
    restart_device("DEV-F01", DEVICE_FERTILIZER, "config/fertilizer.conf");
    CHECK(info_is("NMIN", "20") && info_is("PMIN", "15") && info_is("KMIN", "25"));
    CHECK(info_is("FERTILIZER_MASS_G", "12.5") && info_is("AUTO_ENABLED", "ON"));

    start_device("DEV-L01", DEVICE_LIGHT);
    restart_device("DEV-L01", DEVICE_LIGHT, "config/light.conf");
    CHECK(info_is("POWER_WATT", "60") && info_is("SCHEDULE", "18:00-22:00"));
    CHECK(info_is("SCHEDULE_ENABLED", "ON"));

    start_device("DEV-S01", DEVICE_SENSOR);
    restart_device("DEV-S01", DEVICE_SENSOR, "config/sensor.conf");
    device_logic_set_power(1);
    CHECK(info_is("SAMPLE_INTERVAL_MIN", "5") && info_is("HUMIDITY", "45") && info_is("K", "25"));

    start_device("DEV-S01", DEVICE_SENSOR);
    restart_device("DEV-S01", DEVICE_SENSOR, "config/sensor_demo.conf");
    device_logic_set_power(1);
    CHECK(info_is("SAMPLE_INTERVAL_MIN", "1") && info_is("HUMIDITY", "25") && info_is("N", "15"));
    // Kich ban 5: 10 s tuoi -> +50%, 12.5 g phan -> +25 mg/kg; mau sau dao dong nhe
    CHECK(device_logic_set_param("WATER_APPLIED", "DEV-I01,00ab,10") == DL_OK);
    CHECK(device_logic_set_param("FERTILIZER_APPLIED", "DEV-F01,00cd,12.5") == DL_OK);
    tick(60);
    CHECK(info_get("HUMIDITY") && fabs(atof(info_get("HUMIDITY")) - 75) <= 2);
    CHECK(info_get("N") && fabs(atof(info_get("N")) - 40) <= 1);
    CHECK(info_get("K") && fabs(atof(info_get("K")) - 45) <= 1);
}

// ---------------------------------------------------------------- log SET_PARAM

static int log_has(const char *path, const char *text) {
    char line[512];
    int found = 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, text)) found = 1;
    }
    fclose(f);
    return found;
}

static void test_set_param_log(void) {
    printf("log: SET_PARAM thanh cong va bi tu choi\n");
    const char *path = "logs/DEV-I01.log";
    remove(path);
    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_set_param("HMIN", "35") == DL_OK);
    CHECK(log_has(path, "| SET_PARAM | COMMAND | HMIN=35"));
    CHECK(device_logic_set_param("HMIN", "90") == DL_ERR_INVALID_ARG);
    CHECK(log_has(path, "| SET_PARAM | COMMAND | REJECTED HMIN=90"));
    // Doc lai settings.conf khi khoi dong khong phai lenh cua Controller
    remove(path);
    restart_device("DEV-I01", DEVICE_IRRIGATION, NULL);
    CHECK(info_is("HMIN", "35") && !log_has(path, "SET_PARAM"));
}

// ---------------------------------------------------------------- device_state

static void test_device_state(void) {
    printf("device_state: nguon va override dung chung\n");
    DeviceState st;

    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(device_state_get(&st) == 0 && st.type == DEVICE_LIGHT && strcmp(st.device_id, "DEV-L01") == 0);
    CHECK(st.power_on == 0 && device_state_override_active() == 0);
    device_logic_set_power(1);
    CHECK(device_state_get_power() == 1 && info_is("POWER", "ON"));
    CHECK(device_logic_manual("LIGHT_ON", "-") == DL_OK);
    CHECK(device_state_override_active() == 1);
    tick(59);
    CHECK(device_state_override_active() == 1);
    tick(1);
    CHECK(device_state_override_active() == 0);
    CHECK(device_logic_manual("LIGHT_OFF", "-") == DL_OK); // moi lenh tinh lai 60s
    CHECK(device_state_override_active() == 1);

    // Khoi tao lai xoa override va nguon
    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(device_state_get_power() == 0 && device_state_override_active() == 0);

    // SET_POWER ON khi dang bat khong lay mau moi
    start_device("DEV-S01", DEVICE_SENSOR);
    device_logic_set_power(1);
    char id[64];
    snprintf(id, sizeof(id), "%s", info_get("SAMPLE_ID") ? info_get("SAMPLE_ID") : "");
    tick(5);
    CHECK(device_logic_set_power(1) == DL_OK);
    CHECK(info_is("SAMPLE_ID", id) && info_is("SAMPLE_AGE_SEC", "5"));
    CHECK(device_logic_set_power(2) == DL_ERR_INVALID_ARG && device_state_get_power() == 1);
}

// ---------------------------------------------------------------- manual_controller

static void test_manual_controller(void) {
    printf("manual_controller: kiem tra action, nguon, override\n");

    start_device("DEV-I01", DEVICE_IRRIGATION);
    CHECK(device_logic_manual("LIGHT_ON", "-") == DL_ERR_UNSUPPORTED);   // sai loai, du dang tat
    CHECK(device_logic_manual("PUMP_ON", "-") == DL_ERR_INVALID_STATE);  // tat nguon
    char why[96];
    device_logic_manual_reason(why, sizeof(why));
    CHECK(strcmp(why, "Power is off, turn it on first") == 0);
    CHECK(device_state_override_active() == 0);
    CHECK(device_logic_manual("", "-") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_manual(NULL, "-") == DL_ERR_INVALID_ARG);
    device_logic_set_power(1);
    CHECK(device_logic_manual("PUMP_ON", "5") == DL_ERR_INVALID_ARG);
    CHECK(device_logic_manual("PUMP_ON", "") == DL_OK && info_is("PUMP_STATE", "ON"));
    CHECK(device_state_override_active() == 1);

    // Lenh bi tu choi khong bat/gia han override
    start_device("DEV-F01", DEVICE_FERTILIZER);
    device_logic_set_power(1);
    char reason[96];
    CHECK(device_logic_manual("FERTILIZE", "-") == DL_OK);
    device_logic_manual_reason(reason, sizeof(reason));
    CHECK(strcmp(reason, "Fertilizing in progress") == 0);
    tick(61);                                            // het override, dang nghi
    device_logic_manual_reason(reason, sizeof(reason));
    CHECK(strcmp(reason, "Resting between cycles, try again in 4 s") == 0);
    CHECK(device_state_override_active() == 0);
    CHECK(device_logic_manual("FERTILIZE", "-") == DL_ERR_INVALID_STATE);
    CHECK(device_state_override_active() == 0);

    start_device("DEV-S01", DEVICE_SENSOR);
    device_logic_set_power(1);
    CHECK(device_logic_manual("PUMP_ON", "-") == DL_ERR_UNSUPPORTED);
}

// ---------------------------------------------------------------- automatic_controller

static void test_automatic_controller(void) {
    printf("automatic_controller: thu tu uu tien\n");
    start_device("DEV-L01", DEVICE_LIGHT);
    CHECK(automatic_controller_allowed(1) == 0);           // tat nguon
    device_logic_set_power(1);
    CHECK(automatic_controller_allowed(1) == 1);
    CHECK(automatic_controller_allowed(0) == 0);           // che do tu dong tat
    device_logic_manual("LIGHT_OFF", "-");
    CHECK(automatic_controller_allowed(1) == 0);           // dang override
    tick(60);
    CHECK(automatic_controller_allowed(1) == 1);

    // Den theo lich 05:00-07:00 sau khi het override
    device_logic_set_param("SCHEDULE", "05:00-07:00");
    device_logic_set_param("SCHEDULE_ENABLED", "ON");
    device_logic_manual("LIGHT_OFF", "-");
    tick(1);
    CHECK(info_is("LIGHT_STATE", "OFF"));                  // lenh tay duoc giu
    tick(60);
    CHECK(info_is("LIGHT_STATE", "ON"));                   // tro lai theo lich
    device_logic_set_power(0);
    tick(1);
    CHECK(info_is("LIGHT_STATE", "OFF"));                  // tat nguon thang tat ca
}

int main(void) {
    setenv("TZ", "UTC", 1);
    tzset();

    system("rm -rf test_runtime data");
    test_device_state();
    test_manual_controller();
    test_automatic_controller();
    test_persistence();
    test_sample_config_files();
    test_set_param_log();
    test_startup_config();
    test_sensor();
    test_info_keys();
    test_irrigation_schedule();

    test_fertilizer_sample_evaluated_once();

    test_irrigation_stale_sample_stops_pump();

    test_sample_validation();
    test_irrigation_sample_evaluated_once();
    test_humidity_range();
    test_return_codes();
    test_param_validation();
    test_irrigation_manual_and_timer();
    test_irrigation_duplicate_sample();
    test_fertilizer_manual_cycle();
    test_light_schedule();
    test_soil_effects();

    system("rm -rf test_runtime data");

    printf("\n%d/%d kiem tra dat\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
