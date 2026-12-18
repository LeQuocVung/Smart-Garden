#include "sensor_snapshot.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void snapshot_tracker_init(SampleTracker *tracker) {
    if (!tracker) return;
    memset(tracker, 0, sizeof(*tracker));
}

static int is_valid_device_id(const char *id) {
    if (!id || id[0] == '\0' || strlen(id) >= MAX_DEVICE_ID_LEN) return 0;
    for (const char *p = id; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '-' && *p != '_') return 0;
    }
    return 1;
}

int snapshot_set_source(SampleTracker *tracker, const char *source_id) {
    if (!tracker || !is_valid_device_id(source_id)) return -1;
    if (strcmp(tracker->source_id, source_id) != 0) {
        // Doi nguon: mau cu khong con gia tri
        snapshot_tracker_init(tracker);
        strcpy(tracker->source_id, source_id);
    }
    return 0;
}

int snapshot_parse_sample_id(const char *sample_id, char *boot_id, size_t boot_cap,
                             unsigned long *sequence) {
    if (!sample_id || !boot_id || !sequence) return -1;
    size_t len = strlen(sample_id);
    if (len == 0 || len >= SAMPLE_ID_LEN) return -1;

    const char *dot = strchr(sample_id, '.');
    if (!dot || dot == sample_id) return -1;
    size_t boot_len = (size_t)(dot - sample_id);
    if (boot_len >= boot_cap) return -1;
    for (size_t i = 0; i < boot_len; i++) {
        if (!isxdigit((unsigned char)sample_id[i])) return -1;
    }

    const char *seq = dot + 1;
    if (*seq == '\0') return -1;
    for (const char *p = seq; *p; p++) {
        if (!isdigit((unsigned char)*p)) return -1;
    }
    errno = 0;
    unsigned long value = strtoul(seq, NULL, 10);
    if (errno != 0 || value == 0) return -1;

    memcpy(boot_id, sample_id, boot_len);
    boot_id[boot_len] = '\0';
    *sequence = value;
    return 0;
}

static int in_range(double v, double lo, double hi) {
    return isfinite(v) && v >= lo && v <= hi;
}

int snapshot_accept(SampleTracker *tracker, const SensorSnapshot *sample,
                    int need, time_t now_mono) {
    if (!tracker || !sample || !sample->valid) return -1;
    if (tracker->source_id[0] == '\0') return -4; // Chua co SENSOR_SOURCE_ID
    if (strncmp(sample->source_id, tracker->source_id, MAX_DEVICE_ID_LEN) != 0) return -1;

    char boot_id[SAMPLE_ID_LEN];
    unsigned long sequence;
    if (memchr(sample->sample_id, '\0', SAMPLE_ID_LEN) == NULL) return -1;
    if (snapshot_parse_sample_id(sample->sample_id, boot_id, sizeof(boot_id), &sequence) != 0) {
        return -1;
    }

    // Mau lap hoac mau cu hon mau da nhan trong cung lan chay cua Sensor
    if (tracker->has_sample && strcmp(boot_id, tracker->boot_id) == 0 &&
        sequence <= tracker->sequence) {
        return SNAPSHOT_DUPLICATE;
    }

    if (sample->age_sec >= SENSOR_FRESH_SEC) return -1;
    if ((need & SNAPSHOT_NEED_HUMIDITY) &&
        !in_range(sample->humidity, HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT)) return -1;
    if ((need & SNAPSHOT_NEED_NPK) &&
        (!in_range(sample->nitrogen, NPK_MIN_MG_KG, NPK_MAX_MG_KG) ||
         !in_range(sample->phosphorus, NPK_MIN_MG_KG, NPK_MAX_MG_KG) ||
         !in_range(sample->potassium, NPK_MIN_MG_KG, NPK_MAX_MG_KG))) return -1;

    tracker->has_sample = 1;
    strcpy(tracker->boot_id, boot_id);
    tracker->sequence = sequence;
    strcpy(tracker->sample_id, sample->sample_id);
    tracker->expires_at = now_mono + (time_t)(SENSOR_FRESH_SEC - sample->age_sec);
    return SNAPSHOT_NEW;
}

int snapshot_is_fresh(const SampleTracker *tracker, time_t now_mono) {
    return tracker && tracker->has_sample && now_mono < tracker->expires_at;
}
