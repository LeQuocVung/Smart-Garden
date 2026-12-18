#define _DEFAULT_SOURCE

#include "storage.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#define GARDENS_PATH "data/gardens.dat"
#define LOCK_PATH "data/.gardens-lock"

static StorageVersion version_of(const struct stat *info)
{
    StorageVersion version = {info->st_dev, info->st_ino, info->st_size, info->st_mtim};
    return version;
}

int storage_changed(const StorageVersion *version)
{
    struct stat info;
    if (stat(GARDENS_PATH, &info) != 0) {
        return errno != ENOENT || version->inode != 0;
    }
    StorageVersion now = version_of(&info);
    return now.device != version->device || now.inode != version->inode ||
           now.size != version->size || now.modified.tv_sec != version->modified.tv_sec ||
           now.modified.tv_nsec != version->modified.tv_nsec;
}

static int read_record(FILE *file, char *line, size_t capacity)
{
    size_t used = 0;
    int invalid = 0;
    int character;
    while ((character = fgetc(file)) != EOF && character != '\n') {
        if (character == '\0' || used == capacity - 1) {
            invalid = 1;
        } else {
            line[used++] = (char)character;
        }
    }
    if (used > 0 && line[used - 1] == '\r') {
        --used;
    }
    line[used] = '\0';
    if (ferror(file) || (character == EOF && used == 0 && !invalid)) {
        return 0;
    }
    return invalid ? -1 : 1;
}

static int parse_garden(char *fields, Garden *garden)
{
    char *name = strchr(fields, '|');
    if (name == NULL) {
        return -1;
    }
    *name++ = '\0';
    if (strlen(fields) >= sizeof garden->garden_id || strlen(name) >= sizeof garden->garden_name) {
        return -1;
    }
    strcpy(garden->garden_id, fields);
    strcpy(garden->garden_name, name);
    return 0;
}

static int parse_device(char *line, Garden *garden)
{
    char *fields[5];
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        fields[i] = line;
        char *separator = strchr(line, '|');
        if ((i < 4) != (separator != NULL)) {
            return -1;
        }
        if (separator != NULL) {
            *separator = '\0';
            line = separator + 1;
        }
    }
    if (garden->device_count == MAX_DEVICES_PER_GARDEN ||
        garden_device_record(&garden->devices[garden->device_count], fields[0], fields[1],
                             fields[2], fields[3], fields[4]) != 0) {
        return -1;
    }
    ++garden->device_count;
    return 0;
}

int storage_load(GardenManager *manager, StorageVersion *version)
{
    memset(version, 0, sizeof *version);
    FILE *file = fopen(GARDENS_PATH, "rb");
    if (file == NULL) {
        return errno == ENOENT ? 0 : -1;
    }
    struct stat info;
    if (fstat(fileno(file), &info) != 0) {
        fclose(file);
        return -1;
    }
    *version = version_of(&info);
    Garden garden;
    char line[512];
    int skipped = 0;
    int inside = 0;
    int valid = 0;
    int status;
    while ((status = read_record(file, line, sizeof line)) != 0) {
        if (status == 1 && strncmp(line, "GARDEN|", 7) == 0) {
            if (inside && skipped < INT_MAX) {
                ++skipped;
            }
            garden.device_count = 0;
            inside = 1;
            valid = parse_garden(line + 7, &garden) == 0;
        } else if (status == 1 && strcmp(line, "END") == 0 && inside) {
            if ((!valid || garden_import(manager, &garden) != 0) && skipped < INT_MAX) {
                ++skipped;
            }
            inside = 0;
        } else if (inside) {
            valid = valid && status == 1 && strncmp(line, "DEVICE|", 7) == 0 &&
                    parse_device(line + 7, &garden) == 0;
        } else if ((status < 0 || line[0] != '\0') && skipped < INT_MAX) {
            ++skipped;
        }
    }
    if (inside && skipped < INT_MAX) {
        ++skipped;
    }
    int failed = ferror(file);
    if (fclose(file) != 0 || failed) {
        errno = EIO;
        return -1;
    }
    return skipped;
}

static int write_gardens(FILE *file, const GardenManager *manager)
{
    for (size_t i = 0; i < manager->garden_count; ++i) {
        const Garden *garden = &manager->gardens[i];
        if (fprintf(file, "GARDEN|%s|%s\n", garden->garden_id, garden->garden_name) < 0) {
            return -1;
        }
        for (size_t j = 0; j < garden->device_count; ++j) {
            const DeviceRecord *device = &garden->devices[j];
            if (fprintf(file, "DEVICE|%s|%s|%s|%s|%d\n", device->device_id,
                        garden_device_type_name(device->type), device->device_name,
                        device->ip_address, device->tcp_port) < 0) {
                return -1;
            }
        }
        if (fputs("END\n", file) == EOF) {
            return -1;
        }
    }
    return 0;
}

static int replace_file(const GardenManager *manager, StorageVersion *version)
{
    char temporary[] = "data/.gardens-XXXXXX";
    int fd = mkstemp(temporary);
    if (fd < 0) {
        return -1;
    }
    int failure = 0;
    FILE *file = fdopen(fd, "w");
    if (file == NULL) {
        failure = errno;
        close(fd);
    } else {
        if (write_gardens(file, manager) != 0 || fflush(file) != 0 || fsync(fd) != 0) {
            failure = errno ? errno : EIO;
        }
        if (fclose(file) != 0 && failure == 0) {
            failure = errno;
        }
    }
    if (failure == 0 && rename(temporary, GARDENS_PATH) == 0) {
        struct stat info;
        if (stat(GARDENS_PATH, &info) == 0) {
            *version = version_of(&info);
        }
        return 0;
    }
    if (failure == 0) {
        failure = errno;
    }
    unlink(temporary);
    errno = failure;
    return -1;
}

int storage_save(const GardenManager *manager, StorageVersion *version)
{
    int lock = open(LOCK_PATH, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lock < 0) {
        return -1;
    }
    int result = -1;
    if (flock(lock, LOCK_EX) == 0) {
        if (storage_changed(version)) {
            errno = ESTALE;
        } else {
            result = replace_file(manager, version);
        }
    }
    int failure = errno;
    close(lock);
    errno = failure;
    return result;
}
