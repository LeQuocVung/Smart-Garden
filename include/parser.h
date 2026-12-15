#ifndef PARSER_H
#define PARSER_H

#include "protocol.h"
#include "sensor_snapshot.h"
#include <stddef.h>
#include <stdint.h>

ProtocolErrorCode parser_split(char *payload, char *parts[MAX_PARSER_PARTS], int *out_count);
ProtocolErrorCode parser_get_cmd(const char *cmd_str, CommandType *out_cmd);
ProtocolErrorCode parser_parse_hello(char *parts[], int count, char *app_id, size_t app_id_size, char *password, size_t password_size);
ProtocolErrorCode parser_parse_get_info(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size);
ProtocolErrorCode parser_parse_set_param(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *key, size_t key_size, char *value, size_t value_size);
ProtocolErrorCode parser_parse_control(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *key, size_t key_size, char *value, size_t value_size);
ProtocolErrorCode parser_parse_manual(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *action, size_t action_size, char *args, size_t args_size);
ProtocolErrorCode parser_parse_change_password(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *old_password, size_t old_password_size, char *new_password, size_t new_password_size);
ProtocolErrorCode parser_parse_discover(char *parts[], int count, char *app_id, size_t app_id_size);
ProtocolErrorCode parser_parse_sensor_sample(DeviceType type, const char *value, SensorSnapshot *res);

#endif