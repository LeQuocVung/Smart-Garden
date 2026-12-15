#include "settings_store.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

int settings_default_path(const char *device_id, char *out, size_t cap) {
    if (!device_id || device_id[0] == '\0' || !out || cap == 0) return -1;
    int n = snprintf(out, cap, "data/devices/%s/settings.conf", device_id);
    return (n < 0 || (size_t)n >= cap) ? -1 : 0;
}

// Tao cac thu muc cha cua path (giong mkdir -p)
static int make_parent_dirs(const char *path) {
    char dir[512];
    if (strlen(path) >= sizeof(dir)) return -1;
    strcpy(dir, path);
    char *slash = strrchr(dir, '/');
    if (!slash) return 0;
    *slash = '\0';
    for (char *p = dir + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        if (mkdir(dir, 0755) != 0 && errno != EEXIST) return -1;
        *p = '/';
    }
    if (dir[0] != '\0' && mkdir(dir, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

int settings_save(const char *path, const char *content) {
    if (!path || path[0] == '\0' || !content) return -1;
    if (make_parent_dirs(path) != 0) return -1;

    char tmp[512];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) return -1;

    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    int ok = fputs("# Tham so runtime do Device Logic ghi, khong sua tay khi dang chay\n", f) >= 0 &&
             fputs(content, f) >= 0 &&
             fflush(f) == 0 &&
             fsync(fileno(f)) == 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}
