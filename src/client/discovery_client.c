#define _POSIX_C_SOURCE 200809L

#include "discovery_client.h"

#include <arpa/inet.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int64_t monotonic_milliseconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1;
    }
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static int parse_response(char *message, const struct sockaddr_in *sender, DeviceRecord *device)
{
    char *fields[6];
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        fields[i] = message;
        char *separator = strchr(message, '|');
        if ((i < 5) != (separator != NULL)) {
            return -1;
        }
        if (separator != NULL) {
            *separator = '\0';
            message = separator + 1;
        }
    }

    char version[16];
    char ip[INET_ADDRSTRLEN];
    snprintf(version, sizeof version, "%d", PROTOCOL_VERSION);
    if (strcmp(fields[0], RESP_DEVICE) != 0 || strcmp(fields[1], version) != 0 ||
        inet_ntop(AF_INET, &sender->sin_addr, ip, sizeof ip) == NULL) {
        return -1;
    }
    return garden_device_record(device, fields[2], fields[3], fields[5], ip, fields[4]);
}

static int listen_for_devices(int fd, DeviceRecord *out, size_t capacity)
{
    int64_t start = monotonic_milliseconds();
    if (start < 0) {
        return -1;
    }
    int count = 0;
    struct pollfd event = {.fd = fd, .events = POLLIN};
    for (;;) {
        int64_t now = monotonic_milliseconds();
        if (now < 0) {
            return -1;
        }
        int64_t remaining = start + DISCOVERY_TIMEOUT_SEC * 1000LL - now;
        if (remaining <= 0) {
            return count;
        }
        int ready = poll(&event, 1, (int)remaining);
        if (ready == 0) {
            return count;
        }
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if ((event.revents & (POLLIN | POLLERR)) == 0) {
            errno = EIO;
            return -1;
        }

        struct sockaddr_in sender;
        socklen_t sender_length = sizeof sender;
        char buffer[MAX_PAYLOAD_SIZE + 1];
        ssize_t received = recvfrom(fd, buffer, sizeof buffer, MSG_DONTWAIT,
                                    (struct sockaddr *)&sender, &sender_length);
        if (received < 0) {
            /* An ICMP port-unreachable response is not a device announcement. */
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ||
                errno == ECONNREFUSED) {
                continue;
            }
            return -1;
        }
        if (received == 0 || received > MAX_PAYLOAD_SIZE || sender_length != sizeof sender ||
            sender.sin_family != AF_INET || memchr(buffer, '\0', (size_t)received) != NULL) {
            continue;
        }
        buffer[received] = '\0';
        DeviceRecord device;
        if (parse_response(buffer, &sender, &device) != 0) {
            continue;
        }
        int index = 0;
        while (index < count && strcmp(out[index].device_id, device.device_id) != 0) {
            ++index;
        }
        if (index == count && (size_t)count < capacity) {
            out[count++] = device;
        }
    }
}

int discover_devices(const char *app_id, const char *broadcast_address, DeviceRecord *out,
                     size_t capacity)
{
    struct sockaddr_in target = {.sin_family = AF_INET, .sin_port = htons(DISCOVERY_PORT)};
    if (out == NULL || capacity == 0 || capacity > INT_MAX ||
        !garden_valid_text(app_id, MAX_APP_ID_LEN) ||
        broadcast_address == NULL || inet_pton(AF_INET, broadcast_address, &target.sin_addr) != 1) {
        errno = EINVAL;
        return -1;
    }

    char request[96];
    int length = snprintf(request, sizeof request, CMD_DISCOVER "|%d|%s", PROTOCOL_VERSION, app_id);
    if (length < 0 || (size_t)length >= sizeof request) {
        errno = EINVAL;
        return -1;
    }
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return -1;
    }
    int broadcast = 1;
    int result = -1;
    if (setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof broadcast) == 0) {
        ssize_t sent =
            sendto(fd, request, (size_t)length, 0, (const struct sockaddr *)&target, sizeof target);
        if (sent == length) {
            result = listen_for_devices(fd, out, capacity);
        } else if (sent >= 0) {
            errno = EIO;
        }
    }
    int saved_error = errno;
    close(fd);
    errno = saved_error;
    return result;
}
