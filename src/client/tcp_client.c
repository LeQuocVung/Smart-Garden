#define _POSIX_C_SOURCE 200809L

#include "tcp_client.h"

#include "framing.h"
#include "parser.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void client_clear_secret(void *buffer, size_t size)
{
    volatile unsigned char *byte = buffer;
    while (size-- > 0) {
        *byte++ = 0;
    }
}

static void close_session(ClientSession *session)
{
    if (session->fd >= 0) {
        close(session->fd);
        session->fd = -1;
    }
    client_clear_secret(session->token, sizeof session->token);
    client_clear_secret(session->password, sizeof session->password);
    session->next_request_id = 0;
    session->last_request = 0;
}

int client_session_init(ClientSession *session)
{
    memset(session, 0, sizeof *session);
    session->fd = -1;
    return pthread_mutex_init(&session->mutex, NULL);
}

void disconnect_device(ClientSession *session)
{
    pthread_mutex_lock(&session->mutex);
    close_session(session);
    pthread_mutex_unlock(&session->mutex);
}

void client_session_destroy(ClientSession *session)
{
    disconnect_device(session);
    pthread_mutex_destroy(&session->mutex);
}

int client_is_connected(ClientSession *session) { return client_generation(session) != 0; }

unsigned long client_generation(ClientSession *session)
{
    pthread_mutex_lock(&session->mutex);
    unsigned long generation = session->fd >= 0 ? session->generation : 0;
    pthread_mutex_unlock(&session->mutex);
    return generation;
}

static int remaining_ms(const struct timespec *deadline)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1;
    }
    long long ns = (deadline->tv_sec - now.tv_sec) * 1000000000LL + deadline->tv_nsec - now.tv_nsec;
    return ns <= 0 ? 0 : (int)((ns + 999999) / 1000000);
}

static int wait_for_connection(int fd, const struct timespec *deadline)
{
    struct pollfd event = {.fd = fd, .events = POLLOUT};
    for (;;) {
        int remaining = remaining_ms(deadline);
        if (remaining < 0) {
            return -1;
        }
        int result = remaining == 0 ? 0 : poll(&event, 1, remaining);
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result < 0) {
            return -1;
        }
        if (result == 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        int error;
        socklen_t size = sizeof error;
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) != 0) {
            return -1;
        }
        if (error != 0) {
            errno = error;
            return -1;
        }
        return 0;
    }
}

static int connect_device(const DeviceRecord *device)
{
    struct sockaddr_in address = {.sin_family = AF_INET,
                                  .sin_port = htons((unsigned short)device->tcp_port)};
    if (inet_pton(AF_INET, device->ip_address, &address.sin_addr) != 1) {
        errno = EINVAL;
        return -1;
    }
    struct timespec deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) {
        return -1;
    }
    deadline.tv_sec += CONNECT_TIMEOUT_SEC;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    int flags = fcntl(fd, F_GETFL);
    if (flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0) {
        int result = connect(fd, (const struct sockaddr *)&address, sizeof address);
        if (result == 0 ||
            ((errno == EINPROGRESS || errno == EINTR) && wait_for_connection(fd, &deadline) == 0)) {
            /* The shared framing functions wait on blocking sockets. */
            if (fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) == 0) {
                if (framing_set_io_timeout(fd, IO_TIMEOUT_SEC) == FRAME_OK) {
                    return fd;
                }
                errno = EIO;
            }
        }
    }
    int error = errno;
    close(fd);
    errno = error;
    return -1;
}

/* Split with the shared parser_split(), then reject a reply with too many fields,
 * an empty field or a non-printable character. Returns 0 when the reply is invalid. */
static size_t split_frame(char *payload, char **fields, size_t capacity)
{
    char *parts[MAX_PARSER_PARTS];
    int count = 0;
    if (parser_split(payload, parts, &count) != PROTO_OK || (size_t)count > capacity) {
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        if (!garden_valid_text(parts[i], MAX_PAYLOAD_SIZE + 1)) {
            return 0;
        }
        fields[i] = parts[i];
    }
    return (size_t)count;
}

static ClientStatus exchange_frame(ClientSession *session, const char *request, char *response,
                                   size_t capacity)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return CLIENT_IO_ERROR;
    }
    session->last_request = now.tv_sec;
    int result = send_frame(session->fd, request);
    if (result == FRAME_OK) {
        result = recv_frame(session->fd, response, capacity);
    }
    switch (result) {
    case FRAME_OK:
        return CLIENT_OK;
    case FRAME_ERR_TIMEOUT:
        return CLIENT_TIMEOUT;
    case FRAME_ERR_TOO_LARGE:
    case FRAME_ERR_INVALID:
        return CLIENT_PROTOCOL_ERROR;
    default:
        return CLIENT_IO_ERROR;
    }
}

static ClientStatus read_auth(ClientSession *session, const DeviceRecord *device, char *response)
{
    char *fields[6];
    size_t count = split_frame(response, fields, 6);
    if (count == 4 && strcmp(fields[0], RESP_ERROR) == 0 && strcmp(fields[1], "0") == 0 &&
        strcmp(fields[2], ERR_STR_DEVICE_BUSY) == 0) {
        return CLIENT_BUSY;
    }
    char version[16];
    snprintf(version, sizeof version, "%d", PROTOCOL_VERSION);
    if (count == 3 && strcmp(fields[0], RESP_AUTH_FAIL) == 0 && strcmp(fields[1], version) == 0) {
        return CLIENT_AUTH_REJECTED;
    }
    if (count != 6 || strcmp(fields[0], RESP_AUTH_OK) != 0 || strcmp(fields[1], version) != 0 ||
        strcmp(fields[2], device->device_id) != 0 ||
        !garden_valid_text(fields[3], sizeof session->token) ||
        strcmp(fields[4], garden_device_type_name(device->type)) != 0) {
        return CLIENT_PROTOCOL_ERROR;
    }
    strcpy(session->device_id, device->device_id);
    session->type = device->type;
    strcpy(session->token, fields[3]);
    session->next_request_id = 2;
    if (++session->generation == 0) {
        ++session->generation;
    }
    return CLIENT_OK;
}

ClientStatus client_authenticate(ClientSession *session, const DeviceRecord *device,
                                 const char *app_id, const char *password)
{
    if (!garden_valid_text(app_id, MAX_APP_ID_LEN) ||
        !garden_valid_text(password, MAX_PASSWORD_LEN) ||
        garden_device_type_name(device->type) == NULL || device->tcp_port < 1 ||
        device->tcp_port > 65535 ||
        !garden_valid_text(device->device_id, sizeof session->device_id)) {
        return CLIENT_BAD_INPUT;
    }
    char request[MAX_PAYLOAD_SIZE + 1];
    int length =
        snprintf(request, sizeof request, CMD_HELLO "|%d|%s|%s", PROTOCOL_VERSION, app_id, password);
    if (length < 0 || (size_t)length >= sizeof request) {
        client_clear_secret(request, sizeof request);
        return CLIENT_BAD_INPUT;
    }

    pthread_mutex_lock(&session->mutex);
    close_session(session);
    session->fd = connect_device(device);
    ClientStatus status;
    if (session->fd < 0) {
        status = errno == ETIMEDOUT ? CLIENT_TIMEOUT : CLIENT_IO_ERROR;
    } else {
        char response[MAX_PAYLOAD_SIZE + 1];
        status = exchange_frame(session, request, response, sizeof response);
        if (status == CLIENT_OK) {
            status = read_auth(session, device, response);
        }
        if (status == CLIENT_OK) {
            strcpy(session->password, password);
        }
        client_clear_secret(response, sizeof response);
    }
    if (status != CLIENT_OK) {
        close_session(session);
    }
    pthread_mutex_unlock(&session->mutex);
    client_clear_secret(request, sizeof request);
    return status;
}

int client_password_matches(ClientSession *session, const char *password)
{
    pthread_mutex_lock(&session->mutex);
    /* Compare every byte so the time taken does not hint at the password. */
    unsigned char difference = session->fd < 0;
    size_t length = strnlen(password, sizeof session->password);
    difference |= length == sizeof session->password;
    for (size_t i = 0; i < sizeof session->password; ++i) {
        difference |= (unsigned char)(session->password[i] ^ (i < length ? password[i] : 0));
    }
    pthread_mutex_unlock(&session->mutex);
    return difference == 0;
}

static int format_command(const ClientSession *session, const ClientCommand *command, char *request,
                          size_t capacity)
{
    static const char *const names[] = {CMD_GET_INFO, CMD_CONTROL, CMD_SET_PARAM, CMD_MANUAL,
                                        CMD_CHANGE_PASSWORD};
    if ((unsigned int)command->type >= sizeof names / sizeof names[0]) {
        return -1;
    }
    if (command->type == CLIENT_GET_INFO) {
        return snprintf(request, capacity, "%s|%u|%s", names[command->type],
                        session->next_request_id, session->token);
    }
    int changing_password = command->type == CLIENT_CHANGE_PASSWORD;
    if (!garden_valid_text(command->first, changing_password ? MAX_PASSWORD_LEN : MAX_KEY_LEN) ||
        !garden_valid_text(command->second, changing_password ? MAX_PASSWORD_LEN : MAX_VALUE_LEN)) {
        return -1;
    }
    return snprintf(request, capacity, "%s|%u|%s|%s|%s", names[command->type],
                    session->next_request_id, session->token, command->first, command->second);
}

static int parse_reply(ClientSession *session, const ClientCommand *command, ClientReply *reply)
{
    char *fields[5];
    const char *data;
    char id[16];
    size_t count = split_frame(reply->data, fields, 5);
    snprintf(id, sizeof id, "%u", session->next_request_id);
    if (count < 3 || strcmp(fields[1], id) != 0) {
        return -1;
    }

    reply->error_code[0] = '\0';
    if (count == 4 && strcmp(fields[0], RESP_ERROR) == 0 &&
        strlen(fields[2]) < sizeof reply->error_code) {
        reply->type = CLIENT_REPLY_ERROR;
        strcpy(reply->error_code, fields[2]);
        data = fields[3];
    } else if (command->type == CLIENT_GET_INFO && count == 5 && strcmp(fields[0], RESP_INFO) == 0 &&
               strcmp(fields[2], session->device_id) == 0 &&
               strcmp(fields[3], garden_device_type_name(session->type)) == 0) {
        reply->type = CLIENT_REPLY_INFO;
        data = fields[4];
    } else if (command->type != CLIENT_GET_INFO && count == 3 && strcmp(fields[0], RESP_OK) == 0) {
        if (command->type == CLIENT_CHANGE_PASSWORD && strcmp(fields[2], "PASSWORD_CHANGED") != 0) {
            return -1;
        }
        reply->type = CLIENT_REPLY_OK;
        data = fields[2];
    } else {
        return -1;
    }
    memmove(reply->data, data, strlen(data) + 1);
    return 0;
}

static ClientStatus send_request(ClientSession *session, const ClientCommand *command,
                                 ClientReply *reply)
{
    if (session->fd < 0) {
        return CLIENT_OFFLINE;
    }
    if (session->next_request_id == 0) {
        close_session(session);
        return CLIENT_PROTOCOL_ERROR;
    }
    char request[MAX_PAYLOAD_SIZE + 1];
    int length = format_command(session, command, request, sizeof request);
    if (length < 0 || (size_t)length >= sizeof request) {
        client_clear_secret(request, sizeof request);
        return CLIENT_BAD_INPUT;
    }
    ClientStatus status = exchange_frame(session, request, reply->data, sizeof reply->data);
    client_clear_secret(request, sizeof request);
    if (status == CLIENT_OK && parse_reply(session, command, reply) != 0) {
        status = CLIENT_PROTOCOL_ERROR;
    }
    ++session->next_request_id;
    if (status != CLIENT_OK || strcmp(reply->error_code, ERR_STR_UNAUTHORIZED) == 0 ||
        (command->type == CLIENT_CHANGE_PASSWORD && reply->type == CLIENT_REPLY_OK)) {
        close_session(session);
    }
    return status;
}

ClientStatus client_send_request(ClientSession *session, const ClientCommand *command,
                                 ClientReply *reply)
{
    pthread_mutex_lock(&session->mutex);
    ClientStatus status = send_request(session, command, reply);
    pthread_mutex_unlock(&session->mutex);
    return status;
}

ClientStatus client_try_request(ClientSession *session, const ClientCommand *command,
                                ClientReply *reply)
{
    if (pthread_mutex_trylock(&session->mutex) != 0) {
        return CLIENT_BUSY;
    }
    ClientStatus status = send_request(session, command, reply);
    pthread_mutex_unlock(&session->mutex);
    return status;
}

ClientStatus client_keepalive(ClientSession *session)
{
    ClientStatus status = CLIENT_OK;
    if (pthread_mutex_trylock(&session->mutex) != 0) {
        return status;
    }
    struct timespec now;
    if (session->fd >= 0 && clock_gettime(CLOCK_MONOTONIC, &now) == 0 &&
        now.tv_sec - session->last_request >= KEEPALIVE_INTERVAL_SEC) {
        const ClientCommand keepalive = {.type = CLIENT_GET_INFO};
        ClientReply reply;
        status = send_request(session, &keepalive, &reply);
    }
    pthread_mutex_unlock(&session->mutex);
    return status;
}
