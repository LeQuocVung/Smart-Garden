#include "../../include/dispatcher.h"
#include "../../include/logger.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define INFO_BODY_MAX 2048

static const char *error_code_str(ProtocolErrorCode code) {
    switch (code) {
        case ERR_BAD_FORMAT:          return ERR_STR_BAD_FORMAT;
        case ERR_UNKNOWN_COMMAND:     return ERR_STR_UNKNOWN_COMMAND;
        case ERR_UNAUTHORIZED:        return ERR_STR_UNAUTHORIZED;
        case ERR_INVALID_ARGUMENT:    return ERR_STR_INVALID_ARGUMENT;
        case ERR_UNSUPPORTED_COMMAND: return ERR_STR_UNSUPPORTED_COMMAND;
        case ERR_UNSUPPORTED_VERSION: return ERR_STR_UNSUPPORTED_VERSION;
        case ERR_DEVICE_BUSY:         return ERR_STR_DEVICE_BUSY;
        case ERR_INTERNAL_ERROR:      return ERR_STR_INTERNAL_ERROR;
        case ERR_INVALID_CREDENTIALS: return ERR_STR_INVALID_CREDENTIALS;
        case ERR_INVALID_STATE:       return ERR_STR_INVALID_STATE;
        default:                      return ERR_STR_INTERNAL_ERROR;
    }
}

static void format_error(char *resp, size_t resp_size, uint32_t req_id, ProtocolErrorCode code, const char *msg) {
    snprintf(resp, resp_size, "%s|%u|%s|%s", RESP_ERROR, req_id, error_code_str(code), msg ? msg : "Error");
}

static void format_ok(char *resp, size_t resp_size, uint32_t req_id, const char *msg) {
    snprintf(resp, resp_size, "%s|%u|%s", RESP_OK, req_id, msg ? msg : "OK");
}

static ProtocolErrorCode map_logic_rc(int rc) {
    switch (rc) {
        case DL_OK:                 return PROTO_OK;
        case DL_ERR_INVALID_ARG:    return ERR_INVALID_ARGUMENT;
        case DL_ERR_UNSUPPORTED:    return ERR_UNSUPPORTED_COMMAND;
        case DL_ERR_INVALID_STATE:  return ERR_INVALID_STATE;
        case DL_ERR_INTERNAL:
        default:                    return ERR_INTERNAL_ERROR;
    }
}

static const char *logic_err_msg(int rc, const char *fallback) {
    switch (rc) {
        case DL_ERR_INVALID_ARG:    return "Invalid argument";
        case DL_ERR_UNSUPPORTED:    return "Unsupported operation";
        case DL_ERR_INVALID_STATE:  return "Invalid state";
        case DL_ERR_INTERNAL:       return "Internal logic error";
        default:                    return fallback ? fallback : "Error";
    }
}

static int parse_power_value(const char *value, int *out_enabled) {
    if (!value || !out_enabled) return -1;
    if (strcasecmp(value, VAL_ON) == 0) {
        *out_enabled = 1;
        return 0;
    }
    if (strcasecmp(value, VAL_OFF) == 0) {
        *out_enabled = 0;
        return 0;
    }
    return -1;
}

int dispatch_command(AuthManager *auth, int client_fd, DeviceType device_type, const char *device_id, const char *device_type_str, char *payload, char *response, size_t response_size, int *out_close_session) {
    if (out_close_session) *out_close_session = 0;
    if (!auth || client_fd < 0 || !device_id || !device_type_str || !payload || !response || response_size == 0) {
        return -1;
    }

    char *parts[MAX_PARSER_PARTS] = {NULL};
    int count = 0;
    if (parser_split(payload, parts, &count) != PROTO_OK || count < 1) {
        format_error(response, response_size, 0, ERR_BAD_FORMAT, "Invalid message format");
        return 0;
    }

    CommandType cmd = CMD_TYPE_UNKNOWN;
    ProtocolErrorCode cmd_rc = parser_get_cmd(parts[0], &cmd);
    if (cmd_rc != PROTO_OK) {
        uint32_t req_id = 0;
        if (count >= 2 && parts[1][0] != '\0') {
            char *end = NULL;
            errno = 0;
            unsigned long v = strtoul(parts[1], &end, 10);
            if (errno == 0 && end && *end == '\0' && v <= UINT32_MAX) {
                req_id = (uint32_t)v;
            }
        }
        format_error(response, response_size, req_id, ERR_UNKNOWN_COMMAND, "Unknown command");
        return 0;
    }

    if (cmd == CMD_TYPE_HELLO) {
        format_error(response, response_size, 0, ERR_BAD_FORMAT, "Unexpected HELLO in session");
        return 0;
    }

    uint32_t req_id = 0;
    char token[MAX_TOKEN_LEN];

    if (cmd == CMD_TYPE_GET_INFO) {
        if (parser_parse_get_info(parts, count, &req_id, token, sizeof(token)) != PROTO_OK) {
            format_error(response, response_size, 0, ERR_BAD_FORMAT, "Invalid GET_INFO format");
            return 0;
        }
        if (auth_validate_token(auth, client_fd, token) != 0) {
            format_error(response, response_size, req_id, ERR_UNAUTHORIZED, "Invalid or expired token");
            return 0;
        }

        char info_data[INFO_BODY_MAX];
        int lrc = device_logic_get_info(info_data, sizeof(info_data));
        if (lrc != DL_OK) {
            format_error(response, response_size, req_id, map_logic_rc(lrc),
                         logic_err_msg(lrc, "Failed to get device info"));
            return 0;
        }
        snprintf(response, response_size, "%s|%u|%s|%s|%s",
                 RESP_INFO, req_id, device_id, device_type_str, info_data);
        return 0;
    }

    if (cmd == CMD_TYPE_CONTROL) {
        char key[MAX_KEY_LEN];
        char value[MAX_VALUE_LEN];
        if (parser_parse_control(parts, count, &req_id, token, sizeof(token), key, sizeof(key), value, sizeof(value)) != PROTO_OK) {
            format_error(response, response_size, 0, ERR_BAD_FORMAT, "Invalid CONTROL format");
            return 0;
        }
        if (auth_validate_token(auth, client_fd, token) != 0) {
            format_error(response, response_size, req_id, ERR_UNAUTHORIZED, "Invalid or expired token");
            return 0;
        }
        if (strcmp(key, CTRL_KEY_POWER) != 0) {
            format_error(response, response_size, req_id, ERR_UNSUPPORTED_COMMAND, "Unsupported control key");
            return 0;
        }

        int enabled = 0;
        if (parse_power_value(value, &enabled) != 0) {
            format_error(response, response_size, req_id, ERR_INVALID_ARGUMENT, "Invalid POWER value");
            return 0;
        }

        int lrc = device_logic_set_power(enabled);
        if (lrc != DL_OK) {
            format_error(response, response_size, req_id, map_logic_rc(lrc), logic_err_msg(lrc, "Failed to set power"));
            return 0;
        }
        format_ok(response, response_size, req_id, "POWER_CHANGED");
        return 0;
    }

    if (cmd == CMD_TYPE_SET_PARAM) {
        char key[MAX_KEY_LEN];
        char value[MAX_VALUE_LEN];
        if (parser_parse_set_param(parts, count, &req_id, token, sizeof(token), key, sizeof(key), value, sizeof(value)) != PROTO_OK) {
            format_error(response, response_size, 0, ERR_BAD_FORMAT, "Invalid SET_PARAM format");
            return 0;
        }
        if (auth_validate_token(auth, client_fd, token) != 0) {
            format_error(response, response_size, req_id, ERR_UNAUTHORIZED, "Invalid or expired token");
            return 0;
        }

        if (strcmp(key, PARAM_SENSOR_SAMPLE) == 0) {
            SensorSnapshot snap;
            ProtocolErrorCode prc = parser_parse_sensor_sample(device_type, value, &snap);
            if (prc != PROTO_OK) {
                format_error(response, response_size, req_id, prc, "Invalid SENSOR_SAMPLE");
                return 0;
            }
            int lrc = device_logic_apply_snapshot(&snap);
            if (lrc != DL_OK) {
                format_error(response, response_size, req_id, map_logic_rc(lrc), logic_err_msg(lrc, "Failed to apply sensor sample"));
                return 0;
            }
            format_ok(response, response_size, req_id, "SAMPLE_ACCEPTED");
            return 0;
        }

        int lrc = device_logic_set_param(key, value);
        if (lrc != DL_OK) {
            format_error(response, response_size, req_id, map_logic_rc(lrc), logic_err_msg(lrc, "Invalid parameter"));
            return 0;
        }
        format_ok(response, response_size, req_id, "PARAMETER_UPDATED");
        return 0;
    }

    if (cmd == CMD_TYPE_MANUAL) {
        char action[MAX_KEY_LEN];
        char args[MAX_VALUE_LEN];
        if (parser_parse_manual(parts, count, &req_id, token, sizeof(token), action, sizeof(action), args, sizeof(args)) != PROTO_OK) {
            format_error(response, response_size, 0, ERR_BAD_FORMAT, "Invalid MANUAL format");
            return 0;
        }
        if (auth_validate_token(auth, client_fd, token) != 0) {
            format_error(response, response_size, req_id, ERR_UNAUTHORIZED, "Invalid or expired token");
            return 0;
        }

        int lrc = device_logic_manual(action, args);
        if (lrc != DL_OK) {
            char reason[96];
            if (lrc == DL_ERR_INVALID_STATE) {
                device_logic_manual_reason(reason, sizeof(reason));
            } else {
                snprintf(reason, sizeof(reason), "%s", logic_err_msg(lrc, "Manual action failed"));
            }
            format_error(response, response_size, req_id, map_logic_rc(lrc), reason);
            return 0;
        }
        format_ok(response, response_size, req_id, "MANUAL_ACTION_COMPLETED");
        return 0;
    }

    if (cmd == CMD_TYPE_CHANGE_PASSWORD) {
        char old_pw[MAX_PASSWORD_LEN];
        char new_pw[MAX_PASSWORD_LEN];
        if (parser_parse_change_password(parts, count, &req_id, token, sizeof(token), old_pw, sizeof(old_pw), new_pw, sizeof(new_pw)) != PROTO_OK) {
            format_error(response, response_size, 0, ERR_BAD_FORMAT,
                         "Invalid CHANGE_PASSWORD format");
            return 0;
        }

        int arc = auth_change_password(auth, client_fd, token, old_pw, new_pw);
        /* Chi ghi ket qua, khong ghi password hay token */
        log_event(device_id, "AUTH", "CHANGE_PASSWORD",
                  arc == 0 ? "SUCCESS" : arc == -2 ? ERR_STR_UNAUTHORIZED :
                  arc == -3 ? "SAVE_FAILED" : "REJECTED");
        if (arc == -2) {
            format_error(response, response_size, req_id, ERR_UNAUTHORIZED, "Invalid or expired token");
            return 0;
        }
        if (arc == -3) {
            format_error(response, response_size, req_id, ERR_INTERNAL_ERROR, "Could not save new password");
            return 0;
        }
        if (arc != 0) {
            format_error(response, response_size, req_id, ERR_INVALID_ARGUMENT, "Invalid old or new password");
            return 0;
        }

        if (out_close_session) *out_close_session = 1;
        format_ok(response, response_size, req_id, "PASSWORD_CHANGED");
        return 0;
    }

    format_error(response, response_size, 0, ERR_UNKNOWN_COMMAND, "Unhandled command");
    return 0;
}