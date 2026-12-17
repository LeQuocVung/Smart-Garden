#include "../../include/password_store.h"
#include "../../include/protocol.h"
#include "../../include/settings_store.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define PASSWORD_KEY "PASSWORD="
#define PASSWORD_KEY_LEN (sizeof(PASSWORD_KEY) - 1)

int password_store_path(const char *device_id, char *out, size_t cap) {
    if (!device_id || device_id[0] == '\0' || !out || cap == 0) return -1;
    int n = snprintf(out, cap, "data/devices/%s/password.conf", device_id);
    return (n < 0 || (size_t)n >= cap) ? -1 : 0;
}

int password_store_save(const char *path, const char *password) {
    if (!path || path[0] == '\0' || !password || password[0] == '\0') return -1;
    if (settings_make_parent_dirs(path) != 0) return -1;

    char tmp[512];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) return -1;

    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return -1;
    FILE *f = fdopen(fd, "w");
    if (!f) {
        close(fd);
        remove(tmp);
        return -1;
    }
    int ok = fprintf(f, PASSWORD_KEY "%s\n", password) > 0 &&
             fflush(f) == 0 &&
             fsync(fd) == 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}

int password_store_load(const char *path, char *out, size_t cap) {
    if (!path || path[0] == '\0' || !out || cap == 0) return PASSWORD_LOAD_ERROR;

    FILE *f = fopen(path, "r");
    if (!f) return errno == ENOENT ? PASSWORD_LOAD_NO_FILE : PASSWORD_LOAD_ERROR;

    char line[PASSWORD_KEY_LEN + MAX_PASSWORD_LEN + 2];
    char *got = fgets(line, sizeof(line), f);
    fclose(f);
    if (!got) return PASSWORD_LOAD_ERROR;

    /* Thieu '\n' nghia la dong bi cat hoac qua dai */
    size_t len = strlen(line);
    if (len == 0 || line[len - 1] != '\n') return PASSWORD_LOAD_ERROR;
    line[--len] = '\0';
    if (strncmp(line, PASSWORD_KEY, PASSWORD_KEY_LEN) != 0) return PASSWORD_LOAD_ERROR;

    const char *password = line + PASSWORD_KEY_LEN;
    len -= PASSWORD_KEY_LEN;
    if (len == 0 || len >= MAX_PASSWORD_LEN || len >= cap) return PASSWORD_LOAD_ERROR;
    memcpy(out, password, len + 1);
    return PASSWORD_LOAD_OK;
}
