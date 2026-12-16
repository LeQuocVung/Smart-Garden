#define _POSIX_C_SOURCE 200809L
#include "sensor_relay.h"
#include "sensor_snapshot.h"
#include "command_handler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sample_number(const char *data, const char *key, double *number, double maximum)
{
    char value[64];
    return info_value(data, key, value, sizeof value) && client_number(value, number) &&
           *number >= 0 && *number <= maximum;
}

static int read_sample(ClientSession *session, SensorSnapshot *sample, struct timespec *received)
{
    const ClientCommand info = {.type = CLIENT_GET_INFO};
    ClientReply reply;
    if (client_try_request(session, &info, &reply) != CLIENT_OK || reply.type != CLIENT_REPLY_INFO ||
        clock_gettime(CLOCK_MONOTONIC, received) != 0) {
        return 0;
    }

    char valid[4], age[16], boot_id[SAMPLE_ID_LEN];
    unsigned long sequence;
    if (!info_value(reply.data, "SENSOR_DATA_VALID", valid, sizeof valid) || strcmp(valid, "YES") != 0 ||
        !info_value(reply.data, "SAMPLE_ID", sample->sample_id, sizeof sample->sample_id) ||
        snapshot_parse_sample_id(sample->sample_id, boot_id, sizeof boot_id, &sequence) != 0 ||
        !info_value(reply.data, "SAMPLE_AGE_SEC", age, sizeof age) || age[0] == '\0' ||
        strspn(age, "0123456789") != strlen(age)) {
        return 0;
    }
    unsigned long seconds = strtoul(age, NULL, 10);
    if (seconds >= SENSOR_FRESH_SEC) {
        return 0;
    }
    sample->age_sec = (unsigned int)seconds;
    return sample_number(reply.data, INFO_KEY_HUMIDITY, &sample->humidity, HUMIDITY_MAX_PCT) &&
           sample_number(reply.data, INFO_KEY_N, &sample->nitrogen, NPK_MAX_MG_KG) &&
           sample_number(reply.data, INFO_KEY_P, &sample->phosphorus, NPK_MAX_MG_KG) &&
           sample_number(reply.data, INFO_KEY_K, &sample->potassium, NPK_MAX_MG_KG);
}

static void deliver(DeviceManager *manager, const DeviceRecord *device, const SensorSnapshot *sample,
                    const struct timespec *received)
{
    if (device->type != DEVICE_IRRIGATION && device->type != DEVICE_FERTILIZER) {
        return;
    }
    ClientSession *session = device_manager_session(manager, device->device_id, 0);
    if (!session || device_manager_sample_acked(manager, device->device_id, sample->source_id, sample->sample_id)) {
        return;
    }

    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return;
    }
    time_t age = sample->age_sec + (now.tv_sec - received->tv_sec) - (now.tv_nsec < received->tv_nsec);
    if (age < 0 || age >= SENSOR_FRESH_SEC) {
        return;
    }

    char value[MAX_VALUE_LEN];
    int n;
    if (device->type == DEVICE_IRRIGATION) {
        n = snprintf(value, sizeof value, "%s,%s,%u,%g",
                     sample->source_id, sample->sample_id, (unsigned int)age, sample->humidity);
    } else {
        n = snprintf(value, sizeof value, "%s,%s,%u,%g,%g,%g", sample->source_id,
                     sample->sample_id, (unsigned int)age, sample->nitrogen, sample->phosphorus, sample->potassium);
    }
    if (n < 0 || (size_t)n >= sizeof value) {
        return;
    }

    const ClientCommand command = {CLIENT_SET_PARAM, PARAM_SENSOR_SAMPLE, value};
    ClientReply reply;
    if (client_try_request(session, &command, &reply) == CLIENT_OK && reply.type == CLIENT_REPLY_OK &&
        strcmp(reply.data, "SAMPLE_ACCEPTED") == 0) {
        device_manager_ack_sample(manager, device->device_id, sample->source_id, sample->sample_id);
    }
}

static void poll_garden(SensorRelay *relay, const Garden *garden)
{
    const DeviceRecord *source = NULL;
    for (size_t i = 0; i < garden->device_count; ++i) {
        if (garden->devices[i].type == DEVICE_SENSOR) {
            source = &garden->devices[i];
            break;
        }
    }
    if (!source) {
        return;
    }
    ClientSession *session = device_manager_session(relay->devices, source->device_id, 0);
    unsigned long source_generation = session ? client_generation(session) : 0;
    SensorSnapshot sample = {0};
    struct timespec received;
    if (!source_generation || !read_sample(session, &sample, &received)) {
        return;
    }
    strcpy(sample.source_id, source->device_id);
    for (size_t i = 0; i < garden->device_count && !atomic_load(&relay->stop); ++i) {
        if (client_generation(session) != source_generation) {
            break;
        }
        deliver(relay->devices, &garden->devices[i], &sample, &received);
    }
}

static void wait_until(SensorRelay *relay, struct timespec start, int seconds)
{
    start.tv_sec += seconds;
    while (!atomic_load(&relay->stop)) {
        struct timespec now;
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0 || now.tv_sec > start.tv_sec ||
            (now.tv_sec == start.tv_sec && now.tv_nsec >= start.tv_nsec)) {
            break;
        }
        struct timespec pause = {.tv_nsec = 100000000};
        nanosleep(&pause, NULL);
    }
}

static void *poll_worker(void *argument)
{
    SensorRelay *relay = argument;
    while (!atomic_load(&relay->stop)) {
        struct timespec start;
        if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
            break;
        }
        for (size_t i = 0; i < relay->gardens->garden_count && !atomic_load(&relay->stop); ++i) {
            poll_garden(relay, &relay->gardens->gardens[i]);
        }
        wait_until(relay, start, SENSOR_POLL_INTERVAL_SEC);
    }
    return NULL;
}

static void *keepalive_worker(void *argument)
{
    SensorRelay *relay = argument;
    while (!atomic_load(&relay->stop)) {
        struct timespec start;
        if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
            break;
        }
        device_manager_keepalive(relay->devices, &relay->stop);
        wait_until(relay, start, 1);
    }
    return NULL;
}

int sensor_relay_start(SensorRelay *relay, const GardenManager *gardens, DeviceManager *devices)
{
    relay->gardens = gardens;
    relay->devices = devices;
    atomic_init(&relay->stop, 0);
    int error = pthread_create(&relay->poll_thread, NULL, poll_worker, relay);
    if (error) {
        return error;
    }
    error = pthread_create(&relay->keepalive_thread, NULL, keepalive_worker, relay);
    if (error) {
        atomic_store(&relay->stop, 1);
        pthread_join(relay->poll_thread, NULL);
    }
    return error;
}

void sensor_relay_stop(SensorRelay *relay)
{
    atomic_store(&relay->stop, 1);
    pthread_join(relay->poll_thread, NULL);
    pthread_join(relay->keepalive_thread, NULL);
}
