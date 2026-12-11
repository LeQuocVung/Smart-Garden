#define _POSIX_C_SOURCE 200809L
#include "sensor_relay.h"
#include "sensor_snapshot.h"
#include "command_handler.h"
#include <stdio.h>
#include <string.h>

static int sample_number(const char *data, const char *key, double *number)
{
    char value[64];
    return info_value(data, key, value, sizeof value) && client_number(value, number) &&
           *number >= 0;
}

/* Sensors report LAST_UPDATE as Unix seconds or HH:MM:SS. Compare it as sent. */
static int valid_last_update(const char *stamp)
{
    size_t digits = strspn(stamp, "0123456789");
    if (digits && stamp[digits] == '\0') {
        return 1;
    }
    return strlen(stamp) == 8 && digits == 2 && stamp[2] == ':' && stamp[5] == ':' &&
           strspn(stamp + 3, "0123456789") == 2 && strspn(stamp + 6, "0123456789") == 2 &&
           strcmp(stamp, "24:00:00") < 0 && stamp[3] < '6' && stamp[6] < '6';
}

static int read_sample(ClientSession *session, SensorSnapshot *sample,
                       char *last_update, size_t capacity)
{
    const ClientCommand info = {.type = CLIENT_GET_INFO};
    ClientReply reply;
    if (client_try_request(session, &info, &reply) != CLIENT_OK || reply.type != CLIENT_REPLY_INFO) {
        return 0;
    }
    return info_value(reply.data, INFO_KEY_LAST_UPDATE, last_update, capacity) &&
           valid_last_update(last_update) &&
           sample_number(reply.data, INFO_KEY_HUMIDITY, &sample->humidity) && sample->humidity <= 100 &&
           sample_number(reply.data, INFO_KEY_N, &sample->nitrogen) &&
           sample_number(reply.data, INFO_KEY_P, &sample->phosphorus) &&
           sample_number(reply.data, INFO_KEY_K, &sample->potassium);
}

static void deliver(DeviceManager *manager, const DeviceRecord *device, const char *source,
                    const char *last_update, const SensorSnapshot *sample)
{
    if (device->type != DEVICE_IRRIGATION && device->type != DEVICE_FERTILIZER) {
        return;
    }
    ClientSession *session = device_manager_session(manager, device->device_id, 0);
    if (!session || device_manager_sample_acked(manager, device->device_id, source, last_update)) {
        return;
    }
    const char *keys[] = {PARAM_SENSOR_N, PARAM_SENSOR_P, PARAM_SENSOR_K};
    double readings[] = {sample->nitrogen, sample->phosphorus, sample->potassium};
    size_t count = 3;
    if (device->type == DEVICE_IRRIGATION) {
        keys[0] = PARAM_SENSOR_HUMIDITY;
        readings[0] = sample->humidity;
        count = 1;
    }
    ClientCommand commands[3];
    char values[3][32];
    for (size_t i = 0; i < count; ++i) {
        int n = snprintf(values[i], sizeof values[i], "%.17g", readings[i]);
        if (n < 0 || (size_t)n >= sizeof values[i]) {
            return;
        }
        commands[i] = (ClientCommand){CLIENT_SET_PARAM, keys[i], values[i]};
    }
    if (client_try_updates(session, commands, count)) {
        device_manager_ack_sample(manager, device->device_id, source, last_update);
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
    char last_update[32];
    SensorSnapshot sample = {0};
    if (!source_generation || !read_sample(session, &sample, last_update, sizeof last_update)) {
        return;
    }
    for (size_t i = 0; i < garden->device_count && !atomic_load(&relay->stop); ++i) {
        if (client_generation(session) != source_generation) {
            break;
        }
        deliver(relay->devices, &garden->devices[i], source->device_id, last_update, &sample);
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
