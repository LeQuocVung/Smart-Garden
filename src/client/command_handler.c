#define _POSIX_C_SOURCE 200809L
#include "command_handler.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *client_status_text(ClientStatus status)
{
    static const char *const messages[] = {"OK",
                                           "Device offline. Log in first.",
                                           "Invalid input",
                                           "Cannot connect. Check that the device is running, then scan again.",
                                           "Request timed out. Reconnect before continuing.",
                                           "Invalid protocol response",
                                           "Login rejected: wrong password",
                                           "Device busy: another controller is logged in"};
    return (unsigned)status < sizeof messages / sizeof *messages ? messages[status]
                                                                 : "Unknown error";
}

const char *const *device_parameters(DeviceType type, size_t *count)
{
    static const char *const sensor[] = {PARAM_SAMPLE_INTERVAL_MIN};
    static const char *const pump[] = {PARAM_HMIN, PARAM_HMAX, PARAM_SCHEDULE,
                                       PARAM_WATER_DURATION_SEC, PARAM_AUTO_ENABLED};
    static const char *const feed[] = {PARAM_NMIN,          PARAM_PMIN,   PARAM_KMIN,
                                       PARAM_CONCENTRATION, PARAM_VOLUME, PARAM_AUTO_ENABLED};
    static const char *const light[] = {PARAM_POWER_WATT, PARAM_SCHEDULE, PARAM_SCHEDULE_ENABLED};
    switch (type) {
    case DEVICE_SENSOR:
        *count = sizeof sensor / sizeof *sensor;
        return sensor;
    case DEVICE_IRRIGATION:
        *count = sizeof pump / sizeof *pump;
        return pump;
    case DEVICE_FERTILIZER:
        *count = sizeof feed / sizeof *feed;
        return feed;
    case DEVICE_LIGHT:
        *count = sizeof light / sizeof *light;
        return light;
    default:
        *count = 0;
        return NULL;
    }
}

int client_number(const char *text, double *out)
{
    if (!*text || strspn(text, "0123456789.eE+-") != strlen(text)) {
        return 0;
    }
    char *end;
    errno = 0;
    *out = strtod(text, &end);
    return errno == 0 && *end == '\0' && isfinite(*out);
}

static int minute_of_day(const char *p)
{
    if (strlen(p) < 5 || p[2] != ':' || strspn(p, "0123456789") != 2 ||
        strspn(p + 3, "0123456789") != 2) {
        return -1;
    }
    int hour = (p[0] - '0') * 10 + p[1] - '0';
    int minute = (p[3] - '0') * 10 + p[4] - '0';
    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

static int valid_schedule(DeviceType type, const char *p)
{
    int first = minute_of_day(p);
    if (first < 0) {
        return 0;
    }
    if (type == DEVICE_LIGHT) {
        if (strlen(p) != 11 || p[5] != '-') {
            return 0;
        }
        int last = minute_of_day(p + 6);
        return last >= 0 && first != last;
    }
    for (p += 5; *p; p += 5) {
        if (*p++ != ',' || minute_of_day(p) < 0) {
            return 0;
        }
    }
    return 1;
}

int parameter_valid(DeviceType type, const char *key, const char *value)
{
    size_t count;
    const char *const *keys = device_parameters(type, &count);
    size_t i = 0;
    while (i < count && strcmp(keys[i], key) != 0) {
        ++i;
    }
    if (i == count || !garden_valid_text(value, MAX_PAYLOAD_SIZE + 1)) {
        return 0;
    }
    if (!strcmp(key, PARAM_AUTO_ENABLED) || !strcmp(key, PARAM_SCHEDULE_ENABLED)) {
        return !strcmp(value, VAL_ON) || !strcmp(value, VAL_OFF);
    }
    if (!strcmp(key, PARAM_SCHEDULE)) {
        return valid_schedule(type, value);
    }
    double number;
    if (!client_number(value, &number) || number < 0) {
        return 0;
    }
    if (!strcmp(key, PARAM_HMIN)) {
        return number < 100;
    }
    if (!strcmp(key, PARAM_HMAX)) {
        return number > 0 && number <= 100;
    }
    if (!strcmp(key, PARAM_SAMPLE_INTERVAL_MIN)) {
        return strspn(value, "0123456789") == strlen(value) &&
               number >= MIN_SAMPLE_INTERVAL_MIN && number <= MAX_SAMPLE_INTERVAL_MIN;
    }
    if (!strcmp(key, PARAM_WATER_DURATION_SEC)) {
        return strspn(value, "0123456789") == strlen(value) && number >= 1 && number <= 2147483647;
    }
    /* NMIN, PMIN, KMIN may be 0; CONCENTRATION_G_PER_L, VOLUME_L, POWER_WATT must be > 0. */
    return !strcmp(key, PARAM_NMIN) || !strcmp(key, PARAM_PMIN) || !strcmp(key, PARAM_KMIN) ||
           number > 0;
}

/* Duplicate or empty fields are ambiguous. */
int info_value(const char *data, const char *key, char *out, size_t capacity)
{
    size_t key_len = strlen(key);
    int found = 0;
    while (*data) {
        const char *end = strchr(data, ';');
        size_t length = end ? (size_t)(end - data) : strlen(data);
        const char *equals = memchr(data, '=', length);
        if (!equals || equals == data || equals == data + length - 1) {
            return 0;
        }
        if ((size_t)(equals - data) == key_len && !memcmp(key, data, key_len)) {
            size_t n = length - key_len - 1;
            if (found || n >= capacity) {
                return 0;
            }
            memcpy(out, equals + 1, n);
            out[n] = '\0';
            found = 1;
        }
        if (!end) {
            break;
        }
        data = end + 1;
    }
    return found;
}

void show_command_result(ClientSession *session, const ClientCommand *command)
{
    ClientReply reply;
    ClientStatus status = client_send_request(session, command, &reply);
    if (status != CLIENT_OK) {
        puts(client_status_text(status));
    } else if (reply.type == CLIENT_REPLY_ERROR) {
        printf("%s: %s\n", reply.error_code, reply.data);
    } else if (reply.type == CLIENT_REPLY_INFO) {
        char *field = reply.data;
        while (field) {
            char *next = strchr(field, ';');
            if (next) {
                *next++ = '\0';
            }
            if (!strncmp(field, "CONCENTRATION_G_PER_L=", sizeof("CONCENTRATION_G_PER_L=") - 1)) {
                printf("%s g/L\n", field);
            } else if (!strncmp(field, "VOLUME_L=", sizeof("VOLUME_L=") - 1)) {
                printf("%s L\n", field);
            } else if (!strncmp(field, "FERTILIZER_MASS_G=", sizeof("FERTILIZER_MASS_G=") - 1)) {
                printf("%s g\n", field);
            } else {
                puts(field);
            }
            if (!strncmp(field, "LAST_UPDATE=", 12)) {
                char *end;
                long long seconds = strtoll(field + 12, &end, 10);
                time_t stamp = (time_t)seconds;
                struct tm local;
                char time_text[64];
                if (!*end && localtime_r(&stamp, &local) &&
                    strftime(time_text, sizeof time_text, "%Y-%m-%d %H:%M:%S %Z", &local)) {
                    printf("Local time: %s\n", time_text);
                }
            }
            field = next;
        }
    } else {
        puts(reply.data);
    }
}
