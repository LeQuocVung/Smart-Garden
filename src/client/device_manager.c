#include "device_manager.h"

#include <stdlib.h>
#include <string.h>

struct DeviceConnection {
    char id[MAX_DEVICE_ID_LEN];
    DeviceSession session;
    struct DeviceConnection *next;
    char ack_source[MAX_DEVICE_ID_LEN];
    char ack_sample[54];
    unsigned long ack_generation;
};

int device_manager_init(DeviceManager *manager)
{
    manager->head = NULL;
    return pthread_mutex_init(&manager->mutex, NULL);
}

void device_manager_destroy(DeviceManager *manager)
{
    DeviceConnection *connection = manager->head;
    while (connection != NULL) {
        DeviceConnection *next = connection->next;
        client_session_destroy(&connection->session);
        free(connection);
        connection = next;
    }
    manager->head = NULL;
    pthread_mutex_destroy(&manager->mutex);
}

static DeviceConnection *find_connection(DeviceManager *manager, const char *id, int create)
{
    if (!garden_valid_text(id, MAX_DEVICE_ID_LEN)) {
        return NULL;
    }
    pthread_mutex_lock(&manager->mutex);
    DeviceConnection *connection = manager->head;
    while (connection != NULL && strcmp(connection->id, id) != 0) {
        connection = connection->next;
    }
    if (connection == NULL && create) {
        connection = calloc(1, sizeof *connection);
        if (connection != NULL) {
            if (client_session_init(&connection->session) != 0) {
                free(connection);
                connection = NULL;
            } else {
                strcpy(connection->id, id);
                connection->next = manager->head;
                manager->head = connection;
            }
        }
    }
    pthread_mutex_unlock(&manager->mutex);
    return connection;
}

DeviceSession *device_manager_session(DeviceManager *manager, const char *device_id, int create)
{
    DeviceConnection *connection = find_connection(manager, device_id, create);
    return connection == NULL ? NULL : &connection->session;
}

void device_manager_disconnect(DeviceManager *manager, const char *device_id)
{
    DeviceSession *session = device_manager_session(manager, device_id, 0);
    if (session != NULL) {
        disconnect_device(session);
    }
}

void device_manager_keepalive(DeviceManager *manager, const atomic_bool *stop)
{
    pthread_mutex_lock(&manager->mutex);
    DeviceConnection *connection = manager->head;
    pthread_mutex_unlock(&manager->mutex);
    for (; connection != NULL && !atomic_load(stop); connection = connection->next) {
        client_keepalive(&connection->session);
    }
}

int device_manager_sample_acked(DeviceManager *manager, const char *device_id,
                                const char *source_id, const char *sample_id,
                                unsigned long generation)
{
    DeviceConnection *connection = find_connection(manager, device_id, 0);
    return connection != NULL && connection->ack_generation == generation &&
           strcmp(connection->ack_source, source_id) == 0 &&
           strcmp(connection->ack_sample, sample_id) == 0;
}

void device_manager_ack_sample(DeviceManager *manager, const char *device_id, const char *source_id,
                               const char *sample_id, unsigned long generation)
{
    DeviceConnection *connection = find_connection(manager, device_id, 0);
    if (connection != NULL && strlen(source_id) < sizeof connection->ack_source &&
        strlen(sample_id) < sizeof connection->ack_sample) {
        strcpy(connection->ack_source, source_id);
        strcpy(connection->ack_sample, sample_id);
        connection->ack_generation = generation;
    }
}
