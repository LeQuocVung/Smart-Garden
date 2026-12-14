#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include "device_logic.h"
#include "logger.h"

// Hàm giả lập gửi dữ liệu từ Sensor
SensorSnapshot create_dummy_snapshot(double hum, double n, double p, double k) {
    static int counter = 0;
    SensorSnapshot s;
    strcpy(s.source_id, "DEV-S01");
    // Thêm counter để ID luôn khác nhau (tránh lỗi chống lặp mẫu)
    sprintf(s.sample_id, "a1b2.%d", ++counter); // Dinh dang boot_id.sequence
    s.humidity = hum;
    s.nitrogen = n;
    s.phosphorus = p;
    s.potassium = k;
    s.timestamp = time(NULL);
    s.age_sec = 0;
    s.valid = 1;
    return s;
}

int main() {
    printf("=== TEST DEVICE LOGIC & CONFIG LOADER ===\n");
    char buffer[2048];

    // ---------------------------------------------------------
    printf("\n1. TEST SENSOR (Load config/sensor.conf)\n");
    // Truyền đường dẫn file config vào
    DeviceConfig config_s = {"DEV-S01", "My Sensor", DEVICE_SENSOR, "config/sensor.conf", ""};
    device_logic_init(&config_s);
    
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Sensor Info: %s\n", buffer);

    // ---------------------------------------------------------
    printf("\n2. TEST IRRIGATION (Load config/irrigation.conf)\n");
    DeviceConfig config_i = {"DEV-I01", "My Irrigation", DEVICE_IRRIGATION, "config/irrigation.conf", ""};
    device_logic_init(&config_i);
    device_logic_set_startup_param("SENSOR_SOURCE_ID", "DEV-S01");
    device_logic_set_power(1);
    
    // Test đọc config: HMIN và HMAX phải tự động lấy từ file (30.0 và 70.0)
    // Không cần gọi device_logic_set_param("HMIN", "30") nữa
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Irrigation Config (Loaded): %s\n", buffer);

    // Gửi mẫu độ ẩm thấp (25%) -> Bơm phải BẬT
    SensorSnapshot snap_low = create_dummy_snapshot(25.0, 30, 20, 25);
    device_logic_apply_snapshot(&snap_low);
    device_logic_update();
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Irrigation (Humidity 25%%): %s\n", buffer);

    // Gửi mẫu độ ẩm cao (75%) -> Bơm phải TẮT
    SensorSnapshot snap_high = create_dummy_snapshot(75.0, 30, 20, 25);
    device_logic_apply_snapshot(&snap_high);
    device_logic_update();
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Irrigation (Humidity 75%%): %s\n", buffer);

    // ---------------------------------------------------------
    printf("\n3. TEST FERTILIZER (Load config/fertilizer.conf)\n");
    DeviceConfig config_f = {"DEV-F01", "My Fertilizer", DEVICE_FERTILIZER, "config/fertilizer.conf", ""};
    device_logic_init(&config_f);
    device_logic_set_startup_param("SENSOR_SOURCE_ID", "DEV-S01");
    device_logic_set_power(1);
    
    // Test đọc config: NMIN, PMIN, KMIN tự động lấy từ file
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Fertilizer Config (Loaded): %s\n", buffer);

    // Gửi mẫu N/P/K thấp -> Kích hoạt bón phân
    SensorSnapshot snap_npk = create_dummy_snapshot(45.0, 10, 10, 10);
    device_logic_apply_snapshot(&snap_npk);
    device_logic_update();
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Fertilizer (NPK low): %s\n", buffer);

    // ---------------------------------------------------------
    printf("\n4. TEST LIGHT (Load config/light.conf)\n");
    DeviceConfig config_l = {"DEV-L01", "My Light", DEVICE_LIGHT, "config/light.conf", ""};
    device_logic_init(&config_l);
    device_logic_set_power(1);
    
    // Bật chế độ lịch thủ công để test bật đèn (vì file config đang để giờ 18:00-22:00, test lúc này có thể không đúng giờ)
    device_logic_set_param("SCHEDULE_ENABLED", "ON");
    device_logic_set_param("SCHEDULE", "00:00-23:59");
    
    device_logic_update();
    device_logic_get_info(buffer, sizeof(buffer));
    printf("Light (Schedule active): %s\n", buffer);

    printf("\n=== TEST COMPLETED ===\n");
    return 0;
}