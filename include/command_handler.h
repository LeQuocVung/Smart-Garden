#ifndef SMART_GARDEN_COMMAND_HANDLER_H
#define SMART_GARDEN_COMMAND_HANDLER_H
#include "tcp_client.h"

const char *client_status_text(ClientStatus status);
const char *const *device_parameters(DeviceType type, size_t *count);
int parameter_valid(DeviceType type, const char *key, const char *value);
int info_value(const char *data, const char *key, char *out, size_t capacity);
int client_number(const char *text, double *out);
void show_command_result(ClientSession *session, const ClientCommand *command);
#endif
