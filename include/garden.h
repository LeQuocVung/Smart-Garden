#ifndef SMART_GARDEN_GARDEN_H
#define SMART_GARDEN_GARDEN_H

#include "protocol.h"

#include <stddef.h>

#define MAX_GARDENS 50
#define MAX_DEVICES_PER_GARDEN 100

typedef struct {
    char device_id[MAX_DEVICE_ID_LEN];
    DeviceType type;
    char device_name[MAX_DEVICE_NAME_LEN];
    char ip_address[16];
    int tcp_port;
} DeviceRecord;

typedef struct {
    char garden_id[16];
    char garden_name[128];
    DeviceRecord devices[MAX_DEVICES_PER_GARDEN];
    size_t device_count;
} Garden;

typedef struct {
    Garden gardens[MAX_GARDENS];
    size_t garden_count;
} GardenManager;

const char *garden_device_type_name(DeviceType type);
int garden_device_record(DeviceRecord *record, const char *id, const char *type, const char *name,
                         const char *address, const char *port);
int garden_valid_text(const char *value, size_t capacity);
int garden_create(GardenManager *manager, const char *name);
int garden_rename(GardenManager *manager, size_t index, const char *name);
int garden_remove(GardenManager *manager, size_t index);
int garden_add_device(GardenManager *manager, size_t index, const DeviceRecord *device);
/* Find a device in any garden. owner may be NULL. */
DeviceRecord *garden_find_device(const GardenManager *manager, const char *id, const Garden **owner);
int garden_remove_device(GardenManager *manager, size_t index, size_t device);
int garden_import(GardenManager *manager, const Garden *garden);

#endif
