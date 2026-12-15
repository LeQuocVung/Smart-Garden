#ifndef DISPATCHER_H
#define DISPATCHER_H

#include "auth.h"
#include "protocol.h"
#include "device_logic.h"
#include "parser.h"
#include "sensor_snapshot.h"

#include <stddef.h>

/*
 * Điều phối một payload command (sau khi đã xác thực HELLO).
 * - payload: chuỗi ASCII đã nhận từ frame (sẽ bị tách token bởi parser_split).
 * - response / response_size: buffer ghi chuỗi phản hồi (OK|..., INFO|..., ERROR|...).
 * - out_close_session: đặt thành 1 nếu phiên cần đóng sau khi gửi phản hồi (vd: CHANGE_PASSWORD thành công).
 * Trả về 0 nếu đã tạo phản hồi hợp lệ, -1 nếu lỗi tham số/nội bộ nghiêm trọng.
 */
int dispatch_command(AuthManager *auth, int client_fd, DeviceType device_type, const char *device_id, const char *device_type_str, char *payload, char *response, size_t response_size, int *out_close_session);

#endif