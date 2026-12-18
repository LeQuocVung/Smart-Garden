#include "device_state.h"
#include "logic_clock.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static DeviceState g_state;
static pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;

// Khoa nay la khoa la: khong goi module khac khi dang giu, nen cac module
// co the goi device_state_* trong luc giu khoa cua minh.

void device_state_init(const char *device_id, const char *device_name, DeviceType type) {
    pthread_mutex_lock(&state_mutex);
    memset(&g_state, 0, sizeof(g_state));
    snprintf(g_state.device_id, sizeof(g_state.device_id), "%s", device_id ? device_id : "");
    snprintf(g_state.device_name, sizeof(g_state.device_name), "%s", device_name ? device_name : "");
    g_state.type = type;
    unsigned long long value = 0;
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(&value, sizeof(value), 1, f) != 1) {
        value = ((unsigned long long)time(NULL) << 20) ^ (unsigned long long)getpid();
    }
    if (f) fclose(f);
    snprintf(g_state.run_id, sizeof(g_state.run_id), "%016llx", value);
    pthread_mutex_unlock(&state_mutex);
}

// run_id chi ghi trong device_state_init, truoc khi cac luong khac chay
const char *device_state_run_id(void) {
    return g_state.run_id;
}

int device_state_get(DeviceState *out) {
    if (!out) return -1;
    pthread_mutex_lock(&state_mutex);
    *out = g_state;
    pthread_mutex_unlock(&state_mutex);
    return 0;
}

int device_state_set_power(int enabled) {
    pthread_mutex_lock(&state_mutex);
    int before = g_state.power_on;
    g_state.power_on = enabled ? 1 : 0;
    pthread_mutex_unlock(&state_mutex);
    return before;
}

int device_state_get_power(void) {
    pthread_mutex_lock(&state_mutex);
    int ret = g_state.power_on;
    pthread_mutex_unlock(&state_mutex);
    return ret;
}

time_t device_state_start_override(void) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&state_mutex);
    time_t previous = g_state.manual_override_until;
    g_state.manual_override_until = now + MANUAL_OVERRIDE_SEC; // Moi lenh tinh lai 60s
    pthread_mutex_unlock(&state_mutex);
    return previous;
}

void device_state_restore_override(time_t previous_until) {
    pthread_mutex_lock(&state_mutex);
    g_state.manual_override_until = previous_until;
    pthread_mutex_unlock(&state_mutex);
}

int device_state_override_active(void) {
    time_t now = logic_mono_now();
    pthread_mutex_lock(&state_mutex);
    int active = now < g_state.manual_override_until;
    pthread_mutex_unlock(&state_mutex);
    return active;
}
