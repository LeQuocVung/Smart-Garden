#include "logger.h"
#include <stdio.h>
#include <time.h>
#include <pthread.h>
#include <string.h>
<<<<<<< HEAD
#include <ctype.h>
#include <sys/stat.h>

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static char g_device_id[64] = "UNKNOWN";

// Device ID dung lam ten file: chi cho phep chu, so, '-' va '_'
static int is_safe_id(const char *id) {
    if (!id || !id[0] || strlen(id) >= sizeof(g_device_id)) return 0;
    for (const char *p = id; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '-' && *p != '_') return 0;
    }
    return 1;
}

static void write_line(const char *device_id, const char *source, const char *event, const char *result) {
    const char *file_id = is_safe_id(device_id) ? device_id : "UNKNOWN";

    // Tao thu muc logs neu chua co
    mkdir("logs", 0755);

    char filename[128];
    snprintf(filename, sizeof(filename), "logs/%s.log", file_id);

    FILE *f = fopen(filename, "a");
    if (f) {
        time_t now = time(NULL);
        struct tm t;
        localtime_r(&now, &t);
        char time_str[32];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &t);

        fprintf(f, "%s | %s | %s | %s | %s\n", time_str, file_id,
                event ? event : "-", source ? source : "-", result ? result : "-");
        fclose(f);
    }
}

void log_event(const char *device_id, const char *source, const char *event, const char *result) {
    pthread_mutex_lock(&log_mutex);
    write_line(device_id, source, event, result);
    pthread_mutex_unlock(&log_mutex);
}

void logger_set_device_id(const char *device_id) {
    pthread_mutex_lock(&log_mutex);
    if (is_safe_id(device_id)) {
        snprintf(g_device_id, sizeof(g_device_id), "%s", device_id);
    }
    pthread_mutex_unlock(&log_mutex);
}

void log_dev(const char *source, const char *event, const char *result) {
    pthread_mutex_lock(&log_mutex);
    write_line(g_device_id, source, event, result);
    pthread_mutex_unlock(&log_mutex);
}
=======
#include <sys/stat.h>

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

void log_event(const char *device_id, const char *source, const char *event, const char *result) {
    pthread_mutex_lock(&log_mutex);
    
    // Tạo thư mục logs nếu chưa có
    //mkdir("logs", 0777); 
    
    char filename[128];
    snprintf(filename, sizeof(filename), "logs/%s.log", device_id);
    
    FILE *f = fopen(filename, "a");
    if (f) {
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        char time_str[32];
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);
        
        fprintf(f, "%s | %s | %s | %s | %s\n", time_str, device_id, event, source, result);
        fclose(f);
    }
    
    pthread_mutex_unlock(&log_mutex);
}
>>>>>>> origin/Hoang1
