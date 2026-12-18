#ifndef SMART_GARDEN_DISCOVERY_CLIENT_H
#define SMART_GARDEN_DISCOVERY_CLIENT_H

#include "garden.h"

/* Returns the number of distinct devices, or -1 with errno set on failure. */
int discover_devices(const char *app_id, const char *broadcast_address, DeviceRecord *out,
                     size_t capacity);

#endif
