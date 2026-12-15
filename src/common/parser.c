#include "../../include/parser.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

static int copy_val(char *dst, size_t dst_size, const char *src, int isAllowEmpty){
    if(!dst || dst_size == 0 || !src) return -1;
    if(!isAllowEmpty && src[0] == '\0') return -1;
    size_t len = strlen(src);
    if(len >= dst_size) return -1;
    memcpy(dst, src, len + 1);
    return 0;
}

static int parse_req_id(const char *src, uint32_t *out_id){
    if(!src || src[0] == '\0' || !out_id) return -1;
    for(const char *p = src; *p != '\0'; p++){
        if(*p < '0' || *p > '9') return -1;
    }
    errno = 0;
    char *end = NULL;
    unsigned long v = strtoul(src, &end, 10);
    if(errno != 0 || end == src || *end != '\0' || v < 2 || v > UINT32_MAX) return -1;
    *out_id = (uint32_t)v;
    return 0;
}

static int parse_double_strict(const char *s, double *res){
    if(!s || s[0] == '\0' || !res) return -1;
    errno = 0;
    char *end = NULL;
    double val = strtod(s, &end);
    if(errno != 0 || end == s || *end != '\0' || !isfinite(val)) return -1;
    *res = val;
    return 0;
}

static int parse_uint_strict(const char *s, unsigned int *res){
    if(!s || s[0] == 0 || !res) return -1;
    for(const char *p = s; *p != '\0'; p++){
        if(*p < '0' || *p > '9') return -1;
    }
    errno = 0;
    char *end = NULL;
    unsigned long val = strtoul(s, &end, 10);
    if(errno != 0 || end == s || *end != '\0' || val > UINT32_MAX) return -1;
    *res = (unsigned int)val;
    return 0;
}

ProtocolErrorCode parser_split(char *payload, char *parts[MAX_PARSER_PARTS], int *count){
    if(!payload || !parts || !count || payload[0] == '\0') return ERR_BAD_FORMAT;
    int cnt = 0;
    char *p = payload;
    parts[cnt++] = p;
    while(*p != '\0'){
        if(*p == '|'){
            if(cnt >= MAX_PARSER_PARTS) return ERR_BAD_FORMAT;
            *p = '\0';
            parts[cnt++] = p + 1;
        }
        p++;
    }
    *count = cnt;
    return PROTO_OK;
}

ProtocolErrorCode parser_get_cmd(const char *cmd_str, CommandType *cmd){
    if(!cmd_str || !cmd) return ERR_BAD_FORMAT;
    if(strcmp(cmd_str, CMD_HELLO) == 0){
        *cmd = CMD_TYPE_HELLO;
        return PROTO_OK;
    }
    if(strcmp(cmd_str, CMD_GET_INFO) == 0){
        *cmd = CMD_TYPE_GET_INFO;
        return PROTO_OK;
    }
    if(strcmp(cmd_str, CMD_CONTROL) == 0){
        *cmd = CMD_TYPE_CONTROL;
        return PROTO_OK;
    }
    if(strcmp(cmd_str, CMD_SET_PARAM) == 0){
        *cmd = CMD_TYPE_SET_PARAM;
        return PROTO_OK;
    }
    if(strcmp(cmd_str, CMD_MANUAL) == 0){
        *cmd = CMD_TYPE_MANUAL;
        return PROTO_OK;
    }
    if(strcmp(cmd_str, CMD_CHANGE_PASSWORD) == 0){
        *cmd = CMD_TYPE_CHANGE_PASSWORD;
        return PROTO_OK;
    }
    *cmd = CMD_TYPE_UNKNOWN;
    return ERR_UNKNOWN_COMMAND;
}

/*HELLO|1|<app_id>|<password>*/
ProtocolErrorCode parser_parse_hello(char *parts[], int count, char *app_id, size_t app_id_size, char *password, size_t password_size){
    if(!parts || count != 4) return ERR_BAD_FORMAT;
    if(strcmp(parts[1], "1") != 0) return ERR_UNSUPPORTED_VERSION;
    if(copy_val(app_id, app_id_size, parts[2], 0) != 0 || copy_val(password, password_size, parts[3], 0) != 0) return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/*GET_INFO|<id>|<token>*/
ProtocolErrorCode parser_parse_get_info(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size){
    if(!parts || count != 3) return ERR_BAD_FORMAT;
    if(parse_req_id(parts[1], request_id) != 0 || copy_val(token, token_size, parts[2], 0) != 0) return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/*SET_PARAM|<id>|<token>|<key>|<value>*/
ProtocolErrorCode parser_parse_set_param(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *key, size_t key_size, char *value, size_t value_size){
    if(!parts || count != 5) return ERR_BAD_FORMAT;
    if (parse_req_id(parts[1], request_id) != 0 || copy_val(token, token_size, parts[2], 0) != 0 || copy_val(key, key_size, parts[3], 0) != 0 || copy_val(value, value_size, parts[4], 0) != 0)
        return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/* CONTROL|<id>|<token>|<key>|<value> */
ProtocolErrorCode parser_parse_control(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *key, size_t key_size, char *value, size_t value_size) {
    if (!parts || count != 5) return ERR_BAD_FORMAT;
    if (parse_req_id(parts[1], request_id) != 0 || copy_val(token, token_size, parts[2], 0) != 0 || copy_val(key, key_size, parts[3], 0) != 0 || copy_val(value, value_size, parts[4], 0) != 0)
        return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/* MANUAL|<id>|<token>|<action>|<args> */
ProtocolErrorCode parser_parse_manual(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *action, size_t action_size, char *args, size_t args_size) {
    if (!parts || count != 5) return ERR_BAD_FORMAT;
    if (parse_req_id(parts[1], request_id) != 0 || copy_val(token, token_size, parts[2], 0) != 0 || copy_val(action, action_size, parts[3], 0) != 0 || copy_val(args, args_size, parts[4], 1) != 0)
        return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/* CHANGE_PASSWORD|<id>|<token>|<old_password>|<new_password> */
ProtocolErrorCode parser_parse_change_password(char *parts[], int count, uint32_t *request_id, char *token, size_t token_size, char *old_password, size_t old_password_size, char *new_password, size_t new_password_size) {
    if (!parts || count != 5) return ERR_BAD_FORMAT;
    if (parse_req_id(parts[1], request_id) != 0 || copy_val(token, token_size, parts[2], 0) != 0 || copy_val(old_password, old_password_size, parts[3], 0) != 0 || copy_val(new_password, new_password_size, parts[4], 0) != 0)
        return ERR_BAD_FORMAT;
    return PROTO_OK;
}

/*DISCOVER|1|<app_id>*/
ProtocolErrorCode parser_parse_discover(char *parts[], int count, char *app_id, size_t app_id_size){
    if(!parts || count != 3) return ERR_BAD_FORMAT;
    if(strcmp(parts[0], CMD_DISCOVER) != 0) return ERR_UNKNOWN_COMMAND;
    if(strcmp(parts[1], "1") != 0) return ERR_UNSUPPORTED_VERSION;
    if(copy_val(app_id, app_id_size, parts[2], 0) != 0) return ERR_BAD_FORMAT;
    return PROTO_OK;
}

ProtocolErrorCode parser_parse_sensor_sample(DeviceType type, const char *value, SensorSnapshot *res){
    
}