#include "device_config.h"
#include "device_logic.h"
#include "logger.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

// Loại bỏ khoảng trắng và ký tự xuống dòng ở 2 đầu chuỗi
static char *trim(char *str) {
    char *end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return str;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
    return str;
}

// Key cua Nguoi 1 trong file khoi dong (metadata, mang, password): bo qua
static int is_server_key(const char *key) {
    static const char *const keys[] = {
        "DEVICE_ID", "DEVICE_TYPE", "DEVICE_NAME", "TCP_PORT", "PASSWORD", NULL
    };
    for (int i = 0; keys[i]; i++) {
        if (strcmp(key, keys[i]) == 0) return 1;
    }
    return 0;
}

// Doc file "KEY=VALUE"; startup = 1 cho file khoi dong, 0 cho settings.conf
static int load_file(const char *filepath, int startup) {
    if (!filepath) return -1;

    FILE *f = fopen(filepath, "r");
    if (!f) {
        if (startup) log_dev("CONFIG", "LOAD_FAILED", filepath);
        return -1;
    }

    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *text = trim(line);
        if (text[0] == '\0' || text[0] == '#') continue;

        char *eq = strchr(text, '=');
        if (!eq) {
            log_dev("CONFIG", "INVALID_LINE", filepath);
            continue;
        }
        *eq = '\0';
        char *key = trim(text);
        char *value = trim(eq + 1);
        if (startup && is_server_key(key)) continue;

        int rc = startup ? device_logic_set_startup_param(key, value)
                         : device_logic_set_param(key, value);
        if (rc != DL_OK) log_dev("CONFIG", "INVALID_PARAM", key);
    }
    fclose(f);

    log_dev("CONFIG", "LOAD_SUCCESS", filepath);
    return 0;
}

int load_device_config(const char *filepath, DeviceType type) {
    (void)type; // Loai thiet bi da duoc device_logic_init ghi nhan
    return load_file(filepath, 1);
}

int load_runtime_settings(const char *filepath) {
    return load_file(filepath, 0);
}
