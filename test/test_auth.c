#include "../include/auth.h"

#include <assert.h>
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int is_valid_hex_token(const char *tok) {
    if (!tok) return 0;
    size_t len = strlen(tok);
    if (len != (MAX_TOKEN_LEN - 1)) return 0; /* 64 hex chars */
    for (size_t i = 0; i < len; i++) {
        if (!isxdigit((unsigned char)tok[i])) {
            return 0;
        }
    }
    return 1;
}

static void extract_token_from_auth_ok(const char *resp, char *tok_out, size_t cap) {
    /* Format: AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name> */
    char copy[512];
    snprintf(copy, sizeof(copy), "%s", resp);

    char *saveptr = NULL;
    char *p0 = strtok_r(copy, "|", &saveptr); /* AUTH_OK */
    char *p1 = strtok_r(NULL, "|", &saveptr); /* version */
    char *p2 = strtok_r(NULL, "|", &saveptr); /* device_id */
    char *p3 = strtok_r(NULL, "|", &saveptr); /* token */

    assert(p0 != NULL && strcmp(p0, RESP_AUTH_OK) == 0);
    assert(p1 != NULL && p2 != NULL && p3 != NULL);
    snprintf(tok_out, cap, "%s", p3);
}

static void test_create_and_destroy_boundaries(void) {
    char max_pw[MAX_PASSWORD_LEN];
    char too_long_pw[MAX_PASSWORD_LEN + 1];

    memset(max_pw, 'a', MAX_PASSWORD_LEN - 1);
    max_pw[MAX_PASSWORD_LEN - 1] = '\0';

    memset(too_long_pw, 'b', MAX_PASSWORD_LEN);
    too_long_pw[MAX_PASSWORD_LEN] = '\0';

    assert(auth_manager_create(NULL) == NULL);
    assert(auth_manager_create("") == NULL);
    assert(auth_manager_create(too_long_pw) == NULL);

    AuthManager *mgr = auth_manager_create(max_pw);
    assert(mgr != NULL);
    auth_manager_destroy(mgr);
    auth_manager_destroy(NULL); /* Không được crash */
}

static void test_hello_empty_args_busy_and_token_validation(void) {
    AuthManager *mgr = auth_manager_create("123456");
    assert(mgr != NULL);

    char resp[512];
    char max_app_id[MAX_APP_ID_LEN];
    char over_app_id[MAX_APP_ID_LEN + 1];
    memset(max_app_id, 'X', MAX_APP_ID_LEN - 1);
    max_app_id[MAX_APP_ID_LEN - 1] = '\0';
    memset(over_app_id, 'Y', MAX_APP_ID_LEN);
    over_app_id[MAX_APP_ID_LEN] = '\0';

    /* Đầu vào NULL / fd âm / response_size == 0 */
    assert(auth_handle_hello(NULL, 10, "APP-1", "123456", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, -1, "APP-1", "123456", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, NULL, "123456", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", NULL, "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", NULL, "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", NULL, "Soil", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", "SENSOR", NULL, resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", "SENSOR", "Soil", NULL, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", "SENSOR", "Soil", resp, 0) == -1);

    /* Từng tham số chuỗi rỗng */
    assert(auth_handle_hello(mgr, 10, "", "123456", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    assert(auth_handle_hello(mgr, 10, "APP-1", "", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", "", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    assert(auth_handle_hello(mgr, 10, "APP-1", "123456", "DEV-S01", "SENSOR", "", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    /* app_id vượt độ dài tối đa */
    assert(auth_handle_hello(mgr, 10, over_app_id, "123456", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    /* Sai password */
    assert(auth_handle_hello(mgr, 10, max_app_id, "wrongpw", "DEV-S01", "SENSOR", "Soil", resp, sizeof(resp)) == -1);
    assert(strncmp(resp, RESP_AUTH_FAIL, strlen(RESP_AUTH_FAIL)) == 0);

    /* Đăng nhập thành công trên fd = 10 với app_id độ dài biên */
    assert(auth_handle_hello(mgr, 10, max_app_id, "123456", "DEV-S01", DEV_TYPE_STR_SENSOR, "Soil", resp, sizeof(resp)) == 0);
    char token1[MAX_TOKEN_LEN];
    extract_token_from_auth_ok(resp, token1, sizeof(token1));
    assert(is_valid_hex_token(token1));

    /* Client khác (fd = 11) kết nối khi thiết bị đang có session -> DEVICE_BUSY (-2) */
    assert(auth_handle_hello(mgr, 11, "APP-2", "123456", "DEV-S01", DEV_TYPE_STR_SENSOR, "Soil", resp, sizeof(resp)) == -2);
    assert(strstr(resp, ERR_STR_DEVICE_BUSY) != NULL);

    /* Token hợp lệ cho fd = 10, không hợp lệ cho fd = 11 hoặc token sai */
    assert(auth_validate_token(mgr, 10, token1) == 0);
    assert(auth_validate_token(mgr, 11, token1) == -1);
    assert(auth_validate_token(mgr, 10, "0000") == -1);
    assert(auth_validate_token(mgr, 10, "") == -1);
    assert(auth_validate_token(mgr, 10, NULL) == -1);
    assert(auth_validate_token(mgr, -1, token1) == -1);
    assert(auth_validate_token(NULL, 10, token1) == -1);

    /* Touch session an toàn */
    auth_touch_session(mgr, 10);
    auth_touch_session(mgr, 11);
    auth_touch_session(mgr, -1);
    auth_touch_session(NULL, 10);

    auth_manager_destroy(mgr);
}

static void test_revoke_and_change_password(void) {
    AuthManager *mgr = auth_manager_create("oldpass");
    assert(mgr != NULL);

    char resp[512];
    char token1[MAX_TOKEN_LEN];
    assert(auth_handle_hello(mgr, 20, "APP-1", "oldpass", "DEV-I01", DEV_TYPE_STR_IRRIGATION, "Pump", resp, sizeof(resp)) == 0);
    extract_token_from_auth_ok(resp, token1, sizeof(token1));

    /* Revoke sai fd hoặc NULL không ảnh hưởng fd = 20 */
    auth_revoke_by_fd(mgr, 99);
    auth_revoke_by_fd(mgr, -1);
    auth_revoke_by_fd(NULL, 20);
    assert(auth_validate_token(mgr, 20, token1) == 0);

    /* Đổi mật khẩu: tham số NULL / rỗng / sai token / sai old_password / độ dài biên */
    assert(auth_change_password(NULL, 20, token1, "oldpass", "newpass") == -1);
    assert(auth_change_password(mgr, -1, token1, "oldpass", "newpass") == -1);
    assert(auth_change_password(mgr, 20, NULL, "oldpass", "newpass") == -1);
    assert(auth_change_password(mgr, 20, token1, NULL, "newpass") == -1);
    assert(auth_change_password(mgr, 20, token1, "oldpass", NULL) == -1);

    assert(auth_change_password(mgr, 20, "", "oldpass", "newpass") == -2);
    assert(auth_change_password(mgr, 20, "bad_token", "oldpass", "newpass") == -2);
    assert(auth_change_password(mgr, 20, token1, "", "newpass") == -1);
    assert(auth_change_password(mgr, 20, token1, "wrong_old", "newpass") == -1);
    assert(auth_change_password(mgr, 20, token1, "oldpass", "") == -1);

    char too_long_new[MAX_PASSWORD_LEN + 1];
    char max_ok_new[MAX_PASSWORD_LEN];
    memset(too_long_new, 'Z', MAX_PASSWORD_LEN);
    too_long_new[MAX_PASSWORD_LEN] = '\0';
    memset(max_ok_new, 'W', MAX_PASSWORD_LEN - 1);
    max_ok_new[MAX_PASSWORD_LEN - 1] = '\0';

    assert(auth_change_password(mgr, 20, token1, "oldpass", too_long_new) == -1);
    assert(auth_validate_token(mgr, 20, token1) == 0);

    /* Đổi mật khẩu thành công với độ dài biên hợp lệ -> 0, token cũ bị thu hồi */
    assert(auth_change_password(mgr, 20, token1, "oldpass", max_ok_new) == 0);
    assert(auth_validate_token(mgr, 20, token1) == -1);

    /* Mật khẩu cũ không dùng được nữa, mật khẩu mới dùng được */
    assert(auth_handle_hello(mgr, 20, "APP-1", "oldpass", "DEV-I01", DEV_TYPE_STR_IRRIGATION, "Pump", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 20, "APP-1", max_ok_new, "DEV-I01", DEV_TYPE_STR_IRRIGATION, "Pump", resp, sizeof(resp)) == 0);

    char token2[MAX_TOKEN_LEN];
    extract_token_from_auth_ok(resp, token2, sizeof(token2));
    assert(strcmp(token1, token2) != 0);
    assert(auth_validate_token(mgr, 20, token2) == 0);

    /* Revoke all xóa phiên */
    auth_revoke_all(NULL);
    auth_revoke_all(mgr);
    assert(auth_validate_token(mgr, 20, token2) == -1);

    auth_manager_destroy(mgr);
}

static void test_session_expiration_and_touch_refresh(void) {
    AuthManager *mgr = auth_manager_create("123456");
    assert(mgr != NULL);

    char resp[512];
    assert(auth_handle_hello(mgr, 30, "APP-1", "123456", "DEV-L01", DEV_TYPE_STR_LIGHT, "Light", resp, sizeof(resp)) == 0);

    /* Ngưỡng không dương / NULL / sai fd -> trả 0 */
    assert(auth_is_session_expired(NULL, 30, 1) == 0);
    assert(auth_is_session_expired(mgr, -1, 1) == 0);
    assert(auth_is_session_expired(mgr, 30, 0) == 0);
    assert(auth_is_session_expired(mgr, 30, -5) == 0);
    assert(auth_is_session_expired(mgr, 31, 1) == 0);

    /* Chưa quá 10 giây -> chưa hết hạn */
    assert(auth_is_session_expired(mgr, 30, 10) == 0);

    /* Chờ 1 giây, touch làm mới mốc thời gian, kiểm tra chưa hết hạn với ngưỡng 2s */
    sleep(1);
    auth_touch_session(mgr, 30);
    assert(auth_is_session_expired(mgr, 30, 2) == 0);

    /* Chờ vượt 2 giây -> hết hạn (1) */
    sleep(2);
    assert(auth_is_session_expired(mgr, 30, 2) == 1);

    auth_manager_destroy(mgr);
}

typedef struct {
    AuthManager *mgr;
    int fd;
    const char *token;
    int iterations;
} StressArg;

static void *worker_validate_and_touch(void *arg) {
    StressArg *s = (StressArg *)arg;
    for (int i = 0; i < s->iterations; i++) {
        (void)auth_validate_token(s->mgr, s->fd, s->token);
        auth_touch_session(s->mgr, s->fd);
        (void)auth_is_session_expired(s->mgr, s->fd, 60);
    }
    return NULL;
}

static void test_advanced_fd_reuse_and_multithread(void) {
    AuthManager *mgr = auth_manager_create("initpw");
    assert(mgr != NULL);

    char resp[512];
    char tok_a[MAX_TOKEN_LEN];
    char tok_b[MAX_TOKEN_LEN];

    /* Tái sử dụng cùng client_fd = 42 sau khi revoke */
    assert(auth_handle_hello(mgr, 42, "APP-A", "initpw", "DEV-S01",
                             DEV_TYPE_STR_SENSOR, "Soil", resp, sizeof(resp)) == 0);
    extract_token_from_auth_ok(resp, tok_a, sizeof(tok_a));
    assert(auth_validate_token(mgr, 42, tok_a) == 0);

    auth_revoke_by_fd(mgr, 42);
    assert(auth_validate_token(mgr, 42, tok_a) == -1);

    assert(auth_handle_hello(mgr, 42, "APP-B", "initpw", "DEV-S01",
                             DEV_TYPE_STR_SENSOR, "Soil", resp, sizeof(resp)) == 0);
    extract_token_from_auth_ok(resp, tok_b, sizeof(tok_b));
    assert(auth_validate_token(mgr, 42, tok_b) == 0);

    /* Nhiều thread đồng thời validate / touch / check expired */
    pthread_t threads[4];
    StressArg args[4];
    for (int i = 0; i < 4; i++) {
        args[i].mgr = mgr;
        args[i].fd = 42;
        args[i].token = tok_b;
        args[i].iterations = 500;
        assert(pthread_create(&threads[i], NULL, worker_validate_and_touch, &args[i]) == 0);
    }
    for (int i = 0; i < 4; i++) {
        assert(pthread_join(threads[i], NULL) == 0);
    }
    assert(auth_validate_token(mgr, 42, tok_b) == 0);

    auth_manager_destroy(mgr);
}

typedef struct {
    int rc;
    int calls;
    char saved[MAX_PASSWORD_LEN];
} SaverCtx;

static int fake_saver(const char *new_password, void *userdata) {
    SaverCtx *ctx = userdata;
    ctx->calls++;
    if (ctx->rc == 0) snprintf(ctx->saved, sizeof(ctx->saved), "%s", new_password);
    return ctx->rc;
}

static void test_password_saver(void) {
    char resp[256], tok[MAX_TOKEN_LEN];
    SaverCtx ctx = {.rc = -1};
    AuthManager *mgr = auth_manager_create("oldpass");
    assert(mgr != NULL);
    auth_set_password_saver(NULL, fake_saver, &ctx);
    auth_set_password_saver(mgr, fake_saver, &ctx);
    assert(auth_handle_hello(mgr, 5, "APP", "oldpass", "D1", "LIGHT", "N", resp, sizeof(resp)) == 0);
    extract_token_from_auth_ok(resp, tok, sizeof(tok));

    /* Password cu sai: khong ghi gi */
    assert(auth_change_password(mgr, 5, tok, "wrong", "newpass") == -1 && ctx.calls == 0);
    /* Luu that bai: giu password va phien cu */
    assert(auth_change_password(mgr, 5, tok, "oldpass", "newpass") == -3 && ctx.calls == 1);
    assert(auth_validate_token(mgr, 5, tok) == 0);
    /* Luu duoc: doi password, thu hoi phien */
    ctx.rc = 0;
    assert(auth_change_password(mgr, 5, tok, "oldpass", "newpass") == 0);
    assert(strcmp(ctx.saved, "newpass") == 0);
    assert(auth_validate_token(mgr, 5, tok) == -1);
    assert(auth_handle_hello(mgr, 6, "APP", "oldpass", "D1", "LIGHT", "N", resp, sizeof(resp)) == -1);
    assert(auth_handle_hello(mgr, 6, "APP", "newpass", "D1", "LIGHT", "N", resp, sizeof(resp)) == 0);
    auth_manager_destroy(mgr);
}

int main(void) {
    test_create_and_destroy_boundaries();
    test_hello_empty_args_busy_and_token_validation();
    test_revoke_and_change_password();
    test_password_saver();
    test_session_expiration_and_touch_refresh();
    test_advanced_fd_reuse_and_multithread();
    printf("All auth tests passed!\n");
    return 0;
}