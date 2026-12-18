#include "../include/auth.h"
#include "../include/device_config.h"
#include "../include/device_logic.h"
#include "../include/dispatcher.h"
#include "../include/protocol.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define RESP_BUF_CAP (MAX_PAYLOAD_SIZE + 1)

static void init_test_logic_with_cfg(DeviceType type, const char *dev_id, const char *dev_name,
                                     const char *cfg_file, const char *runtime_file) {
    unlink(runtime_file);
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.device_id, sizeof(cfg.device_id), "%s", dev_id);
    snprintf(cfg.device_name, sizeof(cfg.device_name), "%s", dev_name);
    cfg.type = type;
    if (cfg_file && cfg_file[0] != '\0') {
        snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", cfg_file);
    } else {
        cfg.config_path[0] = '\0';
    }
    snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "%s", runtime_file);

    int rc = device_logic_init(&cfg);
    assert(rc == 0);
}

static void init_test_logic(DeviceType type, const char *dev_id, const char *dev_name,
                            const char *runtime_file) {
    init_test_logic_with_cfg(type, dev_id, dev_name, NULL, runtime_file);
}

static void extract_token_from_hello_resp(const char *hello_resp, char *out_token, size_t cap) {
    char copy[RESP_BUF_CAP];
    snprintf(copy, sizeof(copy), "%s", hello_resp);

    char *p1 = strchr(copy, '|');
    assert(p1 != NULL);
    char *p2 = strchr(p1 + 1, '|');
    assert(p2 != NULL);
    char *p3 = strchr(p2 + 1, '|');
    assert(p3 != NULL);
    char *p4 = strchr(p3 + 1, '|');
    assert(p4 != NULL);

    *p4 = '\0';
    snprintf(out_token, cap, "%s", p3 + 1);
    assert(out_token[0] != '\0');
}

static void login_client(AuthManager *auth, int fd, const char *app_id, const char *pw,
                         const char *dev_id, const char *type_str, const char *dev_name,
                         char *out_token, size_t token_cap) {
    char hello_resp[RESP_BUF_CAP];
    int rc = auth_handle_hello(auth, fd, app_id, pw, dev_id, type_str, dev_name,
                               hello_resp, sizeof(hello_resp));
    assert(rc == 0);
    assert(strncmp(hello_resp, "AUTH_OK|1|", 10) == 0);
    extract_token_from_hello_resp(hello_resp, out_token, token_cap);
}

static void test_normal_flow(void) {
    printf("[1/3] Chay truong hop binh thuong (Normal flow)...\n");

    const char *dev_id = "DEV-I01";
    const char *type_str = DEV_TYPE_STR_IRRIGATION;
    const char *runtime_file = "/tmp/disp_test_normal_i01.conf";
    int fd = 10;

    init_test_logic(DEVICE_IRRIGATION, dev_id, "Garden-Pump", runtime_file);
    AuthManager *auth = auth_manager_create("123456");
    assert(auth != NULL);

    char token[MAX_TOKEN_LEN];
    login_client(auth, fd, "APP-001", "123456", dev_id, type_str, "Garden-Pump",
                 token, sizeof(token));

    char payload[512];
    char resp[RESP_BUF_CAP];
    int close_session = 0;

    snprintf(payload, sizeof(payload), "GET_INFO|2|%s", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "INFO|2|DEV-I01|IRRIGATION|", 26) == 0);
    assert(close_session == 0);

    snprintf(payload, sizeof(payload), "CONTROL|3|%s|POWER|ON", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strcmp(resp, "OK|3|POWER_CHANGED") == 0);

    snprintf(payload, sizeof(payload), "SET_PARAM|4|%s|HMIN|25", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strcmp(resp, "OK|4|PARAMETER_UPDATED") == 0);

    snprintf(payload, sizeof(payload), "MANUAL|5|%s|PUMP_ON|-", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strcmp(resp, "OK|5|MANUAL_ACTION_COMPLETED") == 0);

    snprintf(payload, sizeof(payload), "GET_INFO|6|%s", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "INFO|6|DEV-I01|IRRIGATION|", 26) == 0);
    assert(strstr(resp, "HMIN=25") != NULL);

    auth_manager_destroy(auth);
    device_logic_cleanup();
    unlink(runtime_file);
    printf("  -> PASS\n");
}

static void test_standard_cases(void) {
    printf("[2/3] Chay truong hop test chuan & cac ma loi...\n");

    const char *dev_id = "DEV-L01";
    const char *type_str = DEV_TYPE_STR_LIGHT;
    const char *runtime_file = "/tmp/disp_test_std_l01.conf";
    int fd = 20;

    init_test_logic(DEVICE_LIGHT, dev_id, "Grow-Light", runtime_file);
    AuthManager *auth = auth_manager_create("secret123");
    assert(auth != NULL);

    char token[MAX_TOKEN_LEN];
    login_client(auth, fd, "APP-002", "secret123", dev_id, type_str, "Grow-Light",
                 token, sizeof(token));

    char payload[512];
    char resp[RESP_BUF_CAP];
    int close_session = 0;

    snprintf(payload, sizeof(payload), "GET_INFO|10|WRONG_TOKEN");
    assert(dispatch_command(auth, fd, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|10|UNAUTHORIZED|", 22) == 0);

    snprintf(payload, sizeof(payload), "GET_INFO|11|%s", token);
    assert(dispatch_command(auth, fd + 99, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|11|UNAUTHORIZED|", 22) == 0);

    snprintf(payload, sizeof(payload), "FOOBAR|12|%s", token);
    assert(dispatch_command(auth, fd, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|12|UNKNOWN_COMMAND|", 25) == 0);

    snprintf(payload, sizeof(payload), "CONTROL|13|%s|POWER", token);
    assert(dispatch_command(auth, fd, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|0|BAD_FORMAT|", 19) == 0);

    snprintf(payload, sizeof(payload), "CONTROL|14|%s|BRIGHTNESS|ON", token);
    assert(dispatch_command(auth, fd, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|14|UNSUPPORTED_COMMAND|", 29) == 0);

    snprintf(payload, sizeof(payload), "CONTROL|15|%s|POWER|MAYBE", token);
    assert(dispatch_command(auth, fd, DEVICE_LIGHT, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|15|INVALID_ARGUMENT|", 26) == 0);

    auth_manager_destroy(auth);
    device_logic_cleanup();
    unlink(runtime_file);
    printf("  -> PASS\n");
}

typedef struct {
    AuthManager *auth;
    int fd;
    char token[MAX_TOKEN_LEN];
    volatile int *stop_flag;
    int iterations;
} WorkerArg;

static void *thread_update_loop(void *arg) {
    volatile int *stop_flag = (volatile int *)arg;
    struct timespec req = { .tv_sec = 0, .tv_nsec = 2000000L };
    while (!(*stop_flag)) {
        device_logic_update();
        nanosleep(&req, NULL);
    }
    return NULL;
}

static void *thread_dispatch_loop(void *arg) {
    WorkerArg *w = (WorkerArg *)arg;
    char payload[256];
    char resp[RESP_BUF_CAP];
    int close_session = 0;

    for (int i = 0; i < w->iterations; i++) {
        snprintf(payload, sizeof(payload), "GET_INFO|%u|%s", (unsigned)(100 + i), w->token);
        int rc = dispatch_command(w->auth, w->fd, DEVICE_IRRIGATION,
                                  "DEV-I01", DEV_TYPE_STR_IRRIGATION,
                                  payload, resp, sizeof(resp), &close_session);
        assert(rc == 0);
        assert(strncmp(resp, "INFO|", 5) == 0);
    }
    return NULL;
}

static void test_advanced_cases(void) {
    printf("[3/3] Chay truong hop test nang cao (SENSOR_SAMPLE, CHANGE_PASSWORD, Multi-thread)...\n");

    const char *dev_id = "DEV-I01";
    const char *type_str = DEV_TYPE_STR_IRRIGATION;
    const char *cfg_file = "/tmp/disp_test_adv_i01.cfg";
    const char *runtime_file = "/tmp/disp_test_adv_i01.conf";
    int fd = 30;

    FILE *fp = fopen(cfg_file, "w");
    assert(fp != NULL);
    fprintf(fp, "SENSOR_SOURCE_ID=DEV-S01\n");
    fclose(fp);

    init_test_logic_with_cfg(DEVICE_IRRIGATION, dev_id, "Garden-Pump", cfg_file, runtime_file);
    AuthManager *auth = auth_manager_create("init_pass");
    assert(auth != NULL);

    char token[MAX_TOKEN_LEN];
    login_client(auth, fd, "APP-003", "init_pass", dev_id, type_str, "Garden-Pump",
                 token, sizeof(token));

    char payload[512];
    char resp[RESP_BUF_CAP];
    int close_session = 0;

    snprintf(payload, sizeof(payload), "SET_PARAM|20|%s|SENSOR_SAMPLE|DEV-S01,deadbeef.1,5,35.5", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    printf("  DEBUG SAMPLE resp 1 = [%s]\n", resp);
    assert(strcmp(resp, "OK|20|SAMPLE_ACCEPTED") == 0);

    snprintf(payload, sizeof(payload), "SET_PARAM|21|%s|SENSOR_SAMPLE|DEV-S01,deadbeef.1,10,35.5", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    printf("  DEBUG SAMPLE resp 2 = [%s]\n", resp);
    assert(strcmp(resp, "OK|21|SAMPLE_ACCEPTED") == 0);

    /* Nguon dang tat: lenh tay bi tu choi voi INVALID_STATE */
    snprintf(payload, sizeof(payload), "MANUAL|22|%s|PUMP_ON|-", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strcmp(resp, "ERROR|22|INVALID_STATE|Power is off, turn it on first") == 0);

    volatile int stop_flag = 0;
    pthread_t upd_tid;
    pthread_t disp_tid[3];
    WorkerArg w_args[3];

    assert(pthread_create(&upd_tid, NULL, thread_update_loop, (void *)&stop_flag) == 0);
    for (int t = 0; t < 3; t++) {
        w_args[t].auth = auth;
        w_args[t].fd = fd;
        snprintf(w_args[t].token, sizeof(w_args[t].token), "%s", token);
        w_args[t].stop_flag = &stop_flag;
        w_args[t].iterations = 40;
        assert(pthread_create(&disp_tid[t], NULL, thread_dispatch_loop, &w_args[t]) == 0);
    }
    for (int t = 0; t < 3; t++) {
        pthread_join(disp_tid[t], NULL);
    }
    stop_flag = 1;
    pthread_join(upd_tid, NULL);

    snprintf(payload, sizeof(payload), "CHANGE_PASSWORD|30|%s|init_pass|new_pass_99", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strcmp(resp, "OK|30|PASSWORD_CHANGED") == 0);
    assert(close_session == 1);

    close_session = 0;
    snprintf(payload, sizeof(payload), "GET_INFO|31|%s", token);
    assert(dispatch_command(auth, fd, DEVICE_IRRIGATION, dev_id, type_str,
                            payload, resp, sizeof(resp), &close_session) == 0);
    assert(strncmp(resp, "ERROR|31|UNAUTHORIZED|", 22) == 0);

    char new_token[MAX_TOKEN_LEN];
    login_client(auth, fd, "APP-003", "new_pass_99", dev_id, type_str, "Garden-Pump",
                 new_token, sizeof(new_token));
    assert(strcmp(new_token, token) != 0);

    auth_manager_destroy(auth);
    device_logic_cleanup();
    unlink(cfg_file);
    unlink(runtime_file);
    printf("  -> PASS\n");
}

int main(void) {
    test_normal_flow();
    test_standard_cases();
    test_advanced_cases();
    printf("Tat ca bai test dispatcher + device_logic deu PASS!\n");
    return 0;
}