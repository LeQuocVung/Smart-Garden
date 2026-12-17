#define _DEFAULT_SOURCE

#include "../include/discovery.h"
#include "../include/logger.h"
#include "../include/parser.h"
#include "../include/protocol.h"

#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef DISCOVERY_BUF_SIZE
#define DISCOVERY_BUF_SIZE 512
#endif

#define MAX_DISCOVERED_DEVICES 32

typedef struct {
    char raw[DISCOVERY_BUF_SIZE];
    char version[16];
    char device_id[MAX_DEVICE_ID_LEN];
    char device_type[32];
    char tcp_port[16];
    char device_name[MAX_DEVICE_NAME_LEN];
    char src_ip[INET_ADDRSTRLEN];
    uint16_t src_port;
} DiscoveredDevice;

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, msg) do { \
    if (cond) { \
        g_passed++; \
        printf("[PASS] %s\n", (msg)); \
    } else { \
        g_failed++; \
        fprintf(stderr, "[FAIL] %s (%s:%d)\n", (msg), __FILE__, __LINE__); \
    } \
} while (0)

static void fill_cfg(DeviceConfig *cfg,
                     const char *id,
                     const char *name,
                     DeviceType type) {
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->device_id, sizeof(cfg->device_id), "%s", id);
    snprintf(cfg->device_name, sizeof(cfg->device_name), "%s", name);
    cfg->type = type;
    snprintf(cfg->config_path, sizeof(cfg->config_path), "config/test.conf");
    snprintf(cfg->runtime_path, sizeof(cfg->runtime_path), "data/devices/%s/settings.conf", id);
}

static int open_udp_client(int timeout_ms) {
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) {
        return -1;
    }

    int broadcast = 1;
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    return fd;
}

static int parse_device_reply(const char *raw,
                              const struct sockaddr_in *from,
                              DiscoveredDevice *out) {
    if (!raw || !out) {
        return -1;
    }

    char copy[DISCOVERY_BUF_SIZE];
    size_t len = strlen(raw);
    if (len == 0 || len >= sizeof(copy)) {
        return -1;
    }
    memcpy(copy, raw, len + 1);

    char *parts[MAX_PARSER_PARTS] = {NULL};
    int count = 0;
    if (parser_split(copy, parts, &count) != PROTO_OK || count != 6) {
        return -1;
    }

    if (strcmp(parts[0], RESP_DEVICE) != 0 || strcmp(parts[1], "1") != 0) {
        return -1;
    }

    memset(out, 0, sizeof(*out));
    snprintf(out->raw, sizeof(out->raw), "%s", raw);
    snprintf(out->version, sizeof(out->version), "%s", parts[1]);
    snprintf(out->device_id, sizeof(out->device_id), "%s", parts[2]);
    snprintf(out->device_type, sizeof(out->device_type), "%s", parts[3]);
    snprintf(out->tcp_port, sizeof(out->tcp_port), "%s", parts[4]);
    snprintf(out->device_name, sizeof(out->device_name), "%s", parts[5]);

    if (from && inet_ntop(AF_INET, &from->sin_addr, out->src_ip, sizeof(out->src_ip)) != NULL) {
        out->src_port = ntohs(from->sin_port);
    } else {
        snprintf(out->src_ip, sizeof(out->src_ip), "unknown");
        out->src_port = 0;
    }

    return 0;
}

static int has_device_id(const DiscoveredDevice *list, size_t count, const char *device_id) {
    for (size_t i = 0; i < count; i++) {
        if (strcmp(list[i].device_id, device_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static size_t collect_devices(int fd,
                              DiscoveredDevice *list,
                              size_t max_items,
                              int deduplicate_by_id) {
    size_t count = 0;
    while (count < max_items) {
        char buf[DISCOVERY_BUF_SIZE] = {0};
        struct sockaddr_in from;
        socklen_t from_len = sizeof(from);

        ssize_t n = recvfrom(fd, buf, sizeof(buf) - 1, 0,
                             (struct sockaddr *)&from, &from_len);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (n == 0) {
            continue;
        }
        buf[n] = '\0';

        DiscoveredDevice item;
        if (parse_device_reply(buf, &from, &item) == 0) {
            if (!deduplicate_by_id || !has_device_id(list, count, item.device_id)) {
                list[count++] = item;
            }
        }
    }
    return count;
}

static void print_discovered_list(const char *title,
                                 const DiscoveredDevice *list,
                                 size_t count) {
    printf("\n[%s] Tong so thiet bi phan hoi: %zu\n", title, count);
    if (count == 0) {
        printf("  (Khong co thiet bi nao phan hoi)\n");
        return;
    }
    for (size_t i = 0; i < count; i++) {
        printf("  #%zu | ID: %-8s | Type: %-10s | TCP Port: %-5s | Name: %-16s | From: %s:%u\n",
               i + 1,
               list[i].device_id,
               list[i].device_type,
               list[i].tcp_port,
               list[i].device_name,
               list[i].src_ip,
               (unsigned)list[i].src_port);
    }
}

static size_t collect_broadcast_targets(struct in_addr *targets, size_t max_targets) {
    size_t count = 0;
    struct ifaddrs *ifaddr = NULL;

    if (getifaddrs(&ifaddr) == 0 && ifaddr != NULL) {
        for (struct ifaddrs *ifa = ifaddr; ifa != NULL && count < max_targets; ifa = ifa->ifa_next) {
            if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) {
                continue;
            }
            if ((ifa->ifa_flags & IFF_UP) == 0 || (ifa->ifa_flags & IFF_BROADCAST) == 0) {
                continue;
            }
            if (!ifa->ifa_broadaddr) {
                continue;
            }
            struct sockaddr_in *brd = (struct sockaddr_in *)ifa->ifa_broadaddr;
            int duplicate = 0;
            for (size_t i = 0; i < count; i++) {
                if (targets[i].s_addr == brd->sin_addr.s_addr) {
                    duplicate = 1;
                    break;
                }
            }
            if (!duplicate) {
                targets[count++] = brd->sin_addr;
            }
        }
        freeifaddrs(ifaddr);
    }

    if (count < max_targets) {
        struct in_addr global_bcast;
        global_bcast.s_addr = htonl(INADDR_BROADCAST);
        int has_global = 0;
        for (size_t i = 0; i < count; i++) {
            if (targets[i].s_addr == global_bcast.s_addr) {
                has_global = 1;
                break;
            }
        }
        if (!has_global) {
            targets[count++] = global_bcast;
        }
    }

    return count;
}

static ssize_t send_and_recv_once(int fd,
                                  const void *payload,
                                  size_t len,
                                  const char *dest_ip,
                                  uint16_t port,
                                  char *out_buf,
                                  size_t out_cap) {
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(port);
    if (inet_pton(AF_INET, dest_ip, &dst.sin_addr) != 1) {
        return -1;
    }

    ssize_t sent = sendto(fd, payload, len, 0, (const struct sockaddr *)&dst, sizeof(dst));
    if (sent < 0) {
        return -1;
    }

    struct sockaddr_in from;
    socklen_t from_len = sizeof(from);
    ssize_t recvd = recvfrom(fd, out_buf, out_cap - 1, 0,
                             (struct sockaddr *)&from, &from_len);
    if (recvd < 0) {
        return -1;
    }
    out_buf[recvd] = '\0';
    return recvd;
}

static void test_normal_cases(void) {
    printf("\n--- Normal Tests ---\n");

    DeviceConfig cfg;
    fill_cfg(&cfg, "DEV-S01", "Soil-Sensor", DEVICE_SENSOR);
    DiscoveryServer *srv = discovery_start(&cfg);
    CHECK(srv != NULL, "discovery_start succeeds for SENSOR");

    int cfd = open_udp_client(500);
    CHECK(cfd >= 0, "open UDP client socket");

    char resp[512] = {0};
    const char *req = "DISCOVER|1|APP-001";
    ssize_t n = send_and_recv_once(cfd, req, strlen(req),
                                   "127.0.0.1", DISCOVERY_PORT,
                                   resp, sizeof(resp));
    CHECK(n > 0, "receives unicast DEVICE response");
    CHECK(strcmp(resp, "DEVICE|1|DEV-S01|SENSOR|41001|Soil-Sensor") == 0,
          "exact DEVICE payload for SENSOR on port 41001");

    close(cfd);
    discovery_stop(srv);

    struct {
        DeviceType type;
        const char *id;
        const char *name;
        const char *expected;
    } cases[] = {
        {DEVICE_IRRIGATION, "DEV-I01", "Irrigation-01",
         "DEVICE|1|DEV-I01|IRRIGATION|41002|Irrigation-01"},
        {DEVICE_FERTILIZER, "DEV-F01", "Fertilizer-01",
         "DEVICE|1|DEV-F01|FERTILIZER|41003|Fertilizer-01"},
        {DEVICE_LIGHT, "DEV-L01", "Light-01",
         "DEVICE|1|DEV-L01|LIGHT|41004|Light-01"},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        DeviceConfig dcfg;
        fill_cfg(&dcfg, cases[i].id, cases[i].name, cases[i].type);
        DiscoveryServer *dsrv = discovery_start(&dcfg);
        CHECK(dsrv != NULL, "discovery_start succeeds for device type");

        int s = open_udp_client(500);
        char rbuf[512] = {0};
        ssize_t rn = send_and_recv_once(s, req, strlen(req),
                                      "127.0.0.1", DISCOVERY_PORT,
                                      rbuf, sizeof(rbuf));
        CHECK(rn > 0 && strcmp(rbuf, cases[i].expected) == 0,
              cases[i].expected);
        close(s);
        discovery_stop(dsrv);
    }
}

static void test_boundary_cases(void) {
    printf("\n--- Boundary Tests ---\n");

    CHECK(discovery_start(NULL) == NULL, "reject NULL config");

    DeviceConfig bad;
    fill_cfg(&bad, "", "Name", DEVICE_SENSOR);
    CHECK(discovery_start(&bad) == NULL, "reject empty device_id");

    fill_cfg(&bad, "DEV-S01", "", DEVICE_SENSOR);
    CHECK(discovery_start(&bad) == NULL, "reject empty device_name");

    fill_cfg(&bad, "DEV-S01", "Name", DEVICE_UNKNOWN);
    CHECK(discovery_start(&bad) == NULL, "reject DEVICE_UNKNOWN");

    discovery_stop(NULL);
    CHECK(1, "discovery_stop(NULL) does not crash");

    DeviceConfig cfg;
    fill_cfg(&cfg, "DEV-S01", "Soil-Sensor", DEVICE_SENSOR);
    DiscoveryServer *srv = discovery_start(&cfg);
    CHECK(srv != NULL, "start server for boundary packet tests");

    int cfd = open_udp_client(250);
    char resp[512] = {0};

    const char *invalid_reqs[] = {
        "DISCOVER",
        "DISCOVER|1",
        "DISCOVER|1|APP-001|EXTRA",
        "DISCOVER|2|APP-001",
        "HELLO|1|APP-001|123456",
        "DISCOVER|1|"
    };
    for (size_t i = 0; i < sizeof(invalid_reqs) / sizeof(invalid_reqs[0]); i++) {
        ssize_t n = send_and_recv_once(cfd, invalid_reqs[i], strlen(invalid_reqs[i]),
                                      "127.0.0.1", DISCOVERY_PORT,
                                      resp, sizeof(resp));
        CHECK(n < 0, invalid_reqs[i]);
    }

    char max_app[512];
    size_t prefix_len = strlen("DISCOVER|1|");
    size_t max_id_chars = MAX_APP_ID_LEN - 1;
    memset(max_app, 0, sizeof(max_app));
    memcpy(max_app, "DISCOVER|1|", prefix_len);
    for (size_t i = 0; i < max_id_chars; i++) {
        max_app[prefix_len + i] = 'A';
    }
    ssize_t n_max = send_and_recv_once(cfd, max_app, strlen(max_app),
                                     "127.0.0.1", DISCOVERY_PORT,
                                     resp, sizeof(resp));
    CHECK(n_max > 0 && strcmp(resp, "DEVICE|1|DEV-S01|SENSOR|41001|Soil-Sensor") == 0,
          "accepts app_id at exact max length");

    char nul_pkt[] = "DISCOVER|1|APP\0EXTRA";
    ssize_t n_nul = send_and_recv_once(cfd, nul_pkt, sizeof(nul_pkt) - 1,
                                     "127.0.0.1", DISCOVERY_PORT,
                                     resp, sizeof(resp));
    CHECK(n_nul < 0, "rejects datagram with embedded NUL byte");

    char huge_pkt[DISCOVERY_BUF_SIZE + 64];
    memset(huge_pkt, 'X', sizeof(huge_pkt));
    ssize_t n_huge = send_and_recv_once(cfd, huge_pkt, sizeof(huge_pkt),
                                      "127.0.0.1", DISCOVERY_PORT,
                                      resp, sizeof(resp));
    CHECK(n_huge < 0, "ignores datagram exceeding DISCOVERY_BUF_SIZE");

    close(cfd);
    discovery_stop(srv);
}

static void test_advanced_cases(void) {
    printf("\n--- Advanced Tests ---\n");

    DeviceConfig c1, c2, c3;
    fill_cfg(&c1, "DEV-S01", "Soil-Sensor", DEVICE_SENSOR);
    fill_cfg(&c2, "DEV-I01", "Pump-Irrig", DEVICE_IRRIGATION);
    fill_cfg(&c3, "DEV-L01", "Grow-Light", DEVICE_LIGHT);

    DiscoveryServer *s1 = discovery_start(&c1);
    DiscoveryServer *s2 = discovery_start(&c2);
    DiscoveryServer *s3 = discovery_start(&c3);
    CHECK(s1 != NULL && s2 != NULL && s3 != NULL,
          "multiple discovery servers start on port 37020");

    /* 1. Quet broadcast tren cac dia chi broadcast kha dung va hien thi danh sach */
    int bfd = open_udp_client(450);
    CHECK(bfd >= 0, "open UDP broadcast scan socket");

    struct in_addr targets[8];
    size_t target_cnt = collect_broadcast_targets(targets, 8);
    const char *req = "DISCOVER|1|APP-SCAN";

    for (size_t i = 0; i < target_cnt; i++) {
        struct sockaddr_in dst;
        memset(&dst, 0, sizeof(dst));
        dst.sin_family = AF_INET;
        dst.sin_port = htons(DISCOVERY_PORT);
        dst.sin_addr = targets[i];
        sendto(bfd, req, strlen(req), 0, (const struct sockaddr *)&dst, sizeof(dst));
    }

    DiscoveredDevice bcast_list[MAX_DISCOVERED_DEVICES];
    size_t bcast_cnt = collect_devices(bfd, bcast_list, MAX_DISCOVERED_DEVICES, 1);
    print_discovered_list("KET QUA QUET BROADCAST", bcast_list, bcast_cnt);
    close(bfd);

    /* 2. Quet unicast 127.0.0.1 va hien thi danh sach thiet bi phan hoi */
    int ufd = open_udp_client(350);
    CHECK(ufd >= 0, "open UDP unicast scan socket");

    struct sockaddr_in udst;
    memset(&udst, 0, sizeof(udst));
    udst.sin_family = AF_INET;
    udst.sin_port = htons(DISCOVERY_PORT);
    inet_pton(AF_INET, "127.0.0.1", &udst.sin_addr);
    ssize_t usent = sendto(ufd, req, strlen(req), 0,
                           (const struct sockaddr *)&udst, sizeof(udst));
    CHECK(usent > 0, "send unicast DISCOVER probe to 127.0.0.1:37020");

    DiscoveredDevice ucast_list[MAX_DISCOVERED_DEVICES];
    size_t ucast_cnt = collect_devices(ufd, ucast_list, MAX_DISCOVERED_DEVICES, 1);
    print_discovered_list("KET QUA QUET UNICAST (127.0.0.1)", ucast_list, ucast_cnt);
    CHECK(ucast_cnt >= 1, "receives at least one valid DEVICE response on loopback");
    close(ufd);

    /* 3. Gui lien tiep 20 goi DISCOVER */
    int seq_fd = open_udp_client(300);
    int burst_ok = 0;
    for (int i = 0; i < 20; i++) {
        char rbuf[512] = {0};
        ssize_t rn = send_and_recv_once(seq_fd, req, strlen(req),
                                      "127.0.0.1", DISCOVERY_PORT,
                                      rbuf, sizeof(rbuf));
        if (rn > 0 && strncmp(rbuf, "DEVICE|1|", 9) == 0) {
            burst_ok++;
        }
    }
    CHECK(burst_ok == 20, "all 20 sequential DISCOVER probes receive valid replies");
    close(seq_fd);

    discovery_stop(s1);
    discovery_stop(s2);
    discovery_stop(s3);
}

int main(void) {
    test_normal_cases();
    test_boundary_cases();
    test_advanced_cases();

    printf("\nSummary: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}