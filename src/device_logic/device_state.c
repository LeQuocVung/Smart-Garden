#include "device_state.h"
#include <pthread.h>

static DeviceState g_state;
static pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;

void device_state_init(void) {
    pthread_mutex_lock(&state_mutex);
    g_state.power_on = 0;
    pthread_mutex_unlock(&state_mutex);
}

void device_state_set_power(int enabled) {
    pthread_mutex_lock(&state_mutex);
    g_state.power_on = enabled;
    pthread_mutex_unlock(&state_mutex);
}

int device_state_get_power(void) {
    pthread_mutex_lock(&state_mutex);
    int ret = g_state.power_on;
    pthread_mutex_unlock(&state_mutex);
    return ret;
}