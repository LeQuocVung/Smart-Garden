#ifndef SMART_GARDEN_DEVICE_MANAGER_H
#define SMART_GARDEN_DEVICE_MANAGER_H

#include "tcp_client.h"

#include <stdatomic.h>

typedef struct DeviceConnection DeviceConnection;

typedef struct {
    pthread_mutex_t mutex;
    DeviceConnection *head;
} DeviceManager;

int device_manager_init(DeviceManager *manager);
/* Stop all workers before destruction. Session pointers remain valid until then. */
void device_manager_destroy(DeviceManager *manager);
DeviceSession *device_manager_session(DeviceManager *manager, const char *device_id, int create);
void device_manager_disconnect(DeviceManager *manager, const char *device_id);
void device_manager_keepalive(DeviceManager *manager, const atomic_bool *stop);

/* Relay bookkeeping is owned by the single relay worker. */
int device_manager_sample_acked(DeviceManager *manager, const char *device_id,
                                const char *source_id, const char *sample_id,
                                unsigned long generation);
void device_manager_ack_sample(DeviceManager *manager, const char *device_id, const char *source_id,
                               const char *sample_id, unsigned long generation);

#endif
