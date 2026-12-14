#include "device_config.h"
#include "device_logic.h" // Để gọi device_logic_set_param
#include "logger.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

// Hàm loại bỏ khoảng trắng và ký tự xuống dòng ở 2 đầu chuỗi
static char* trim(char *str) {
    char *end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return str;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
    return str;
}

int load_device_config(const char *filepath, DeviceType type) {
    (void)type; // Loai thiet bi da duoc device_logic_init ghi nhan
    if (!filepath) return -1;

    FILE *f = fopen(filepath, "r");
    if (!f) {
        log_dev("CONFIG", "LOAD_FAILED", filepath);
        return -1; // Không tìm thấy file
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        // Bỏ qua dòng comment hoặc dòng trống
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;

        // Tách key và value theo dấu '='
        char *key = strtok(line, "=");
        char *value = strtok(NULL, "=\n\r");

        if (key && value) {
            key = trim(key);
            value = trim(value);
            
            // Chỉ gọi set_param nếu parameter này thuộc về đúng thiết bị
            // (Hàm set_param bên trong đã có cơ chế từ chối nếu sai key)
            if (device_logic_set_startup_param(key, value) != DL_OK) {
                log_dev("CONFIG", "INVALID_PARAM", key);
            }
        }
    }
    fclose(f);

    log_dev("CONFIG", "LOAD_SUCCESS", filepath);
    return 0;
}