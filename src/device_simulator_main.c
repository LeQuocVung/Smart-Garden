#include "device_config.h"
#include "device_server.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static volatile sig_atomic_t g_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static DeviceType parse_type(const char *s) {
    if (!s) return DEVICE_UNKNOWN;
    if (strcasecmp(s, DEV_TYPE_STR_SENSOR) == 0)     return DEVICE_SENSOR;
    if (strcasecmp(s, DEV_TYPE_STR_IRRIGATION) == 0) return DEVICE_IRRIGATION;
    if (strcasecmp(s, DEV_TYPE_STR_FERTILIZER) == 0) return DEVICE_FERTILIZER;
    if (strcasecmp(s, DEV_TYPE_STR_LIGHT) == 0)      return DEVICE_LIGHT;
    return DEVICE_UNKNOWN;
}

static int is_positive_port(const char *s, int *out_port) {
    if (!s || s[0] == '\0') return 0;
    char *end = NULL;
    long p = strtol(s, &end, 10);
    if (end && *end == '\0' && p > 0 && p <= 65535) {
        *out_port = (int)p;
        return 1;
    }
    return 0;
}

static void write_temp_override_conf(const char *path,
                                     const char *id,
                                     const char *name,
                                     int port,
                                     const char *password) {
    FILE *fp = fopen(path, "w");
    if (!fp) return;
    if (id && id[0] != '\0') {
        fprintf(fp, "DEVICE_ID=%s\n", id);
    }
    if (name && name[0] != '\0') {
        fprintf(fp, "DEVICE_NAME=%s\n", name);
    }
    if (port > 0 && port <= 65535) {
        fprintf(fp, "TCP_PORT=%d\n", port);
    }
    if (password && password[0] != '\0') {
        fprintf(fp, "PASSWORD=%s\n", password);
    }
    fclose(fp);
}

int main(int argc, char **argv) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    DeviceConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.type = DEVICE_SENSOR;

    char override_path[128] = {0};

    if (argc >= 2 && argv[1][0] != '\0') {
        DeviceType t1 = parse_type(argv[1]);
        int port1 = 0;

        if (t1 != DEVICE_UNKNOWN) {
            /* Dang: ./device_simulator SENSOR [DEV_ID] [TCP_PORT] [DEV_NAME] [PASSWORD] */
            cfg.type = t1;
            const char *id = (argc >= 3 && argv[2][0] != '\0') ? argv[2] : "DEV-01";
            int port = 0;
            if (argc >= 4 && is_positive_port(argv[3], &port)) {
                /* ok */
            }
            const char *name = (argc >= 5 && argv[4][0] != '\0') ? argv[4] : "Garden-Device";
            const char *pwd  = (argc >= 6 && argv[5][0] != '\0') ? argv[5] : "123456";

            snprintf(override_path, sizeof(override_path), "/tmp/smart_garden_%s_%ld.conf",
                     id, (long)getpid());
            write_temp_override_conf(override_path, id, name, port, pwd);
            snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", override_path);
            snprintf(cfg.runtime_path, sizeof(cfg.runtime_path), "/tmp/smart_garden_rt_%s_%ld.conf",
                     id, (long)getpid());

            if (device_server_start_with_config(&cfg) != 0) {
                fprintf(stderr, "Failed to start device server (%s, id=%s, port=%d)\n",
                        argv[1], id, port);
                if (override_path[0] != '\0') remove(override_path);
                return 1;
            }
        } else if (is_positive_port(argv[1], &port1)) {
            /* Dang: ./device_simulator <PORT> */
            if (device_server_start(port1) != 0) {
                fprintf(stderr, "Failed to start device server on port %d\n", port1);
                return 1;
            }
        } else {
            /* Dang: ./device_simulator <config_file> [TYPE] */
            snprintf(cfg.config_path, sizeof(cfg.config_path), "%s", argv[1]);
            if (argc >= 3) {
                DeviceType t2 = parse_type(argv[2]);
                if (t2 != DEVICE_UNKNOWN) cfg.type = t2;
            }
            if (device_server_start_with_config(&cfg) != 0) {
                fprintf(stderr, "Failed to start device server with config %s\n", cfg.config_path);
                return 1;
            }
        }
    } else {
        if (device_server_start(DEFAULT_PORT_SENSOR) != 0) {
            fprintf(stderr, "Failed to start device server\n");
            return 1;
        }
    }

    while (g_running) {
        sleep(1);
    }

    device_server_stop();
    if (override_path[0] != '\0') {
        remove(override_path);
    }
    return 0;
}