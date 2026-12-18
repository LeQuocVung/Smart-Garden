#include "../../include/device_server.h"
#include "../../include/password_store.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define SERVER_WORKERS 4
#define SERVER_QUEUE_CAP 16
#define SERVER_BACKLOG 16
#define DEFAULT_DEVICE_PASSWORD "123456"

typedef struct {
    DeviceConfig cfg;
    char type_str[MAX_KEY_LEN];
    char password[MAX_PASSWORD_LEN];
    char password_path[128];
    uint16_t tcp_port;
    int listen_fd;

    AuthManager *auth;
    DiscoveryServer *discovery;
    WorkerPool *pool;

    pthread_t accept_tid;
    int accept_started;
    pthread_t sched_tid;
    int sched_started;

    pthread_mutex_t lock;
    int stopping;
} DeviceServer;

static DeviceServer *g_srv = NULL;

static uint16_t port_for_type(DeviceType type) {
    switch (type) {
        case DEVICE_SENSOR:     return DEFAULT_PORT_SENSOR;
        case DEVICE_IRRIGATION: return DEFAULT_PORT_IRRIGATION;
        case DEVICE_FERTILIZER: return DEFAULT_PORT_FERTILIZER;
        case DEVICE_LIGHT:      return DEFAULT_PORT_LIGHT;
        case DEVICE_UNKNOWN:
        default:                return 0;
    }
}

static const char *str_for_type(DeviceType type) {
    switch (type) {
        case DEVICE_SENSOR:     return DEV_TYPE_STR_SENSOR;
        case DEVICE_IRRIGATION: return DEV_TYPE_STR_IRRIGATION;
        case DEVICE_FERTILIZER: return DEV_TYPE_STR_FERTILIZER;
        case DEVICE_LIGHT:      return DEV_TYPE_STR_LIGHT;
        case DEVICE_UNKNOWN:
        default:                return NULL;
    }
}

static DeviceType type_from_str(const char *s) {
    if (!s) return DEVICE_UNKNOWN;
    if (strcasecmp(s, DEV_TYPE_STR_SENSOR) == 0)     return DEVICE_SENSOR;
    if (strcasecmp(s, DEV_TYPE_STR_IRRIGATION) == 0) return DEVICE_IRRIGATION;
    if (strcasecmp(s, DEV_TYPE_STR_FERTILIZER) == 0) return DEVICE_FERTILIZER;
    if (strcasecmp(s, DEV_TYPE_STR_LIGHT) == 0)      return DEVICE_LIGHT;
    return DEVICE_UNKNOWN;
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    size_t i = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    if (i > 0) memmove(s, s + i, strlen(s + i) + 1);
}

static void apply_kv_file(DeviceServer *srv, const char *path) {
    if (!srv || !path || path[0] == '\0') return;
    FILE *fp = fopen(path, "r");
    if (!fp) return;

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trim_ws(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line;
        char *v = eq + 1;
        trim_ws(k);
        trim_ws(v);

        if (strcmp(k, "DEVICE_ID") == 0 && v[0] != '\0') {
            snprintf(srv->cfg.device_id, sizeof(srv->cfg.device_id), "%s", v);
        } else if (strcmp(k, "DEVICE_NAME") == 0 && v[0] != '\0') {
            snprintf(srv->cfg.device_name, sizeof(srv->cfg.device_name), "%s", v);
        } else if (strcmp(k, "DEVICE_TYPE") == 0 && v[0] != '\0') {
            DeviceType t = type_from_str(v);
            if (t != DEVICE_UNKNOWN) srv->cfg.type = t;
        } else if (strcmp(k, "TCP_PORT") == 0 && v[0] != '\0') {
            long p = strtol(v, NULL, 10);
            if (p > 0 && p <= 65535) srv->tcp_port = (uint16_t)p;
        } else if (strcmp(k, "PASSWORD") == 0 && v[0] != '\0') {
            snprintf(srv->password, sizeof(srv->password), "%s", v);
        } else if (strcmp(k, "RUNTIME_PATH") == 0 && v[0] != '\0') {
            snprintf(srv->cfg.runtime_path, sizeof(srv->cfg.runtime_path), "%s", v);
        }
    }
    fclose(fp);
}

static void read_server_fields_from_conf(DeviceServer *srv) {
    snprintf(srv->password, sizeof(srv->password), "%s", DEFAULT_DEVICE_PASSWORD);
    apply_kv_file(srv, srv->cfg.config_path);
    apply_kv_file(srv, srv->cfg.runtime_path);
}

/* Password da doi (data/devices/<id>/password.conf) uu tien hon file khoi dong */
static void load_changed_password(DeviceServer *srv) {
    if (password_store_path(srv->cfg.device_id, srv->password_path, sizeof(srv->password_path)) != 0) {
        srv->password_path[0] = '\0';
        return;
    }
    int rc = password_store_load(srv->password_path, srv->password, sizeof(srv->password));
    if (rc == PASSWORD_LOAD_OK) {
        log_event(srv->cfg.device_id, "AUTH", "PASSWORD_LOADED", srv->password_path);
    } else if (rc == PASSWORD_LOAD_ERROR) {
        log_event(srv->cfg.device_id, "AUTH", "PASSWORD_LOAD_FAILED", srv->password_path);
    }
}

static int save_changed_password(const char *new_password, void *userdata) {
    const DeviceServer *srv = (const DeviceServer *)userdata;
    return password_store_save(srv->password_path, new_password);
}

static int is_stopping(DeviceServer *srv) {
    pthread_mutex_lock(&srv->lock);
    int st = srv->stopping;
    pthread_mutex_unlock(&srv->lock);
    return st;
}

static void *scheduler_thread_fn(void *arg) {
    DeviceServer *srv = (DeviceServer *)arg;
    struct timespec ts = { .tv_sec = SCHEDULER_TICK_SEC, .tv_nsec = 0 };
    while (!is_stopping(srv)) {
        device_logic_update();
        nanosleep(&ts, NULL);
    }
    return NULL;
}

static void handle_client(int client_fd, void *userdata) {
    DeviceServer *srv = (DeviceServer *)userdata;
    if (!srv || client_fd < 0) return;

    char req_buf[MAX_PAYLOAD_SIZE + 1];
    char resp_buf[MAX_PAYLOAD_SIZE + 1];

    framing_set_io_timeout(client_fd, HELLO_TIMEOUT_SEC);
    if (recv_frame(client_fd, req_buf, sizeof(req_buf)) != FRAME_OK) {
        log_event(srv->cfg.device_id, "TCP", "HELLO_RECV", "FAIL");
        close(client_fd);
        return;
    }

    char *parts[MAX_PARSER_PARTS] = {NULL};
    int count = 0;
    CommandType cmd = CMD_TYPE_UNKNOWN;
    char app_id[MAX_APP_ID_LEN];
    char password[MAX_PASSWORD_LEN];

    if (parser_split(req_buf, parts, &count) != PROTO_OK || count < 1 ||
        parser_get_cmd(parts[0], &cmd) != PROTO_OK || cmd != CMD_TYPE_HELLO) {
        snprintf(resp_buf, sizeof(resp_buf), "%s|0|%s|Expected HELLO",
                 RESP_ERROR, ERR_STR_BAD_FORMAT);
        log_event(srv->cfg.device_id, "TCP", "HELLO", "BAD_FORMAT_EXPECTED_HELLO");
        framing_set_io_timeout(client_fd, IO_TIMEOUT_SEC);
        send_frame(client_fd, resp_buf);
        close(client_fd);
        return;
    }

    ProtocolErrorCode hrc = parser_parse_hello(parts, count, app_id, sizeof(app_id), password, sizeof(password));
    if (hrc == ERR_UNSUPPORTED_VERSION) {
        snprintf(resp_buf, sizeof(resp_buf), "%s|0|%s|Unsupported protocol version", RESP_ERROR, ERR_STR_UNSUPPORTED_VERSION);
        log_event(srv->cfg.device_id, "TCP", "HELLO", ERR_STR_UNSUPPORTED_VERSION);
        framing_set_io_timeout(client_fd, IO_TIMEOUT_SEC);
        send_frame(client_fd, resp_buf);
        close(client_fd);
        return;
    }
    if (hrc != PROTO_OK) {
        snprintf(resp_buf, sizeof(resp_buf), "%s|0|%s|Invalid HELLO format", RESP_ERROR, ERR_STR_BAD_FORMAT);
        log_event(srv->cfg.device_id, "TCP", "HELLO", ERR_STR_BAD_FORMAT);
        framing_set_io_timeout(client_fd, IO_TIMEOUT_SEC);
        send_frame(client_fd, resp_buf);
        close(client_fd);
        return;
    }

    int auth_rc = auth_handle_hello(srv->auth, client_fd, app_id, password, srv->cfg.device_id, srv->type_str, srv->cfg.device_name, resp_buf, sizeof(resp_buf));
    framing_set_io_timeout(client_fd, IO_TIMEOUT_SEC);
    send_frame(client_fd, resp_buf);
    if (auth_rc != 0) {
        log_event(srv->cfg.device_id, "AUTH", "HELLO", (auth_rc == -2) ? ERR_STR_DEVICE_BUSY : ERR_STR_INVALID_CREDENTIALS);
        close(client_fd);
        return;
    }
    log_event(srv->cfg.device_id, "AUTH", "HELLO", "AUTH_OK");

    int close_now = 0;
    while (!is_stopping(srv)) {
        framing_set_io_timeout(client_fd, SESSION_IDLE_TIMEOUT_SEC);
        int rrc = recv_frame(client_fd, req_buf, sizeof(req_buf));
        if (rrc != FRAME_OK) {
            if (rrc == FRAME_ERR_TIMEOUT) {
                log_event(srv->cfg.device_id, "SESSION", "IDLE_TIMEOUT", "EXPIRED");
            }
            break;
        }

        framing_set_io_timeout(client_fd, IO_TIMEOUT_SEC);
        if (dispatch_command(srv->auth, client_fd, srv->cfg.type, srv->cfg.device_id, srv->type_str, req_buf, resp_buf, sizeof(resp_buf), &close_now) != 0) {
            break;
        }
        if (send_frame(client_fd, resp_buf) != FRAME_OK) {
            break;
        }
        if (close_now) {
            break;
        }
    }

    auth_revoke_by_fd(srv->auth, client_fd);
    close(client_fd);
    log_event(srv->cfg.device_id, "TCP", "SESSION_END", "CLOSED");
}

static int bind_listen_tcp(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        listen(fd, SERVER_BACKLOG) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void *accept_thread_fn(void *arg) {
    DeviceServer *srv = (DeviceServer *)arg;
    while (!is_stopping(srv)) {
        struct sockaddr_in caddr;
        socklen_t clen = sizeof(caddr);
        int cfd = accept(srv->listen_fd, (struct sockaddr *)&caddr, &clen);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (worker_pool_submit(srv->pool, cfd) != 0) {
            close(cfd);
        }
    }
    return NULL;
}

int device_server_start_with_config(const DeviceConfig *init_cfg) {
    if (g_srv != NULL) return -1;

    DeviceServer *srv = calloc(1, sizeof(*srv));
    if (!srv) return -1;
    srv->listen_fd = -1;
    if (pthread_mutex_init(&srv->lock, NULL) != 0) {
        free(srv);
        return -1;
    }

    if (init_cfg) {
        srv->cfg = *init_cfg;
    }
    if (srv->cfg.type == DEVICE_UNKNOWN) {
        srv->cfg.type = DEVICE_SENSOR;
    }
    if (srv->cfg.device_id[0] == '\0') {
        snprintf(srv->cfg.device_id, sizeof(srv->cfg.device_id), "DEV-01");
    }
    if (srv->cfg.device_name[0] == '\0') {
        snprintf(srv->cfg.device_name, sizeof(srv->cfg.device_name), "Garden-Device");
    }
    srv->tcp_port = port_for_type(srv->cfg.type);

    read_server_fields_from_conf(srv);
    if (srv->tcp_port == 0) {
        srv->tcp_port = port_for_type(srv->cfg.type);
    }
    if (srv->cfg.runtime_path[0] == '\0') {
        snprintf(srv->cfg.runtime_path, sizeof(srv->cfg.runtime_path), "data/devices/%s/settings.conf", srv->cfg.device_id);
    }

    const char *tstr = str_for_type(srv->cfg.type);
    if (!tstr) {
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }
    snprintf(srv->type_str, sizeof(srv->type_str), "%s", tstr);

    logger_set_device_id(srv->cfg.device_id);
    if (device_logic_init(&srv->cfg) != 0) {
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }

    load_changed_password(srv);
    srv->auth = auth_manager_create(srv->password);
    if (!srv->auth) {
        device_logic_cleanup();
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }

    auth_set_password_saver(srv->auth, save_changed_password, srv);

    srv->listen_fd = bind_listen_tcp(srv->tcp_port);
    if (srv->listen_fd < 0) {
        auth_manager_destroy(srv->auth);
        device_logic_cleanup();
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }

    srv->pool = worker_pool_create(SERVER_WORKERS, SERVER_QUEUE_CAP, handle_client, srv);
    if (!srv->pool) {
        close(srv->listen_fd);
        auth_manager_destroy(srv->auth);
        device_logic_cleanup();
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }

    srv->discovery = discovery_start_with_port(&srv->cfg, srv->tcp_port);
    if (!srv->discovery) {
        worker_pool_destroy(srv->pool);
        close(srv->listen_fd);
        auth_manager_destroy(srv->auth);
        device_logic_cleanup();
        pthread_mutex_destroy(&srv->lock);
        free(srv);
        return -1;
    }

    g_srv = srv;

    if (pthread_create(&srv->sched_tid, NULL, scheduler_thread_fn, srv) == 0) {
        srv->sched_started = 1;
    }
    if (pthread_create(&srv->accept_tid, NULL, accept_thread_fn, srv) == 0) {
        srv->accept_started = 1;
    }

    log_event(srv->cfg.device_id, "SERVER", "START", srv->type_str);
    return 0;
}

int device_server_start(int tcp_port) {
    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.type = (tcp_port == DEFAULT_PORT_IRRIGATION) ? DEVICE_IRRIGATION :
               (tcp_port == DEFAULT_PORT_FERTILIZER) ? DEVICE_FERTILIZER :
               (tcp_port == DEFAULT_PORT_LIGHT)      ? DEVICE_LIGHT :
                                                       DEVICE_SENSOR;
    if (device_server_start_with_config(&cfg) != 0) return -1;
    if (tcp_port > 0 && g_srv && g_srv->tcp_port != (uint16_t)tcp_port) {
        int new_fd = bind_listen_tcp((uint16_t)tcp_port);
        if (new_fd < 0) {
            device_server_stop();
            return -1;
        }
        close(g_srv->listen_fd);
        g_srv->listen_fd = new_fd;
        g_srv->tcp_port = (uint16_t)tcp_port;

        if (g_srv->discovery) {
            discovery_stop(g_srv->discovery);
            g_srv->discovery = discovery_start_with_port(&g_srv->cfg, g_srv->tcp_port);
            if (!g_srv->discovery) {
                device_server_stop();
                return -1;
            }
        }
    }
    return 0;
}

void device_server_stop(void) {
    DeviceServer *srv = g_srv;
    if (!srv) return;

    pthread_mutex_lock(&srv->lock);
    srv->stopping = 1;
    int lfd = srv->listen_fd;
    srv->listen_fd = -1;
    pthread_mutex_unlock(&srv->lock);

    if (lfd >= 0) {
        shutdown(lfd, SHUT_RDWR);
        close(lfd);
    }
    if (srv->accept_started) {
        pthread_join(srv->accept_tid, NULL);
        srv->accept_started = 0;
    }
    if (srv->sched_started) {
        pthread_join(srv->sched_tid, NULL);
        srv->sched_started = 0;
    }

    if (srv->discovery) {
        discovery_stop(srv->discovery);
        srv->discovery = NULL;
    }
    if (srv->pool) {
        worker_pool_destroy(srv->pool);
        srv->pool = NULL;
    }
    if (srv->auth) {
        auth_revoke_all(srv->auth);
        auth_manager_destroy(srv->auth);
        srv->auth = NULL;
    }

    device_logic_cleanup();
    log_event(srv->cfg.device_id, "SERVER", "STOP", "OK");

    pthread_mutex_destroy(&srv->lock);
    free(srv);
    g_srv = NULL;
}