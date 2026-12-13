# protocol.md

Giải thích `include/protocol.h` cho cả nhóm. `protocol.h` là nơi **duy nhất** định nghĩa hằng số, tên command, mã lỗi và timeout. Không tự khai báo lại các giá trị này ở module khác.

Người phụ trách: Người 1. Muốn đổi hoặc thêm hằng số thì làm theo mục 16.4 của `00_Ke_hoach_va_phan_cong.md`.

Cách dùng:

```c
#include "protocol.h"
```

Header chỉ chứa `#define` và `enum`. Không có struct và không có hàm. Mỗi module tự quyết định cách lưu và parse message, nhưng phải dùng đúng các hằng số bên dưới.

---

## 1. Quy tắc message

| Quy tắc | Giá trị |
|---|---|
| Discovery | UDP broadcast, cổng `DISCOVERY_PORT` (37020) |
| Điều khiển | TCP, mỗi message là một frame |
| Frame | 4 byte độ dài (unsigned, network byte order) + payload |
| Payload | ASCII, tối đa `MAX_PAYLOAD_SIZE` (4096) byte, không chứa newline hoặc byte NUL |
| Phân tách trường | ký tự `\|` |
| Cặp key-value trong `INFO` | `key=value`, các cặp cách nhau bằng `;` |

Hệ quả:

- Không trường nào được chứa ký tự `|`. Client phải từ chối password, tên vườn hoặc giá trị có ký tự này trước khi gửi.
- `TCP_FRAME_HEADER_SIZE` (4) là kích thước header của frame. Độ dài trong header **không** tính 4 byte này.
- Buffer nhận phải có thêm 1 byte cho `'\0'`: dùng `char buf[MAX_PAYLOAD_SIZE + 1]`. Bên nhận tự thêm `'\0'` sau khi đọc đủ payload.

---

## 2. Cổng mạng

| Hằng số | Giá trị | Dùng cho |
|---|---:|---|
| `DISCOVERY_PORT` | 37020 | Mọi thiết bị lắng nghe UDP; Controller gửi broadcast tới cổng này |
| `DEFAULT_PORT_SENSOR` | 41001 | TCP của Sensor |
| `DEFAULT_PORT_IRRIGATION` | 41002 | TCP của Irrigation |
| `DEFAULT_PORT_FERTILIZER` | 41003 | TCP của Fertilizer |
| `DEFAULT_PORT_LIGHT` | 41004 | TCP của Light |

Controller **không** hard-code cổng TCP. Nó lấy cổng từ response `DEVICE` và lấy IP từ địa chỉ nguồn của gói UDP.

---

## 3. Kích thước buffer

Các hằng `MAX_*_LEN` là **kích thước mảng `char` đã gồm byte `'\0'`**. Đừng cộng thêm 1 lần nữa.

| Hằng số | Giá trị | Dùng cho |
|---|---:|---|
| `MAX_APP_ID_LEN` | 32 | App ID, ví dụ `APP-7F3A91C2` |
| `MAX_DEVICE_ID_LEN` | 32 | Device ID, ví dụ `DEV-S01` |
| `MAX_DEVICE_NAME_LEN` | 64 | Tên thiết bị |
| `MAX_PASSWORD_LEN` | 64 | Password (cũ và mới) |
| `MAX_TOKEN_LEN` | 65 | Token: 64 ký tự hex + `'\0'` |
| `MAX_CMD_NAME_LEN` | 32 | Tên command |
| `MAX_KEY_LEN` | 32 | Tên tham số, ví dụ `CONCENTRATION_G_PER_L` |
| `MAX_VALUE_LEN` | 128 | Giá trị tham số |
| `MAX_MSG_LEN` | 256 | Thông điệp trong `OK` và `ERROR` |

Khi copy vào mảng, dùng hàm có giới hạn (`snprintf`, hoặc kiểm tra độ dài trước). Nếu trường dài hơn mảng thì trả lỗi, không cắt âm thầm.

---

## 4. Timeout và thông số thời gian

Đơn vị là giây, trừ khi ghi khác. Mục 3.9 của file 00 là bản mô tả đầy đủ; bảng dưới là tóm tắt.

| Hằng số | Giá trị | Bên áp dụng | Ý nghĩa |
|---|---:|---|---|
| `DISCOVERY_TIMEOUT_SEC` | 3 | Client | Tổng thời gian chờ response sau khi gửi `DISCOVER` |
| `CONNECT_TIMEOUT_SEC` | 3 | Client | Chờ TCP connect |
| `HELLO_TIMEOUT_SEC` | 5 | Server | Chờ nhận `HELLO` sau khi accept; hết hạn thì đóng kết nối |
| `IO_TIMEOUT_SEC` | 5 | Cả hai | Mỗi lần `recv()`/`send()` khi đang truyền frame; Client dùng để chờ response |
| `SESSION_IDLE_TIMEOUT_SEC` | 60 | Server | Không có request mới thì thu hồi token, đóng kết nối |
| `KEEPALIVE_INTERVAL_SEC` | 20 | Client | Không gửi gì trong khoảng này thì gửi `GET_INFO` để giữ session |
| `SENSOR_POLL_INTERVAL_SEC` | 5 | Client | Chu kỳ đọc Sensor; chỉ chuyển tiếp khi có mẫu mới |
| `SENSOR_FRESH_SEC` | 660 | Irrigation, Fertilizer | Hạn dùng của snapshot, tính từ lúc thiết bị nhận |
| `SCHEDULER_TICK_SEC` | 1 | Thiết bị | Chu kỳ kiểm tra timer và lịch |
| `MANUAL_OVERRIDE_SEC` | 60 | Thiết bị | Sau lệnh thủ công, tự động và lịch không được ghi đè |
| `FERTILIZE_DURATION_SEC` | 5 | Fertilizer | Thời lượng một chu kỳ bón mô phỏng |
| `FERTILIZER_COOLDOWN_SEC` | 60 | Fertilizer | Thời gian nghỉ giữa hai chu kỳ bón |

Giá trị mặc định và miền hợp lệ:

| Hằng số | Giá trị | Ý nghĩa |
|---|---:|---|
| `DEFAULT_SAMPLE_INTERVAL_MIN` | 5 | Chu kỳ lấy mẫu mặc định của Sensor (phút) |
| `MIN_SAMPLE_INTERVAL_MIN` | 1 | Nhỏ nhất cho `SAMPLE_INTERVAL_MIN` |
| `MAX_SAMPLE_INTERVAL_MIN` | 10 | Lớn nhất cho `SAMPLE_INTERVAL_MIN` |
| `DEFAULT_WATER_DURATION_SEC` | 10 | Thời lượng tưới mặc định (giây) |

Ràng buộc giữa các giá trị:

- `SENSOR_FRESH_SEC` (660) = chu kỳ lấy mẫu lớn nhất (10 phút) + 60 giây dự phòng. Nếu đổi `MAX_SAMPLE_INTERVAL_MIN` thì phải đổi `SENSOR_FRESH_SEC`.
- `KEEPALIVE_INTERVAL_SEC` (20) phải nhỏ hơn `SESSION_IDLE_TIMEOUT_SEC` (60).
- Người dùng nhập password **trước** khi `connect()`, vì Server chỉ chờ `HELLO` trong 5 giây.

---

## 5. Command và response

### 5.1. Tên message

| Hằng số | Chuỗi | Hướng | Dùng khi |
|---|---|---|---|
| `CMD_DISCOVER` | `DISCOVER` | Client → thiết bị (UDP) | Tìm thiết bị |
| `RESP_DEVICE` | `DEVICE` | Thiết bị → Client (UDP) | Trả thông tin nhận diện |
| `CMD_HELLO` | `HELLO` | Client → thiết bị | Xác thực |
| `RESP_AUTH_OK` | `AUTH_OK` | Thiết bị → Client | Xác thực thành công |
| `RESP_AUTH_FAIL` | `AUTH_FAIL` | Thiết bị → Client | Sai thông tin xác thực |
| `CMD_GET_INFO` | `GET_INFO` | Client → thiết bị | Lấy thông tin |
| `CMD_CONTROL` | `CONTROL` | Client → thiết bị | Bật/tắt nguồn |
| `CMD_SET_PARAM` | `SET_PARAM` | Client → thiết bị | Đặt tham số, hoặc chuyển dữ liệu cảm biến |
| `CMD_MANUAL` | `MANUAL` | Client → thiết bị | Điều khiển thủ công |
| `CMD_CHANGE_PASSWORD` | `CHANGE_PASSWORD` | Client → thiết bị | Đổi password |
| `RESP_OK` | `OK` | Thiết bị → Client | Thành công |
| `RESP_INFO` | `INFO` | Thiết bị → Client | Kết quả `GET_INFO` |
| `RESP_ERROR` | `ERROR` | Thiết bị → Client | Lỗi |

### 5.2. Định dạng

Số `1` ở `DISCOVER`, `DEVICE`, `HELLO`, `AUTH_*` là `PROTOCOL_VERSION`. Số `<id>` ở các command sau xác thực là Request ID. Đây là hai khái niệm khác nhau.

Discovery (UDP):

```text
DISCOVER|1|<app_id>
DEVICE|1|<device_id>|<device_type>|<tcp_port>|<device_name>
```

Xác thực (TCP, bắt buộc là message đầu tiên):

```text
HELLO|1|<app_id>|<password>
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Command sau xác thực. Request ID bắt đầu từ 2 và tăng dần trong một kết nối:

```text
GET_INFO|<id>|<token>
CONTROL|<id>|<token>|POWER|ON
CONTROL|<id>|<token>|POWER|OFF
SET_PARAM|<id>|<token>|<key>|<value>
MANUAL|<id>|<token>|<action>|<args>
CHANGE_PASSWORD|<id>|<token>|<old_password>|<new_password>
```

Response. Request ID trong response phải trùng request:

```text
OK|<id>|<message>
INFO|<id>|<device_id>|<device_type>|<key=value;key=value>
ERROR|<id>|<error_code>|<message>
```

Nếu không đọc được Request ID, Server dùng `0` (ví dụ `ERROR|0|UNSUPPORTED_VERSION|...` và `ERROR|0|DEVICE_BUSY|...`).

### 5.3. Giá trị chuẩn

| Hằng số | Chuỗi | Ghi chú |
|---|---|---|
| `VAL_ON` | `ON` | Cho `POWER` và các tham số bật/tắt |
| `VAL_OFF` | `OFF` | |
| `VAL_NONE` | `-` | Dùng khi `MANUAL` không có tham số: `MANUAL\|5\|<token>\|PUMP_ON\|-` |
| `CTRL_KEY_POWER` | `POWER` | Key của `CONTROL` |

Loại thiết bị (trường `<device_type>`):

| Hằng số | Chuỗi |
|---|---|
| `DEV_TYPE_STR_SENSOR` | `SENSOR` |
| `DEV_TYPE_STR_IRRIGATION` | `IRRIGATION` |
| `DEV_TYPE_STR_FERTILIZER` | `FERTILIZER` |
| `DEV_TYPE_STR_LIGHT` | `LIGHT` |

---

## 6. Tham số theo từng thiết bị

### Sensor

| Hằng số | Chuỗi | Dùng ở | Ghi chú |
|---|---|---|---|
| `PARAM_SAMPLE_INTERVAL_MIN` | `SAMPLE_INTERVAL_MIN` | `SET_PARAM` | Số nguyên từ `MIN_SAMPLE_INTERVAL_MIN` đến `MAX_SAMPLE_INTERVAL_MIN` |
| `INFO_KEY_HUMIDITY` | `HUMIDITY` | `INFO` | Độ ẩm đất (%) |
| `INFO_KEY_N` | `N` | `INFO` | Nitrogen |
| `INFO_KEY_P` | `P` | `INFO` | Phosphorus |
| `INFO_KEY_K` | `K` | `INFO` | Potassium |
| `INFO_KEY_LAST_UPDATE` | `LAST_UPDATE` | `INFO` | Thời điểm lấy mẫu gần nhất. Client dùng giá trị này để biết có mẫu mới |

### Irrigation

| Hằng số | Chuỗi | Ghi chú |
|---|---|---|
| `PARAM_HMIN` | `HMIN` | `0 <= HMIN < HMAX <= 100` |
| `PARAM_HMAX` | `HMAX` | |
| `PARAM_SCHEDULE` | `SCHEDULE` | Dạng `06:00,17:30` |
| `PARAM_WATER_DURATION_SEC` | `WATER_DURATION_SEC` | Lớn hơn 0 |
| `PARAM_AUTO_ENABLED` | `AUTO_ENABLED` | `ON` hoặc `OFF` |
| `MANUAL_ACT_PUMP_ON` | `PUMP_ON` | Action của `MANUAL` |
| `MANUAL_ACT_PUMP_OFF` | `PUMP_OFF` | Action của `MANUAL` |

### Fertilizer

| Hằng số | Chuỗi | Ghi chú |
|---|---|---|
| `PARAM_NMIN` | `NMIN` | Không âm |
| `PARAM_PMIN` | `PMIN` | Không âm |
| `PARAM_KMIN` | `KMIN` | Không âm |
| `PARAM_CONCENTRATION` | `CONCENTRATION_G_PER_L` | Lớn hơn 0 (g/L) |
| `PARAM_VOLUME` | `VOLUME_L` | Lớn hơn 0 (lít) |
| `PARAM_AUTO_ENABLED` | `AUTO_ENABLED` | Dùng chung hằng số với Irrigation |
| `MANUAL_ACT_FERTILIZE` | `FERTILIZE` | Action của `MANUAL` |

Khối lượng phân mô phỏng: `CONCENTRATION_G_PER_L * VOLUME_L` (gram).

### Light

| Hằng số | Chuỗi | Ghi chú |
|---|---|---|
| `PARAM_POWER_WATT` | `POWER_WATT` | Lớn hơn 0 |
| `PARAM_SCHEDULE` | `SCHEDULE` | Dạng `18:00-22:00`; cho phép qua nửa đêm. Dùng chung hằng số với Irrigation, nhưng định dạng khác |
| `PARAM_SCHEDULE_ENABLED` | `SCHEDULE_ENABLED` | `ON` hoặc `OFF` |
| `MANUAL_ACT_LIGHT_ON` | `LIGHT_ON` | Action của `MANUAL` |
| `MANUAL_ACT_LIGHT_OFF` | `LIGHT_OFF` | Action của `MANUAL` |

### Dữ liệu cảm biến chuyển tiếp

Controller đọc Sensor rồi chuyển cho thiết bị khác bằng `SET_PARAM`. Đây là dữ liệu đầu vào cho logic tự động, không phải cấu hình của người dùng.

| Hằng số | Chuỗi | Gửi tới |
|---|---|---|
| `PARAM_SENSOR_HUMIDITY` | `SENSOR_HUMIDITY` | Irrigation |
| `PARAM_SENSOR_N` | `SENSOR_N` | Fertilizer |
| `PARAM_SENSOR_P` | `SENSOR_P` | Fertilizer |
| `PARAM_SENSOR_K` | `SENSOR_K` | Fertilizer |

Fertilizer phải nhận theo thứ tự N, P, K, trong vòng `IO_TIMEOUT_SEC` kể từ `SENSOR_N`. Mỗi mẫu chỉ được gửi một lần.

`protocol.h` chưa định nghĩa key trong `INFO` của Irrigation, Fertilizer và Light (như `POWER`, `PUMP_STATE`, `FERTILIZING`, `LIGHT_STATE`). Các key này theo mục 14 của file 03; Client đọc chúng như chuỗi.

---

## 7. Enum

### `DeviceType`

```c
DEVICE_UNKNOWN = 0, DEVICE_SENSOR, DEVICE_IRRIGATION, DEVICE_FERTILIZER, DEVICE_LIGHT
```

- `DEVICE_UNKNOWN` (0) dùng khi chuỗi loại thiết bị không nhận ra được. `DEVICE_SENSOR` bằng 1.
- Không dùng giá trị enum làm chỉ số mảng và không lưu số này vào file hay gửi qua mạng. Qua mạng và trong file luôn dùng chuỗi `DEV_TYPE_STR_*`.
- File 03 mục 3.2 từng định nghĩa `DeviceType` riêng. Phải bỏ định nghĩa đó và include `protocol.h`, nếu không sẽ lỗi biên dịch.

### `CommandType`

```c
CMD_TYPE_UNKNOWN = 0, CMD_TYPE_HELLO, CMD_TYPE_GET_INFO, CMD_TYPE_CONTROL,
CMD_TYPE_SET_PARAM, CMD_TYPE_MANUAL, CMD_TYPE_CHANGE_PASSWORD
```

Dùng ở Server để phân loại command sau khi parse tên. Tên có tiền tố `CMD_TYPE_` để không trùng với macro chuỗi `CMD_*` ở mục 5.1. Command không nhận ra thì `CMD_TYPE_UNKNOWN`, Server trả `UNKNOWN_COMMAND`.

### `ProtocolErrorCode`

| Enum | Chuỗi gửi trong message | Khi nào |
|---|---|---|
| `PROTO_OK` (0) | — | Không lỗi |
| `ERR_BAD_FORMAT` | `ERR_STR_BAD_FORMAT` | Sai cấu trúc, thiếu hoặc thừa trường |
| `ERR_UNKNOWN_COMMAND` | `ERR_STR_UNKNOWN_COMMAND` | Command không tồn tại |
| `ERR_UNAUTHORIZED` | `ERR_STR_UNAUTHORIZED` | Chưa xác thực hoặc token sai |
| `ERR_INVALID_ARGUMENT` | `ERR_STR_INVALID_ARGUMENT` | Giá trị không hợp lệ |
| `ERR_UNSUPPORTED_COMMAND` | `ERR_STR_UNSUPPORTED_COMMAND` | Thiết bị không hỗ trợ command này |
| `ERR_UNSUPPORTED_VERSION` | `ERR_STR_UNSUPPORTED_VERSION` | Protocol version không hỗ trợ |
| `ERR_DEVICE_BUSY` | `ERR_STR_DEVICE_BUSY` | Thiết bị đang có Client khác |
| `ERR_INTERNAL_ERROR` | `ERR_STR_INTERNAL_ERROR` | Lỗi nội bộ |
| `ERR_INVALID_CREDENTIALS` | `ERR_STR_INVALID_CREDENTIALS` | Sai password; chỉ dùng trong `AUTH_FAIL` |

Enum dùng trong code; chuỗi `ERR_STR_*` dùng khi gửi qua mạng. Mỗi lỗi có đúng một cặp tương ứng.

### `FrameStatus`

Giá trị trả về của `send_frame()` và `recv_frame()`.

| Enum | Giá trị | Ý nghĩa | Xử lý |
|---|---:|---|---|
| `FRAME_OK` | 0 | Thành công | Tiếp tục |
| `FRAME_EOF` | -1 | Bên kia đã đóng kết nối | Đóng socket, thu hồi session |
| `FRAME_ERR_TIMEOUT` | -2 | Quá `IO_TIMEOUT_SEC` hoặc timeout của giai đoạn đó | Đóng kết nối |
| `FRAME_ERR_TOO_LARGE` | -3 | Độ dài trong header vượt `MAX_PAYLOAD_SIZE`, hoặc không vừa buffer | Đóng kết nối |
| `FRAME_ERR_INVALID` | -4 | Frame sai: độ dài bằng 0, hoặc dữ liệu không hợp lệ | Đóng kết nối |
| `FRAME_ERR_IO` | -5 | Lỗi socket khác | Đóng kết nối |

- Mọi giá trị khác `FRAME_OK` đều âm. Kiểm tra bằng `rc != FRAME_OK` hoặc `rc < 0`; không so sánh với `-1` để nhận biết "lỗi".
- `EINTR` được xử lý bên trong hàm (thử lại), không trả ra ngoài.
- Sau mọi lỗi frame, kết nối coi như không còn đồng bộ, nên phải đóng thay vì đọc tiếp.

---

## 8. Việc cần làm theo vai trò

**Người 2 (Client):**
- Dùng `CMD_*`, `PARAM_*`, `VAL_*` thay vì gõ chuỗi trực tiếp.
- Tự parse response bằng cách tách theo `|`; kiểm tra số trường và Request ID.
- Dùng `DISCOVERY_TIMEOUT_SEC`, `CONNECT_TIMEOUT_SEC`, `IO_TIMEOUT_SEC`, `KEEPALIVE_INTERVAL_SEC`, `SENSOR_POLL_INTERVAL_SEC`.

**Người 3 (Device Logic):**
- Dùng `SENSOR_FRESH_SEC`, `MANUAL_OVERRIDE_SEC`, `FERTILIZE_DURATION_SEC`, `FERTILIZER_COOLDOWN_SEC`, `SCHEDULER_TICK_SEC`, `MIN/MAX_SAMPLE_INTERVAL_MIN`.
- Bỏ `DeviceType` riêng, include `protocol.h`.
- Kiểm tra miền giá trị tham số trong logic; không phụ thuộc vào Client.

**Người 1 (Server):**
- Dùng `HELLO_TIMEOUT_SEC`, `SESSION_IDLE_TIMEOUT_SEC`, `IO_TIMEOUT_SEC`.
- Chuyển `ProtocolErrorCode` thành chuỗi `ERR_STR_*` khi tạo `ERROR`.

---

## 9. Thay đổi so với các file kế hoạch

Khi `protocol.h` và file kế hoạch khác nhau, **`protocol.h` là bản đúng**. Các điểm lệch đã biết:

| Nội dung | File kế hoạch | `protocol.h` |
|---|---|---|
| Mã trả về của framing | File 01 mục 3.3: `-1` lỗi, `-2` peer đóng, `-3` timeout | `FrameStatus` ở mục 7 |
| Tên enum command | File 01 mục 10.1: `CMD_GET_INFO`… | `CMD_TYPE_*` |
| `DeviceType` | File 03 mục 3.2 tự định nghĩa; file 00, 01 bắt đầu từ `DEVICE_SENSOR = 0` | Có thêm `DEVICE_UNKNOWN = 0` |
| Tên hằng độ dài | File 01: `MAX_TOKEN_LENGTH`, `MAX_APP_ID_LENGTH`… | `MAX_TOKEN_LEN`, `MAX_APP_ID_LEN`… (đã gồm `'\0'`) |