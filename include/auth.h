#ifndef AUTH_H
#define AUTH_H

#include "protocol.h"
#include <stddef.h>
#include <time.h>

typedef struct {
    int active;
    char app_id[MAX_APP_ID_LEN];
    char token[MAX_TOKEN_LEN];
    int client_fd;
    struct timespec created_at;
    struct timespec last_active;
} DeviceSession;

typedef struct AuthManager AuthManager;

AuthManager *auth_manager_create(const char *initial_password);

/* Luu password moi ra noi ben vung; tra 0 neu thanh cong */
typedef int (*AuthPasswordSaveFn)(const char *new_password, void *userdata);

/* Dat mot lan truoc khi nhan ket noi. Khong dat thi password chi nam trong bo nho. */
void auth_set_password_saver(AuthManager *manager, AuthPasswordSaveFn save, void *userdata);

void auth_manager_destroy(AuthManager *manager);

int auth_handle_hello(AuthManager *manager, int client_fd, const char *app_id, const char *password, const char *device_id, const char *device_type_str, const char *device_name, char *response, size_t response_size);

int auth_validate_token(AuthManager *manager, int client_fd, const char *token);

void auth_touch_session(AuthManager *manager, int client_fd);

void auth_revoke_by_fd(AuthManager *manager, int client_fd);

void auth_revoke_all(AuthManager *manager);

/* 0: thanh cong; -1: password hoac tham so sai; -2: token sai;
 * -3: luu that bai, giu nguyen password va phien cu */
int auth_change_password(AuthManager *manager, int client_fd, const char *token, const char *old_password, const char *new_password);

int auth_is_session_expired(AuthManager *manager, int client_fd, time_t idle_timeout_sec);

#endif 