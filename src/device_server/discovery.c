#include "../../include/discovery.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

struct DiscoveryServer {
    DeviceConfig config;
    const char *dev_type_str;
    uint16_t tcp_port;
    int sock_fd;
    pthread_t thread;
    pthread_mutex_t lock;
    int running;
    int thread_started;
};

static const char *dev_to_str(DeviceType type) {
    switch (type) {
        case DEVICE_SENSOR:
            return DEV_TYPE_STR_SENSOR;
        case DEVICE_IRRIGATION:
            return DEV_TYPE_STR_IRRIGATION;
        case DEVICE_FERTILIZER:
            return DEV_TYPE_STR_FERTILIZER;
        case DEVICE_LIGHT:
            return DEV_TYPE_STR_LIGHT;
        case DEVICE_UNKNOWN:
        default:
            return NULL;
    }
}

static uint16_t tcp_port_for_type(DeviceType type) {
    switch (type) {
        case DEVICE_SENSOR:
            return DEFAULT_PORT_SENSOR;
        case DEVICE_IRRIGATION:
            return DEFAULT_PORT_IRRIGATION;
        case DEVICE_FERTILIZER:
            return DEFAULT_PORT_FERTILIZER;
        case DEVICE_LIGHT:
            return DEFAULT_PORT_LIGHT;
        case DEVICE_UNKNOWN:
        default:
            return 0;
    }
}

static void handle_discovery_datagram(DiscoveryServer *server,
                                        const char *raw_pkt,
                                        size_t pkt_len,
                                        const struct sockaddr_in *addr,
                                        socklen_t addr_len) {
    if (!server || !raw_pkt || !addr || pkt_len == 0 || pkt_len >= DISCOVERY_BUF_SIZE) {
        return;
    }

    char buf[DISCOVERY_BUF_SIZE];
    memcpy(buf, raw_pkt, pkt_len);
    buf[pkt_len] = '\0';
    if (strlen(buf) != pkt_len) {
        return;
    }

    char *parts[MAX_PARSER_PARTS] = {NULL};
    int count = 0;
    if (parser_split(buf, parts, &count) != PROTO_OK) {
        return;
    }

    char app_id[MAX_APP_ID_LEN] = {0};
    if (parser_parse_discover(parts, count, app_id, sizeof(app_id)) != PROTO_OK) {
        return;
    }
    (void)app_id;

    char reply[DISCOVERY_BUF_SIZE] = {0};
    int n = snprintf(reply, sizeof(reply), "%s|%d|%s|%s|%u|%s",
                     RESP_DEVICE,
                     PROTOCOL_VERSION,
                     server->config.device_id,
                     server->dev_type_str,
                     (unsigned)server->tcp_port,
                     server->config.device_name);
    if (n <= 0 || (size_t)n >= sizeof(reply)) {
        return;
    }

    pthread_mutex_lock(&server->lock);
    int active = server->running;
    int fd = server->sock_fd;
    pthread_mutex_unlock(&server->lock);

    if (active == 0 || fd < 0) {
        return;
    }

    while (1) {
        ssize_t sent = sendto(fd, reply, (size_t)n, 0,
                              (const struct sockaddr *)addr, addr_len);
        if (sent > 0) {
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        log_event(server->config.device_id, "DISCOVERY", "SEND_FAILED", strerror(errno));
        break;
    }
}

static void *discovery_thread_main(void *arg) {
    DiscoveryServer *server = (DiscoveryServer *)arg;
    while (1) {
        pthread_mutex_lock(&server->lock);
        int active = server->running;
        int fd = server->sock_fd;
        pthread_mutex_unlock(&server->lock);

        if (active == 0 || fd < 0) {
            break;
        }

        char recv_buf[DISCOVERY_BUF_SIZE];
        struct sockaddr_in addr;
        socklen_t addr_len = sizeof(addr);

        ssize_t n = recvfrom(fd, recv_buf, sizeof(recv_buf) - 1, 0,
                             (struct sockaddr *)&addr, &addr_len);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            log_event(server->config.device_id, "DISCOVERY", "RECV_FAILED", strerror(errno));
            break;
        }
        if (n == 0) {
            continue;
        }

        handle_discovery_datagram(server, recv_buf, (size_t)n, &addr, addr_len);
    }
    return NULL;
}

DiscoveryServer *discovery_start_with_port(DeviceConfig *config, uint16_t custom_tcp_port) {
    if (!config || config->device_id[0] == '\0' || config->device_name[0] == '\0') {
        return NULL;
    }

    const char *type_str = dev_to_str(config->type);
    uint16_t tcp_port = (custom_tcp_port > 0) ? custom_tcp_port : tcp_port_for_type(config->type);
    if (!type_str || tcp_port == 0) {
        return NULL;
    }

    DiscoveryServer *server = calloc(1, sizeof(DiscoveryServer));
    if (!server) {
        return NULL;
    }

    server->config = *config;
    server->dev_type_str = type_str;
    server->tcp_port = tcp_port;
    server->sock_fd = -1;

    if (pthread_mutex_init(&server->lock, NULL) != 0) {
        free(server);
        return NULL;
    }

    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) {
        log_event(server->config.device_id, "DISCOVERY", "SOCKET_FAILED", strerror(errno));
        pthread_mutex_destroy(&server->lock);
        free(server);
        return NULL;
    }

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &opt, sizeof(opt));
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#ifdef SO_REUSEPORT
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
#endif

    struct timeval rcv_timeout;
    rcv_timeout.tv_sec = 0;
    rcv_timeout.tv_usec = 200000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rcv_timeout, sizeof(rcv_timeout));

    struct sockaddr_in saddr;
    memset(&saddr, 0, sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = htonl(INADDR_ANY);
    saddr.sin_port = htons(DISCOVERY_PORT);

    if (bind(fd, (const struct sockaddr *)&saddr, sizeof(saddr)) < 0) {
        log_event(server->config.device_id, "DISCOVERY", "BIND_FAILED", strerror(errno));
        close(fd);
        pthread_mutex_destroy(&server->lock);
        free(server);
        return NULL;
    }

    server->sock_fd = fd;
    server->running = 1;

    if (pthread_create(&server->thread, NULL, discovery_thread_main, server) != 0) {
        log_event(server->config.device_id, "DISCOVERY", "THREAD_FAILED", strerror(errno));
        close(fd);
        server->sock_fd = -1;
        server->running = 0;
        pthread_mutex_destroy(&server->lock);
        free(server);
        return NULL;
    }

    server->thread_started = 1;
    log_event(server->config.device_id, "DISCOVERY", "STARTED", "PORT_37020");
    return server;
}

DiscoveryServer *discovery_start(DeviceConfig *config) {
    return discovery_start_with_port(config, 0);
}

void discovery_stop(DiscoveryServer *server) {
    if (!server) {
        return;
    }

    pthread_mutex_lock(&server->lock);
    server->running = 0;
    int fd = server->sock_fd;
    server->sock_fd = -1;
    pthread_mutex_unlock(&server->lock);

    if (fd >= 0) {
        close(fd);
    }
    if (server->thread_started == 1) {
        pthread_join(server->thread, NULL);
        server->thread_started = 0;
        server->thread = 0;
    }

    log_event(server->config.device_id, "DISCOVERY", "STOPPED", "OK");
    pthread_mutex_destroy(&server->lock);
    free(server);
}