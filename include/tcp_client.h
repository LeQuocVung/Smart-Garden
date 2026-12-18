#ifndef SMART_GARDEN_TCP_CLIENT_H
#define SMART_GARDEN_TCP_CLIENT_H

#include "garden.h"

#include <pthread.h>
#include <time.h>

typedef enum {
    CLIENT_GET_INFO,
    CLIENT_CONTROL,
    CLIENT_SET_PARAM,
    CLIENT_MANUAL,
    CLIENT_CHANGE_PASSWORD
} ClientCommandType;

typedef struct {
    ClientCommandType type;
    const char *first;
    const char *second;
} ClientCommand;

typedef enum { CLIENT_REPLY_OK, CLIENT_REPLY_INFO, CLIENT_REPLY_ERROR } ClientReplyType;

typedef struct {
    ClientReplyType type;
    char error_code[64];
    char data[MAX_PAYLOAD_SIZE + 1];
} ClientReply;

typedef enum {
    CLIENT_OK,
    CLIENT_OFFLINE,
    CLIENT_BAD_INPUT,
    CLIENT_IO_ERROR,
    CLIENT_TIMEOUT,
    CLIENT_PROTOCOL_ERROR,
    CLIENT_AUTH_REJECTED,
    CLIENT_BUSY
} ClientStatus;

typedef struct {
    pthread_mutex_t mutex;
    int fd;
    char device_id[MAX_DEVICE_ID_LEN];
    DeviceType type;
    char token[MAX_TOKEN_LEN];
    /* Password the device accepted for this session; cleared when it ends. */
    char password[MAX_PASSWORD_LEN];
    unsigned int next_request_id;
    unsigned long generation;
    time_t last_request;
} ClientSession;

int client_session_init(ClientSession *session);
void client_session_destroy(ClientSession *session);
ClientStatus client_authenticate(ClientSession *session, const DeviceRecord *device,
                                 const char *app_id, const char *password);
ClientStatus client_send_request(ClientSession *session, const ClientCommand *command,
                                 ClientReply *reply);
ClientStatus client_keepalive(ClientSession *session);
ClientStatus client_try_request(ClientSession *session, const ClientCommand *command,
                                ClientReply *reply);
int client_is_connected(ClientSession *session);
unsigned long client_generation(ClientSession *session);
/* 1 if password is the one this session logged in with. The device still checks it. */
int client_password_matches(ClientSession *session, const char *password);
void disconnect_device(ClientSession *session);
void client_clear_secret(void *buffer, size_t size);

#endif
