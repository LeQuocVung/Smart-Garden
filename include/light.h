#ifndef LIGHT_H
#define LIGHT_H

#include <time.h>
#include "protocol.h"

#define MAX_POWER_WATT 100000.0

typedef struct {
    int start_hour;
    int start_minute;
    int end_hour;
    int end_minute;
    int schedule_enabled;
    double power_watt;
} LightConfig;

typedef struct {
    int power_on;
    int light_on;
    
    time_t manual_override_until;
    
    LightConfig config;
} LightDevice;

int light_init(void);
int light_get_info(char *buffer, size_t capacity);
int light_set_param(const char *key, const char *value);
int light_manual(const char *action);
int light_update(void);
int light_set_power(int enabled);
int light_export_params(char *buffer, size_t capacity);

#endif // LIGHT_H