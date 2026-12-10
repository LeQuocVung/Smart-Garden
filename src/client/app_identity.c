#define _POSIX_C_SOURCE 200809L

#include "app_identity.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define APP_ID_PATH "data/app_id.conf"

static int read_identity(char output[APP_ID_CAPACITY])
{
    FILE *file = fopen(APP_ID_PATH, "rb");
    char data[APP_ID_CAPACITY + 2];
    if (file == NULL) {
        return -1;
    }

    size_t size = fread(data, 1, sizeof data, file);
    int read_error = ferror(file);
    if (fclose(file) != 0 || read_error) {
        errno = EIO;
        return -1;
    }
    if (size < sizeof data && size > 0 && data[size - 1] == '\n') {
        --size;
        if (size > 0 && data[size - 1] == '\r') {
            --size;
        }
    }
    if (size < 12 || size >= APP_ID_CAPACITY || memcmp(data, "APP-", 4) != 0 ||
        memchr(data, '\0', size) != NULL) {
        errno = EINVAL;
        return -1;
    }
    data[size] = '\0';
    if (strspn(data + 4, "0123456789abcdefABCDEF") != size - 4) {
        errno = EINVAL;
        return -1;
    }
    memcpy(output, data, size + 1);
    return 0;
}

static int generate_identity(char output[APP_ID_CAPACITY])
{
    unsigned char random_bytes[16];
    static const char hex[] = "0123456789ABCDEF";
    FILE *random = fopen("/dev/urandom", "rb");
    if (random == NULL) {
        return -1;
    }
    size_t size = fread(random_bytes, 1, sizeof random_bytes, random);
    if (fclose(random) != 0 || size != sizeof random_bytes) {
        errno = EIO;
        return -1;
    }

    memcpy(output, "APP-", 4);
    for (size_t i = 0; i < sizeof random_bytes; ++i) {
        output[4 + i * 2] = hex[random_bytes[i] >> 4];
        output[5 + i * 2] = hex[random_bytes[i] & 15];
    }
    output[APP_ID_CAPACITY - 1] = '\0';
    return 0;
}

int app_identity_load(char output[APP_ID_CAPACITY])
{
    if (read_identity(output) == 0) {
        return 0;
    }
    if (errno != ENOENT) {
        return -1;
    }
    if (mkdir("data", 0700) != 0 && errno != EEXIST) {
        return -1;
    }

    char candidate[APP_ID_CAPACITY];
    if (generate_identity(candidate) != 0) {
        return -1;
    }
    char temporary[] = "data/.app-id-XXXXXX";
    int fd = mkstemp(temporary);
    if (fd < 0) {
        return -1;
    }

    int failure = 0;
    if (dprintf(fd, "%s\n", candidate) < 0 || fsync(fd) != 0) {
        failure = errno;
    }
    if (close(fd) != 0 && failure == 0) {
        failure = errno;
    }
    /* Publish complete contents without overwriting a concurrent first run. */
    if (failure == 0 && link(temporary, APP_ID_PATH) != 0) {
        failure = errno;
    }
    unlink(temporary);
    if (failure != 0 && failure != EEXIST) {
        errno = failure;
        return -1;
    }
    return read_identity(output);
}
