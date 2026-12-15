#ifndef DISPATCHER_H
#define DISPATCHER_H

#include "auth.h"
#include "protocol.h"
#include "device_logic.h"
#include "parser.h"
#include "sensor_snapshot.h"

#include <stddef.h>

int dispatch_command(AuthManager *auth, int client_fd, DeviceType device_type, const char *device_id, const char *device_type_str, char *payload, char *response, size_t response_size, int *out_close_session);

#endif