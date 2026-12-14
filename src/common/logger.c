#include "logger.h"
#include <stdio.h>
#include <time.h>
#include <pthread.h>
#include <string.h>
#include <sys/stat.h>

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

void log_event(const char *device_id, const char *source, const char *event, const char *result) {
    pthread_mutex_lock(&log_mutex);
    
    // Tạo thư mục logs nếu chưa có
    mkdir("logs", 0755);
    
    char filename[128];
    snprintf(filename, sizeof(filename), "logs/%s.log", device_id);
    
    FILE *f = fopen(filename, "a");
    if (f) {
        time_t now = time(NULL);
        struct tm t;
        localtime_r(&now, &t);
        char time_str[32];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &t);
        
        fprintf(f, "%s | %s | %s | %s | %s\n", time_str, device_id, event, source, result);
        fclose(f);
    }
    
    pthread_mutex_unlock(&log_mutex);
}