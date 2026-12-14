/*
 * Chuong trinh demo nhanh cho Device Logic (make test_app && ./test_app).
 * Chay lan luot tung loai thiet bi voi cac file trong config/ va in INFO.
 * Test tu dong day du nam o test/test_device_logic.c (make test).
 *
 * Moi thiet bi dung file luu tham so rieng trong data/test_app/ de khong
 * ghi de data/devices/<id>/settings.conf cua thiet bi that.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "device_logic.h"

static char g_info[2048];

static void print_info(const char *label) {
    if (device_logic_get_info(g_info, sizeof(g_info)) == DL_OK) {
        printf("  %-28s %s\n", label, g_info);
    } else {
        printf("  %-28s (loi GET_INFO)\n", label);
    }
}

// Lay gia tri cua key trong chuoi INFO "K=V;K=V"
static int info_value(const char *key, char *out, size_t cap) {
    size_t key_len = strlen(key);
    const char *p = g_info;
    while (*p) {
        const char *end = strchr(p, ';');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len > key_len && strncmp(p, key, key_len) == 0 && p[key_len] == '=') {
            size_t vlen = len - key_len - 1;
            if (vlen >= cap) vlen = cap - 1;
            memcpy(out, p + key_len + 1, vlen);
            out[vlen] = '\0';
            return 0;
        }
        if (!end) break;
        p = end + 1;
    }
    return -1;
}

static void start(const char *id, DeviceType type, const char *config_path) {
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "%s", id);
    snprintf(cfg.device_name, sizeof(cfg.device_name), "Demo %s", id);
    cfg.type = type;
    snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", config_path);
    snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "data/test_app/%s.conf", id);
    remove(cfg.runtime_path);
    if (device_logic_init(&cfg) != DL_OK) {
        printf("  Khong khoi tao duoc %s\n", id);
        exit(1);
    }
}

static SensorSnapshot make_snapshot(const char *sample_id, double humidity) {
    SensorSnapshot s;
    memset(&s, 0, sizeof(s));
    snprintf(s.source_id, sizeof(s.source_id), "DEV-S01");
    snprintf(s.sample_id, sizeof(s.sample_id), "%s", sample_id);
    s.humidity = humidity;
    s.age_sec = 0;
    s.valid = 1;
    return s;
}

int main(void) {
    printf("=== DEMO DEVICE LOGIC ===\n");

    printf("\n1. Sensor (config/sensor_demo.conf: fixture 25%% -> 75%%)\n");
    start("DEV-S01", DEVICE_SENSOR, "config/sensor_demo.conf");
    print_info("Tat nguon:");
    device_logic_set_power(1);
    print_info("Bat nguon (mau dau):");
    char sample_id[64] = "";
    info_value("SAMPLE_ID", sample_id, sizeof(sample_id));

    printf("\n2. Irrigation (config/irrigation.conf), nhan mau tu Sensor\n");
    start("DEV-I01", DEVICE_IRRIGATION, "config/irrigation.conf");
    device_logic_set_power(1);
    print_info("Cau hinh:");
    SensorSnapshot low = make_snapshot(sample_id, 25.0);
    printf("  SENSOR_SAMPLE %s, 25%%  -> ma %d\n", sample_id, device_logic_apply_snapshot(&low));
    print_info("Do am 25% < HMIN:");
    printf("  Gui lai cung mau           -> ma %d (ACK, khong kich hoat lai)\n",
           device_logic_apply_snapshot(&low));

    // Mau tiep theo cua cung lan chay Sensor: tang sequence
    char next_id[64];
    const char *dot = strrchr(sample_id, '.');
    if (dot) {
        snprintf(next_id, sizeof(next_id), "%.*s.%ld", (int)(dot - sample_id), sample_id,
                 strtol(dot + 1, NULL, 10) + 1);
    } else {
        snprintf(next_id, sizeof(next_id), "1.2");
    }
    SensorSnapshot high = make_snapshot(next_id, 75.0);
    printf("  SENSOR_SAMPLE %s, 75%%  -> ma %d\n", next_id, device_logic_apply_snapshot(&high));
    print_info("Do am 75% >= HMAX:");

    printf("\n3. Fertilizer (config/fertilizer.conf)\n");
    start("DEV-F01", DEVICE_FERTILIZER, "config/fertilizer.conf");
    device_logic_set_power(1);
    print_info("Cau hinh:");
    printf("  MANUAL FERTILIZE           -> ma %d\n", device_logic_manual("FERTILIZE", "-"));
    print_info("Dang bon:");
    printf("  MANUAL FERTILIZE lan 2     -> ma %d (dang bon)\n", device_logic_manual("FERTILIZE", "-"));

    printf("\n4. Light (config/light.conf)\n");
    start("DEV-L01", DEVICE_LIGHT, "config/light.conf");
    device_logic_set_power(1);
    device_logic_update();
    print_info("Theo lich:");
    printf("  MANUAL LIGHT_ON            -> ma %d\n", device_logic_manual("LIGHT_ON", "-"));
    print_info("Sau lenh tay:");

    device_logic_cleanup();
    printf("\n=== XONG ===\n");
    return 0;
}
