#include "../../include/auth.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TOKEN_RAND_BYTES 32

struct AuthManager{
    pthread_mutex_t lock;
    char password[MAX_PASSWORD_LEN];
    DeviceSession deviceSession;
    AuthPasswordSaveFn save_password;
    void *save_userdata;
};

static void monotonic_now(struct timespec *ts){
    if(!ts) return;
    clock_gettime(CLOCK_MONOTONIC, ts);
}

static int generate_hex_token(char *out, size_t out_size){
    if(!out || out_size < (TOKEN_RAND_BYTES*2 + 1)) return -1;
    unsigned char raw[TOKEN_RAND_BYTES];
    int fd = open("/dev/urandom", O_RDONLY);
    if(fd < 0) return -1;
    size_t total = 0;
    while(total < sizeof(raw)){
        ssize_t n = read(fd, raw + total, sizeof(raw) - total);
        if(n < 0){
            if(errno == EINTR) continue;
            close(fd);
            return -1;
        }
        if(n == 0){
            close(fd);
            return -1;
        }
        total = total + (size_t)n;
    }
    close(fd);

    const char hex[] = "abcdef0123456789";
    for(size_t i = 0; i < sizeof(raw); i++){
        out[i*2] = hex[(raw[i] >> 4) & 0x0F];
        out[i*2 + 1] = hex[raw[i] & 0x0F];
    }
    out[TOKEN_RAND_BYTES * 2] = '\0';
    return 0;
}

AuthManager *auth_manager_create(const char *initial_password){
    if(!initial_password || initial_password[0] == '\0') return NULL;
    if(strlen(initial_password) >= MAX_PASSWORD_LEN) return NULL;
    AuthManager *manager = calloc(1, sizeof(*manager));
    if(!manager) return NULL;
    if(pthread_mutex_init(&manager->lock, NULL) != 0){
        free(manager);
        return NULL;
    }
    memcpy(manager->password, initial_password, strlen(initial_password) + 1);
    manager->deviceSession.active = 0;
    manager->deviceSession.client_fd = -1;
    return manager;
}

void auth_set_password_saver(AuthManager *manager, AuthPasswordSaveFn save, void *userdata){
    if(!manager) return;
    pthread_mutex_lock(&manager->lock);
    manager->save_password = save;
    manager->save_userdata = userdata;
    pthread_mutex_unlock(&manager->lock);
}

void auth_manager_destroy(AuthManager *manager){
    if(!manager) return;
    pthread_mutex_lock(&manager->lock);
    memset(manager->password, 0, sizeof(manager->password));
    memset(&manager->deviceSession, 0, sizeof(manager->deviceSession));
    manager->deviceSession.client_fd = -1;
    pthread_mutex_unlock(&manager->lock);
    pthread_mutex_destroy(&manager->lock);
    free(manager);
    manager = NULL;
}

int auth_handle_hello(AuthManager *manager, int client_fd, const char *app_id, const char *password, const char *device_id, const char *device_type_str, const char *device_name, char *response, size_t response_size){
    if(!manager || client_fd < 0 || !app_id || !password || !device_id || !device_type_str || !device_name || !response || response_size == 0) return -1;
    if(strlen(app_id) >= MAX_APP_ID_LEN){
        snprintf(response, response_size, "%s|%d|%s", RESP_AUTH_FAIL, PROTOCOL_VERSION, ERR_STR_INVALID_CREDENTIALS);
        return -1;
    }
    if (app_id[0] == '\0' || password[0] == '\0' || device_id[0] == '\0' || device_type_str[0] == '\0' || device_name[0] == '\0') {
        snprintf(response, response_size, "%s|%d|%s", RESP_AUTH_FAIL, PROTOCOL_VERSION, ERR_STR_INVALID_CREDENTIALS);
        return -1;
    }
    if (strlen(app_id) >= MAX_APP_ID_LEN) {
        snprintf(response, response_size, "%s|%d|%s", RESP_AUTH_FAIL, PROTOCOL_VERSION, ERR_STR_INVALID_CREDENTIALS);
        return -1;
    }
    pthread_mutex_lock(&manager->lock);
    if(manager->deviceSession.active && manager->deviceSession.client_fd != client_fd){
        pthread_mutex_unlock(&manager->lock);
        snprintf(response, response_size, "%s|0|%s|Device already has an active session!", RESP_ERROR, ERR_STR_DEVICE_BUSY);
        return -2;
    }
    if(strcmp(password, manager->password) != 0){
        pthread_mutex_unlock(&manager->lock);
        snprintf(response, response_size, "%s|%d|%s", RESP_AUTH_FAIL, PROTOCOL_VERSION, ERR_STR_INVALID_CREDENTIALS);
        return -1;
    }
    char new_token[MAX_TOKEN_LEN];
    if(generate_hex_token(new_token, sizeof(new_token)) != 0){
        pthread_mutex_unlock(&manager->lock);
        snprintf(response, response_size, "%s|0|%s|Fail to generate token", RESP_ERROR, ERR_STR_INTERNAL_ERROR);
        return -1;
    }
    struct timespec now;
    monotonic_now(&now);
    memset(&manager->deviceSession, 0, sizeof(manager->deviceSession));
    manager->deviceSession.active = 1;
    snprintf(manager->deviceSession.app_id , sizeof(manager->deviceSession.app_id), "%s", app_id);
    snprintf(manager->deviceSession.token, sizeof(manager->deviceSession.token), "%s", new_token);
    manager->deviceSession.client_fd = client_fd;
    manager->deviceSession.created_at = now;
    manager->deviceSession.last_active = now;
    pthread_mutex_unlock(&manager->lock);
    snprintf(response, response_size, "%s|%d|%s|%s|%s|%s", RESP_AUTH_OK, PROTOCOL_VERSION, device_id, new_token, device_type_str, device_name);
    return 0;
}

int auth_validate_token(AuthManager *manager, int client_fd, const char *token){
    if(!manager || client_fd < 0 || !token || token[0] == '\0') return -1;
    pthread_mutex_lock(&manager->lock);
    int ok = (manager->deviceSession.active && manager->deviceSession.client_fd == client_fd && strcmp(manager->deviceSession.token, token) == 0) ? 0 : -1;
    if(ok == 0){
        monotonic_now(&manager->deviceSession.last_active);
    }
    pthread_mutex_unlock(&manager->lock);
    return ok;
}

void auth_touch_session(AuthManager *manager, int client_fd){
    if(!manager || client_fd < 0) return;
    pthread_mutex_lock(&manager->lock);
    if(manager->deviceSession.active && manager->deviceSession.client_fd == client_fd){
        monotonic_now(&manager->deviceSession.last_active);
    }
    pthread_mutex_unlock(&manager->lock);
}

void auth_revoke_by_fd(AuthManager *manager, int client_fd){
    if(!manager || client_fd < 0) return;
    pthread_mutex_lock(&manager->lock);
    if (manager->deviceSession.active && manager->deviceSession.client_fd == client_fd) {
        memset(&manager->deviceSession, 0, sizeof(manager->deviceSession));
        manager->deviceSession.client_fd = -1;
    }
    pthread_mutex_unlock(&manager->lock);
}

void auth_revoke_all(AuthManager *manager){
    if(!manager) return;
    pthread_mutex_lock(&manager->lock);
    memset(&manager->deviceSession, 0, sizeof(manager->deviceSession));
    manager->deviceSession.client_fd = -1;
    pthread_mutex_unlock(&manager->lock);
}

int auth_change_password(AuthManager *manager, int client_fd, const char *token, const char *old_password, const char *new_password){
    if(!manager || client_fd < 0 || !token || !old_password || !new_password) return -1;
    if(old_password[0] == '\0' || new_password[0] == '\0' || strlen(new_password) >= MAX_PASSWORD_LEN) return -1;
    pthread_mutex_lock(&manager->lock);
    if(!manager->deviceSession.active || manager->deviceSession.client_fd != client_fd || strcmp(manager->deviceSession.token, token) != 0){
        pthread_mutex_unlock(&manager->lock);
        return -2;
    }
    if(strcmp(old_password, manager->password) != 0){
        pthread_mutex_unlock(&manager->lock);
        return -1;
    }
    if(manager->save_password && manager->save_password(new_password, manager->save_userdata) != 0){
        pthread_mutex_unlock(&manager->lock);
        return -3;
    }
    memcpy(manager->password, new_password, strlen(new_password) + 1);
    memset(&manager->deviceSession, 0 , sizeof(manager->deviceSession));
    manager->deviceSession.client_fd = -1;
    pthread_mutex_unlock(&manager->lock);
    return 0;
}

int auth_is_session_expired(AuthManager *manager, int client_fd, time_t idle_timeout_sec){
    if(!manager || client_fd < 0 || idle_timeout_sec <= 0) return 0;
    pthread_mutex_lock(&manager->lock);
    int expired = 0;
    if(manager->deviceSession.active && manager->deviceSession.client_fd == client_fd){
        struct timespec now;
        monotonic_now(&now);
        time_t elapsed = now.tv_sec - manager->deviceSession.last_active.tv_sec;
        if(now.tv_nsec < manager->deviceSession.last_active.tv_nsec){
            elapsed = elapsed - 1;
        }
        if(elapsed >= idle_timeout_sec){
            expired = 1;
        }
    }
    pthread_mutex_unlock(&manager->lock);
    return expired;
}