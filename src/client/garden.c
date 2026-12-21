#define _POSIX_C_SOURCE 200809L

#include "garden.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct {
    DeviceType type;
    const char *name;
} device_types[] = {{DEVICE_SENSOR, DEV_TYPE_STR_SENSOR},
                    {DEVICE_IRRIGATION, DEV_TYPE_STR_IRRIGATION},
                    {DEVICE_FERTILIZER, DEV_TYPE_STR_FERTILIZER},
                    {DEVICE_LIGHT, DEV_TYPE_STR_LIGHT}};

const char *garden_device_type_name(DeviceType type)
{
    for (size_t i = 0; i < sizeof device_types / sizeof device_types[0]; ++i) {
        if (device_types[i].type == type) {
            return device_types[i].name;
        }
    }
    return NULL;
}

int garden_valid_text(const char *value, size_t capacity)
{
    if (value == NULL || capacity == 0 || *value == '\0') {
        return 0;
    }
    for (size_t i = 0; i < capacity; ++i) {
        unsigned char character = (unsigned char)value[i];
        if (character == '\0') {
            return 1;
        }
        if (character < 32 || character > 126 || character == '|') {
            return 0;
        }
    }
    return 0;
}

static int valid_garden_name(const char *name)
{
    if (name == NULL) {
        return 0;
    }
    size_t length = strnlen(name, sizeof((Garden *)0)->garden_name);
    if (length == 0 || length >= sizeof((Garden *)0)->garden_name || strspn(name, " ") == length) {
        return 0;
    }
    for (size_t i = 0; i < length; ++i) {
        unsigned char character = (unsigned char)name[i];
        if (character < 32 || character == 127 || character == '|') {
            return 0;
        }
    }
    return 1;
}

int garden_device_record(DeviceRecord *record, const char *id, const char *type, const char *name,
                         const char *address, const char *port)
{
    struct in_addr ip;
    if (type == NULL || !garden_valid_text(id, sizeof record->device_id) ||
        strchr(id, ',') != NULL || !garden_valid_text(name, sizeof record->device_name) ||
        !garden_valid_text(address, sizeof record->ip_address) ||
        inet_pton(AF_INET, address, &ip) != 1 || !garden_valid_text(port, 6) ||
        strspn(port, "0123456789") != strlen(port)) {
        return -1;
    }
    long port_number = strtol(port, NULL, 10);
    if (port_number < 1 || port_number > 65535) {
        return -1;
    }
    for (size_t i = 0; i < sizeof device_types / sizeof device_types[0]; ++i) {
        if (strcmp(type, device_types[i].name) == 0) {
            memset(record, 0, sizeof *record);
            strcpy(record->device_id, id);
            strcpy(record->device_name, name);
            strcpy(record->ip_address, address);
            record->type = device_types[i].type;
            record->tcp_port = (int)port_number;
            return 0;
        }
    }
    return -1;
}

static int garden_id_exists(const GardenManager *manager, const char *id)
{
    for (size_t i = 0; i < manager->garden_count; ++i) {
        if (strcmp(manager->gardens[i].garden_id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

DeviceRecord *garden_find_device(const GardenManager *manager, const char *id, const Garden **owner)
{
    for (size_t i = 0; i < manager->garden_count; ++i) {
        const Garden *garden = &manager->gardens[i];
        for (size_t j = 0; j < garden->device_count; ++j) {
            if (strcmp(garden->devices[j].device_id, id) == 0) {
                if (owner) {
                    *owner = garden;
                }
                return (DeviceRecord *)&garden->devices[j];
            }
        }
    }
    return NULL;
}

int garden_create(GardenManager *manager, const char *name)
{
    if (!valid_garden_name(name)) {
        return EINVAL;
    }
    if (manager->garden_count == MAX_GARDENS) {
        return ENOSPC;
    }
    Garden *garden = &manager->gardens[manager->garden_count];
    memset(garden, 0, sizeof *garden);
    unsigned int serial = 1;
    do {
        snprintf(garden->garden_id, sizeof garden->garden_id, "G%03u", serial++);
    } while (garden_id_exists(manager, garden->garden_id));
    strcpy(garden->garden_name, name);
    ++manager->garden_count;
    return 0;
}

int garden_rename(GardenManager *manager, size_t index, const char *name)
{
    if (index >= manager->garden_count || !valid_garden_name(name)) {
        return EINVAL;
    }
    strcpy(manager->gardens[index].garden_name, name);
    return 0;
}

int garden_remove(GardenManager *manager, size_t index)
{
    if (index >= manager->garden_count) {
        return EINVAL;
    }
    --manager->garden_count;
    memmove(&manager->gardens[index], &manager->gardens[index + 1],
            (manager->garden_count - index) * sizeof manager->gardens[0]);
    return 0;
}

int garden_add_device(GardenManager *manager, size_t index, const DeviceRecord *device)
{
    if (index >= manager->garden_count) {
        return EINVAL;
    }
    const char *type = garden_device_type_name(device->type);
    char port[16];
    DeviceRecord checked;
    snprintf(port, sizeof port, "%d", device->tcp_port);
    if (type == NULL || garden_device_record(&checked, device->device_id, type, device->device_name,
                                             device->ip_address, port) != 0) {
        return EINVAL;
    }

    Garden *garden = &manager->gardens[index];
    if (garden->device_count == MAX_DEVICES_PER_GARDEN) {
        return ENOSPC;
    }
    if (garden_find_device(manager, checked.device_id, NULL)) {
        return EEXIST;
    }
    if (checked.type == DEVICE_SENSOR) {
        for (size_t i = 0; i < garden->device_count; ++i) {
            if (garden->devices[i].type == DEVICE_SENSOR) {
                return EBUSY;
            }
        }
    }
    garden->devices[garden->device_count++] = checked;
    return 0;
}

int garden_remove_device(GardenManager *manager, size_t index, size_t device)
{
    if (index >= manager->garden_count || device >= manager->gardens[index].device_count) {
        return EINVAL;
    }
    Garden *garden = &manager->gardens[index];
    --garden->device_count;
    memmove(&garden->devices[device], &garden->devices[device + 1],
            (garden->device_count - device) * sizeof garden->devices[0]);
    return 0;
}

int garden_import(GardenManager *manager, const Garden *garden)
{
    if (!garden_valid_text(garden->garden_id, sizeof garden->garden_id) ||
        !valid_garden_name(garden->garden_name) || garden->device_count > MAX_DEVICES_PER_GARDEN) {
        return EINVAL;
    }
    if (manager->garden_count == MAX_GARDENS) {
        return ENOSPC;
    }
    if (garden_id_exists(manager, garden->garden_id)) {
        return EEXIST;
    }
    size_t index = manager->garden_count++;
    Garden *destination = &manager->gardens[index];
    strcpy(destination->garden_id, garden->garden_id);
    strcpy(destination->garden_name, garden->garden_name);
    destination->device_count = 0;
    for (size_t i = 0; i < garden->device_count; ++i) {
        int error = garden_add_device(manager, index, &garden->devices[i]);
        if (error != 0) {
            --manager->garden_count;
            return error;
        }
    }
    return 0;
}
