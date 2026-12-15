<<<<<<< HEAD
# KẾ HOẠCH VÀ PHÂN CÔNG DỰ ÁN

## Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động

---

# 1. Tổng quan dự án

## 1.1. Mục tiêu

Xây dựng ứng dụng bằng ngôn ngữ C mô phỏng hệ thống chăm sóc vườn cây tự động thông qua giao tiếp mạng.

Hệ thống gồm hai thành phần chính:

**1. Device Simulator**

Mô phỏng các thiết bị chăm sóc vườn cây:

- Cảm biến môi trường (Sensor).
- Thiết bị tưới nước (Irrigation).
- Thiết bị bón phân NPK (Fertilizer).
- Đèn quang hợp (Light).

Mỗi thiết bị hoạt động như một tiến trình độc lập, có ID duy nhất, loại thiết bị, mật khẩu và cổng TCP điều khiển riêng.

Thiết bị có khả năng:

- Phát hiện yêu cầu tìm kiếm từ Controller.
- Trả lời thông tin nhận diện qua UDP.
- Nhận kết nối TCP.
- Xác thực ứng dụng.
- Cấp token cho phiên kết nối.
- Nhận lệnh cấu hình và điều khiển.
- Mô phỏng trạng thái hoạt động.
- Tự động thực hiện chức năng theo điều kiện và lịch đã cấu hình.
- Ghi log hoạt động.

**2. Controller Client**

Là chương trình phía người dùng, cho phép:

- Quản lý nhiều khu vườn.
- Tìm kiếm thiết bị trong mạng LAN.
- Thêm thiết bị vào vườn.
- Kết nối và xác thực với thiết bị.
- Đổi mật khẩu thiết bị.
- Xem thông tin và trạng thái thiết bị.
- Cấu hình các thông số hoạt động.
- Điều khiển thiết bị thủ công.
- Theo dõi hoạt động của hệ thống.

Đây là ứng dụng mô phỏng. Giá trị cảm biến được sinh giả lập; bơm nước, phân bón và đèn được mô phỏng bằng trạng thái và log, không yêu cầu phần cứng thật.

## 1.2. Phạm vi triển khai

Ngôn ngữ: C.

Môi trường triển khai mục tiêu: Linux.

Các công nghệ chính:

- TCP Socket.
- UDP Socket và Broadcast.
- POSIX Threads (`pthread`).
- Mutex và Condition Variable.
- File I/O.
- Cấu trúc dữ liệu và xử lý chuỗi.

Hệ thống được triển khai thành hai executable chính:

- `device_simulator`: chương trình mô phỏng một thiết bị.
- `garden_client`: chương trình điều khiển và quản lý vườn.

Mỗi lần chạy `device_simulator` sẽ mô phỏng một thiết bị. Do đó, muốn chạy bốn loại thiết bị thì khởi chạy bốn tiến trình riêng biệt.

---

# 2. Kiến trúc tổng thể

## 2.1. Mô hình tiến trình

- Mỗi thiết bị mô phỏng chạy như một tiến trình độc lập.
- Mỗi thiết bị có `device_id`, `device_type`, mật khẩu và cổng TCP riêng.
- Tất cả thiết bị cùng lắng nghe gói UDP Broadcast trên một cổng discovery cố định.
- Controller gửi UDP Broadcast để tìm thiết bị.
- Thiết bị nhận được yêu cầu sẽ trả lời unicast về địa chỉ và cổng nguồn của Controller.
- Controller sử dụng IP nhận được từ UDP source address và TCP port trong response để kết nối trực tiếp tới thiết bị.
- Sau khi kết nối TCP, Controller thực hiện xác thực và điều khiển.
- Controller có thể quản lý nhiều vườn; mỗi vườn lưu danh sách thiết bị đã thêm.

## 2.2. Sơ đồ kiến trúc

```text
                         CONTROLLER CLIENT
                 +--------------------------------+
                 | Garden Manager                 |
                 | Device Discovery (UDP)         |
                 | TCP Connection / Authentication|
                 | Device Control                 |
                 | Sensor Data Relay              |
                 | CLI                            |
                 +---------------+----------------+
                                 |
                 UDP Broadcast   |    TCP Unicast
                  (Discovery)    |   (Authentication/
                                 |       Control)
             +-------------------+--------------------+
             |                   |                    |
    +--------v--------+  +-------v---------+  +--------v---------+
    | Sensor Device   |  | Irrigation      |  | Fertilizer       |
    |                 |  | Device          |  | Device           |
    | UDP Discovery   |  | UDP Discovery   |  | UDP Discovery    |
    | TCP Server      |  | TCP Server      |  | TCP Server       |
    | Sensor Logic    |  | Pump Logic      |  | NPK Logic        |
    | Sampling Thread |  | Scheduler       |  | Scheduler        |
    +-----------------+  +-----------------+  +------------------+
             |
    +--------v--------+
    | Light Device    |
    |                 |
    | UDP Discovery   |
    | TCP Server      |
    | Light Logic     |
    | Scheduler       |
    +-----------------+
```

## 2.3. Phân lớp trách nhiệm

Hệ thống chia thành các lớp:

**Networking Layer**

Chịu trách nhiệm:

- Socket.
- Bind, listen, accept.
- Send/receive.
- TCP framing.
- UDP discovery.
- Quản lý kết nối.

**Protocol Layer**

Chịu trách nhiệm:

- Định dạng message.
- Command.
- Response.
- Error code.
- Request ID.
- Token.
- Kiểm tra dữ liệu đầu vào.

**Device Domain Layer**

Chịu trách nhiệm:

- Trạng thái thiết bị.
- Dữ liệu cảm biến.
- Logic tưới nước.
- Logic bón phân.
- Logic đèn.
- Scheduler.
- Các điều kiện tự động hóa.

**Application Layer**

Chịu trách nhiệm:

- Quản lý vườn.
- Quản lý danh sách thiết bị.
- Giao diện dòng lệnh.
- Gửi lệnh và hiển thị kết quả.

**Persistence / Logging Layer**

Chịu trách nhiệm:

- Đọc file cấu hình.
- Lưu thông tin thiết bị.
- Ghi log.
- Lưu thông tin vườn.

Nguyên tắc quan trọng: Không đặt logic tưới nước, bón phân hoặc điều khiển đèn trực tiếp trong hàm xử lý socket.

Server chỉ tiếp nhận request, xác thực, kiểm tra dữ liệu rồi gọi hàm nghiệp vụ tương ứng.

---

# 3. Giao thức mạng thống nhất

Đây là phần quan trọng nhất để ba thành viên có thể phát triển độc lập.

Cả nhóm phải sử dụng cùng một protocol. Không tự ý thay đổi tên command, thứ tự trường hoặc định dạng response sau khi đã thống nhất.

## 3.1. Quy định chung

| Thuộc tính | Giá trị |
|---|---|
| Protocol Version | 1 |
| Discovery Protocol | UDP Broadcast |
| Discovery Port | 37020 |
| Control Protocol | TCP |
| TCP Framing | 4-byte length + payload |
| Byte Order | Network Byte Order |
| Payload Encoding | ASCII |
| Maximum Payload | 4096 bytes |
| Field Separator | `\|` |
| INFO Key-Value Separator | `=` |
| INFO Pair Separator | `;` |

Protocol Version là phiên bản quy tắc giao tiếp. Nhóm chỉ triển khai Version 1, không cần triển khai Version 2.

Cần phân biệt:

- Protocol Version: xác định cấu trúc và quy tắc giao tiếp.
- Request ID: xác định một request cụ thể để ghép với response tương ứng.

Ví dụ:

```text
HELLO|1|APP-001|123456
```

Số `1` là Protocol Version.

```text
GET_INFO|2|TOKEN_XYZ
```

Số `2` là Request ID.

## 3.2. UDP Discovery

Cổng UDP Discovery: `37020`.

Controller gửi Broadcast:

```text
DISCOVER|1|<app_id>
```

Ví dụ:

```text
DISCOVER|1|APP-001
```

Thiết bị trả lời Unicast:

```text
DEVICE|1|<device_id>|<device_type>|<tcp_port>|<device_name>
```

Ví dụ:

```text
DEVICE|1|DEV-S01|SENSOR|41001|Soil-Sensor
```

Các loại thiết bị hợp lệ:

- `SENSOR`
- `IRRIGATION`
- `FERTILIZER`
- `LIGHT`

Quy định:

1. Tất cả thiết bị lắng nghe UDP `INADDR_ANY:37020` trên Linux, đặt `SO_REUSEADDR` trước khi bind để bốn tiến trình cùng nhận broadcast.
2. Controller gửi Broadcast đến `255.255.255.255:37020` hoặc broadcast address phù hợp với LAN.
3. Thiết bị trả lời unicast về địa chỉ IP và UDP port nguồn của Controller.
4. Controller lấy IP từ địa chỉ nguồn của datagram, không lấy IP từ payload.
5. Discovery chỉ cung cấp thông tin nhận diện và cổng TCP.
6. Discovery không chứa password hoặc token.
7. Discovery không cho phép điều khiển thiết bị.

Controller đặt timeout cho quá trình scan là `DISCOVERY_TIMEOUT_SEC` = 3 giây (mục 3.9), và loại bỏ kết quả trùng lặp theo `device_id`.

## 3.3. TCP Framing

TCP là một luồng byte. Một lần `send()` không nhất thiết tương ứng với một lần `recv()`.

Vì vậy, mọi TCP message đều phải được đóng gói theo cấu trúc:

```text
+-------------------------------+---------------------------+
| 4-byte payload length (N)     | N bytes payload           |
| unsigned, network byte order  | ASCII text                 |
+-------------------------------+---------------------------+
```

Quy định:

- Header là số nguyên unsigned 32-bit.
- Sử dụng `htonl()` khi gửi và `ntohl()` khi nhận.
- Header chỉ biểu diễn số byte của payload.
- Không tính 4 byte header vào length.
- Không tính byte `\0` do chương trình tự thêm vào buffer.
- Payload tối đa 4096 byte.
- Payload chỉ chứa ASCII in được. `|` dùng để tách trường, không có escape. Giữ các trường rỗng khi tách để từ chối message sai. Buffer nhận cần 4097 byte để chứa payload 4096 byte và NUL.

Ví dụ payload:

```text
GET_INFO|2|TOKEN_XYZ
```

Nếu payload có độ dài N byte thì frame được gửi như sau:

1. Gửi 4 byte biểu diễn N.
2. Gửi N byte payload.

Dùng chung `framing.h`. `deadline` là mốc tuyệt đối theo đồng hồ monotonic.

```c
int send_all(int fd, const void *buffer, size_t length,
             const struct timespec *deadline);

int recv_all(int fd, void *buffer, size_t length,
             const struct timespec *deadline);

int send_frame(int fd, const char *payload, const struct timespec *deadline);

int recv_frame(int fd, char *buffer, size_t capacity,
               const struct timespec *deadline);
```

Yêu cầu xử lý:

- Phải xử lý trường hợp send/recv chỉ truyền một phần dữ liệu.
- Phải xử lý `EINTR`.
- Phải xử lý peer đóng kết nối.
- Phải xử lý timeout theo mục 3.9.
- Phải kiểm tra length trước khi đọc payload.
- Từ chối frame có length bằng 0 hoặc vượt giới hạn.
- Receiver tự thêm `\0` sau khi đọc đủ payload.
- Không dùng `strlen()` trên buffer nhận trước khi đảm bảo chuỗi kết thúc hợp lệ.

## 3.4. TCP Handshake và Authentication

Sau khi TCP connect thành công, Client bắt buộc gửi `HELLO` trước.

Request:

```text
HELLO|1|<app_id>|<password>
```

Ví dụ:

```text
HELLO|1|APP-001|123456
```

Trong đó:

- `HELLO`: command.
- `1`: Protocol Version.
- `APP-001`: Application ID.
- `123456`: password.

Nếu xác thực thành công, Server trả:

```text
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
```

Ví dụ:

```text
AUTH_OK|1|DEV-S01|TOKEN_XYZ|SENSOR|Soil-Sensor
```

Nếu xác thực thất bại:

```text
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Nếu Protocol Version không được hỗ trợ:

```text
ERROR|0|UNSUPPORTED_VERSION|Protocol version not supported
```

Quy định:

1. Message đầu tiên sau TCP connect phải là HELLO.
2. Chỉ HELLO được phép gửi trước xác thực.
3. Server kiểm tra cú pháp App ID (`APP-` + chữ, số, `_` hoặc `-`, tối đa 63 byte cả chuỗi) và password. Client giữ App ID qua các lần chạy.
4. Nếu xác thực thành công, Server tạo token ngẫu nhiên.
5. Token được gắn với Application ID và phiên TCP hiện tại. Các giá trị TOKEN trong ví dụ chỉ là ký hiệu.
6. Mọi command sau xác thực phải có token hợp lệ.
7. Token chỉ được chấp nhận trên đúng kết nối đã cấp token.
8. Khi disconnect, token của phiên đó bị thu hồi.
9. Khi đổi password, lưu password mới, thu hồi token, gửi ACK cuối rồi đóng phiên. Nếu lưu thất bại, giữ password và phiên cũ.

Token phải được tạo bằng nguồn ngẫu nhiên của hệ điều hành, ví dụ `/dev/urandom` trên Linux. Không sử dụng `rand()` làm cơ chế tạo token bảo mật.

Lưu ý: Password truyền qua TCP thường trong bản mô phỏng LAN chưa phải giải pháp bảo mật production. Không ghi password hoặc token vào log.

## 3.5. Request ID

Sau khi nhận `AUTH_OK`, Client bắt đầu sử dụng Request ID từ `2`.

Request ID tăng dần trong một kết nối TCP.

Ví dụ:

```text
GET_INFO|2|TOKEN_XYZ
SET_PARAM|3|TOKEN_XYZ|HMIN|30
CONTROL|4|TOKEN_XYZ|POWER|ON
MANUAL|5|TOKEN_XYZ|PUMP_ON|-
```

Server phải trả về đúng Request ID tương ứng.

Ví dụ:

```text
INFO|2|DEV-I01|IRRIGATION|POWER=ON;PUMP_STATE=OFF;AUTO_ENABLED=ON;HMIN=30;HMAX=70;SCHEDULE=06:00,17:30;WATER_DURATION_SEC=10;CURRENT_HUMIDITY=45;SENSOR_DATA_VALID=YES
OK|3|PARAMETER_UPDATED
OK|4|POWER_CHANGED
OK|5|MANUAL_ACTION_COMPLETED
```

Request ID không phải Protocol Version.

Trong bản đầu, Client chỉ gửi một request và chờ response tương ứng trước khi gửi request tiếp theo. Không cần triển khai nhiều request đồng thời trên cùng một connection.

## 3.6. Cấu trúc các command

Tất cả message dưới đây đều là payload, phải được đóng gói bằng TCP framing.

| Chức năng | Request |
|---|---|
| Lấy thông tin | `GET_INFO\|<id>\|<token>` |
| Bật thiết bị | `CONTROL\|<id>\|<token>\|POWER\|ON` |
| Tắt thiết bị | `CONTROL\|<id>\|<token>\|POWER\|OFF` |
| Đặt tham số | `SET_PARAM\|<id>\|<token>\|<key>\|<value>` |
| Điều khiển thủ công | `MANUAL\|<id>\|<token>\|<action>\|<args>` |
| Đổi mật khẩu | `CHANGE_PASSWORD\|<id>\|<token>\|<old_password>\|<new_password>` |

Response thành công:

```text
OK|<id>|<message>
```

Response lấy thông tin:

```text
INFO|<id>|<device_id>|<device_type>|<key=value;key=value>
```

Response lỗi:

```text
ERROR|<id>|<error_code>|<message>
```

Các mã lỗi:

| Error Code | Ý nghĩa |
|---|---|
| `BAD_FORMAT` | Message sai định dạng |
| `UNKNOWN_COMMAND` | Command không tồn tại |
| `UNAUTHORIZED` | Chưa xác thực hoặc token không hợp lệ |
| `INVALID_ARGUMENT` | Giá trị không hợp lệ |
| `INVALID_STATE` | Trạng thái hiện tại không cho phép thao tác |
| `UNSUPPORTED_COMMAND` | Thiết bị không hỗ trợ command |
| `UNSUPPORTED_VERSION` | Protocol Version không hỗ trợ |
| `DEVICE_BUSY` | Thiết bị đang có Client khác điều khiển |
| `INTERNAL_ERROR` | Lỗi xử lý nội bộ |

Nếu message sai định dạng đến mức không đọc được Request ID, Server có thể trả ID `0` rồi đóng kết nối.

## 3.7. Quy ước tham số theo loại thiết bị

### Sensor

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `SAMPLE_INTERVAL_MIN` | Integer | Chu kỳ lấy mẫu, 1–10 phút, mặc định 5 |

INFO trả về:

- `HUMIDITY`: độ ẩm đất (%).
- `N`: hàm lượng Nitrogen (mg/kg).
- `P`: hàm lượng Phosphorus (mg/kg).
- `K`: hàm lượng Potassium (mg/kg).
- `SAMPLE_INTERVAL_MIN`: chu kỳ lấy mẫu.
- `LAST_UPDATE`: thời điểm lấy mẫu, Unix timestamp UTC. `SAMPLE_ID` có dạng `boot_id.sequence`, với ID lần chạy dạng hex và số thứ tự mẫu dạng số nguyên dương. `SAMPLE_AGE_SEC` là tuổi mẫu theo đồng hồ monotonic.
- `POWER` là `ON/OFF`, `SENSOR_DATA_VALID` là `YES/NO`. Khi Sensor tắt, dừng lấy mẫu, trả các trường mẫu bằng `-`. Bật lại lấy mẫu mới. Sensor không hỗ trợ `MANUAL`.

### Irrigation

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `HMIN` | Float | Ngưỡng độ ẩm thấp |
| `HMAX` | Float | Ngưỡng độ ẩm cao |
| `SCHEDULE` | String | Danh sách giờ tưới |
| `WATER_DURATION_SEC` | Integer | Thời lượng tưới |
| `AUTO_ENABLED` | ON/OFF | Bật/tắt tự động |

Điều kiện:

```text
0 <= HMIN < HMAX <= 100
```

Dùng `HUMIDITY_RANGE|hmin,hmax` trong một `SET_PARAM` để đổi cả cặp. Đổi một ngưỡng thì kiểm tra cùng ngưỡng còn lại.

SCHEDULE sử dụng định dạng:

```text
06:00,17:30
```

Manual action:

- `PUMP_ON`
- `PUMP_OFF`

### Fertilizer

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `NMIN` | Float | Ngưỡng N |
| `PMIN` | Float | Ngưỡng P |
| `KMIN` | Float | Ngưỡng K |
| `CONCENTRATION_G_PER_L` | Float | Nồng độ phân, gam/lít |
| `VOLUME_L` | Float | Lượng nước, lít |
| `AUTO_ENABLED` | ON/OFF | Bật/tắt tự động |

Điều kiện:

- N/P/K và các ngưỡng dùng mg/kg, miền mô phỏng 0–1000. Từ chối giá trị số không hữu hạn.
- CONCENTRATION_G_PER_L > 0.
- VOLUME_L > 0.

Khối lượng phân mô phỏng:

```text
fertilizer_mass = CONCENTRATION_G_PER_L * VOLUME_L
```

Đơn vị kết quả: gram.

Manual action:

- `FERTILIZE`

### Light

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `POWER_WATT` | Float | Công suất đèn |
| `SCHEDULE` | String | Khoảng thời gian bật |
| `SCHEDULE_ENABLED` | ON/OFF | Bật/tắt lịch |

Ví dụ:

```text
18:00-22:00
```

Manual action:

- `LIGHT_ON`
- `LIGHT_OFF`

## 3.8. Chia sẻ dữ liệu Sensor

Controller đọc Sensor qua `GET_INFO` và chỉ chuyển tiếp mẫu hợp lệ cho thiết bị cùng vườn. Mỗi vườn có tối đa một Sensor; mỗi Device ID thuộc tối đa một vườn trong Controller. Irrigation và Fertilizer khai báo `SENSOR_SOURCE_ID` trong cấu hình khởi động.

Mỗi đích nhận trọn mẫu qua một `SET_PARAM` với key `SENSOR_SAMPLE`. Irrigation nhận `source_id,sample_id,age_sec,humidity`. Fertilizer nhận `source_id,sample_id,age_sec,n,p,k`. Controller tính thêm thời gian mẫu chờ tại Client vào tuổi mẫu.

Đích chỉ cập nhật sau khi kiểm tra nguồn, tuổi dưới `SENSOR_FRESH_SEC` và đủ giá trị. Hạn cục bộ bằng thời gian còn lại của mẫu khi nhận. ACK là `OK|<id>|SAMPLE_ACCEPTED`. Controller theo dõi ACK riêng cho từng đích; mất ACK thì thử lại mẫu hiện tại còn hạn khi đã kết nối lại. Đích nhận lặp cùng ID sẽ ACK nhưng không gia hạn mẫu hoặc kích hoạt lại. Dấu vết chống lặp được giữ qua reconnect trong vòng đời tiến trình đích.

## 3.9. Timeout và thông số thời gian (bảng chuẩn)

Đây là nguồn duy nhất cho các giá trị thời gian. Ba file nhiệm vụ phải dùng đúng bảng này. Các hằng số được định nghĩa một lần trong `protocol.h`; muốn đổi giá trị phải theo mục 16.4.

| Hằng số | Giá trị | Bên áp dụng | Ý nghĩa và xử lý khi hết hạn |
|---|---:|---|---|
| `DISCOVERY_TIMEOUT_SEC` | 3 giây | Client | Tổng thời gian chờ response sau khi gửi DISCOVER; hết hạn thì kết thúc quét |
| `CONNECT_TIMEOUT_SEC` | 3 giây | Client | Chờ TCP connect; hết hạn thì đóng socket, báo lỗi |
| `HELLO_TIMEOUT_SEC` | 5 giây | Server | Nhận trọn frame HELLO, tính từ lúc accept; hết hạn thì đóng kết nối |
| `IO_TIMEOUT_SEC` | 5 giây | Cả hai | Deadline chung cho cả frame. Client dùng một deadline cho cả lần gửi và nhận phản hồi. Hết hạn thì đóng kết nối |
| `SESSION_IDLE_TIMEOUT_SEC` | 60 giây | Server | Sau AUTH_OK không nhận request mới thì thu hồi token, đóng kết nối |
| `KEEPALIVE_INTERVAL_SEC` | 20 giây | Client | Session không gửi request nào trong khoảng này thì gửi `GET_INFO` để giữ kết nối |
| `SENSOR_POLL_INTERVAL_SEC` | 5 giây | Client | Chu kỳ đọc Sensor để phát hiện mẫu mới |
| `SENSOR_FRESH_SEC` | 660 giây | Irrigation, Fertilizer | Tuổi tối đa tính từ lúc Sensor tạo mẫu |
| `SCHEDULER_TICK_SEC` | 1 giây | Thiết bị | Chu kỳ kiểm tra timer và lịch |
| `MANUAL_OVERRIDE_SEC` | 60 giây | Thiết bị | Thời gian tự động và lịch không được ghi đè lệnh thủ công |
| `FERTILIZE_DURATION_SEC` | 5 giây | Fertilizer | Thời lượng một chu kỳ bón mô phỏng |
| `FERTILIZER_COOLDOWN_SEC` | 60 giây | Fertilizer | Thời gian nghỉ, tính từ lúc chu kỳ bón kết thúc |

Tham số người dùng cấu hình:

| Key | Mặc định | Miền hợp lệ |
|---|---:|---|
| `SAMPLE_INTERVAL_MIN` | 5 phút | Số nguyên 1–10 |
| `WATER_DURATION_SEC` | 10 giây | Số nguyên lớn hơn 0 |

Quy tắc kèm theo:

1. Controller đọc Sensor mỗi 5 giây, theo dõi việc gửi theo `SAMPLE_ID` và thiết bị đích.
2. `SENSOR_FRESH_SEC` bằng chu kỳ lấy mẫu lớn nhất (10 phút) cộng 60 giây dự phòng, nên dữ liệu không hết hạn giữa hai lần lấy mẫu bình thường.
3. Timeout và thời lượng đo bằng `CLOCK_MONOTONIC`. Lịch tưới, lịch đèn và timestamp trong log dùng giờ hệ thống.
4. Không dùng `sleep()` dài để chờ hết thời lượng.

---

# 4. Quyết định kiến trúc và cấu hình

## 4.1. Device ID

Mỗi tiến trình có một Device ID duy nhất trong mạng LAN.

Quy ước đặt tên:

| Loại | Device ID ví dụ |
|---|---|
| Sensor | `DEV-S01` |
| Irrigation | `DEV-I01` |
| Fertilizer | `DEV-F01` |
| Light | `DEV-L01` |

Device ID được cấu hình trong file config, không sinh ngẫu nhiên mỗi lần chạy.

## 4.2. TCP Port

Để demo dễ dàng, sử dụng port tĩnh:

| Thiết bị | TCP Port |
|---|---:|
| Sensor | 41001 |
| Irrigation | 41002 |
| Fertilizer | 41003 |
| Light | 41004 |

Tất cả thiết bị cùng sử dụng UDP port `37020`.

## 4.3. Kết nối đồng thời

Trong phiên bản đầu, mỗi thiết bị chỉ phục vụ một Client điều khiển tại một thời điểm.

Nếu có Client thứ hai kết nối khi thiết bị đang được sử dụng:

- Thiết bị từ chối kết nối điều khiển.
- Trả về lỗi `DEVICE_BUSY` nếu có thể xử lý request phù hợp.
- Khi Client hiện tại disconnect, thiết bị cho phép Client mới kết nối.

Không cần triển khai quản lý nhiều session đồng thời trên cùng một thiết bị trong bản đầu.

## 4.4. Token và session

- Token được tạo sau khi xác thực thành công.
- Token gắn với đúng TCP connection.
- Không chia sẻ token giữa các thiết bị.
- Khi disconnect, token bị thu hồi.
- Khi đổi mật khẩu, token hiện tại bị thu hồi.
- Không lưu token hoặc password trong log.

## 4.5. Chính sách điều khiển thủ công và tự động

`POWER OFF` dừng cơ cấu. Timer kết thúc chu kỳ vẫn có hiệu lực trong 60 giây override. MANUAL có hỗ trợ nhưng đang tắt nguồn trả `INVALID_STATE`.

**Irrigation**

- Khi `AUTO_ENABLED=OFF`, scheduler không tự tưới.
- Manual control vẫn hoạt động.
- Khi độ ẩm `< HMIN`, yêu cầu tưới.
- Tại thời điểm lịch, chỉ tưới nếu độ ẩm `<= HMAX`.
- Hai điều kiện phải gọi chung một hàm bắt đầu tưới.
- Không được để hai chu trình tưới chạy đồng thời.

**Fertilizer**

- Khi `AUTO_ENABLED=OFF`, scheduler không tự bón.
- Khi có snapshot sensor mới, kiểm tra N/P/K.
- Nếu một hoặc nhiều giá trị thấp hơn ngưỡng, kích hoạt tối đa một chu trình bón cho snapshot đó.
- Mỗi snapshot chỉ được xử lý một lần; giữa hai chu kỳ bón phải nghỉ `FERTILIZER_COOLDOWN_SEC` = 60 giây.

**Light**

- Khi `SCHEDULE_ENABLED=OFF`, scheduler không điều khiển đèn theo lịch.
- Manual ON/OFF ghi đè trạng thái lịch trong `MANUAL_OVERRIDE_SEC` = 60 giây.
- Sau đó scheduler trở lại điều khiển theo lịch.

---

## 4.6. Cấu hình và lưu dữ liệu

Chạy `./device_simulator <file cấu hình>`. Người 1 đọc metadata và truyền `DeviceConfig` gồm loại thiết bị, đường dẫn khởi động và đường dẫn lưu tham số cho Người 3. Thứ tự áp dụng là mặc định → file khởi động → `data/devices/<device_id>/settings.conf`. Password runtime ở file riêng do Người 1 quản lý, ưu tiên hơn password khởi động. Nếu ghi file thất bại thì giữ giá trị hiện hành.

---

# 5. Phạm vi chức năng chi tiết

## 5.1. Chức năng chung của thiết bị

Mỗi thiết bị phải có:

- Device ID.
- Device Type.
- Device Name.
- Password.
- TCP Port.
- Trạng thái hoạt động.
- UDP Discovery.
- TCP Server.
- Authentication.
- Token.
- GET_INFO.
- SET_PARAM.
- CONTROL.
- MANUAL.
- CHANGE_PASSWORD.
- Logging.

## 5.2. Sensor

- Lấy mẫu mỗi T phút.
- Sinh độ ẩm đất.
- Sinh N, P, K.
- Giá trị cảm biến nằm trong miền hợp lệ.
- Có thể sinh biến động ngẫu nhiên có giới hạn.
- GET_INFO trả dữ liệu mới nhất.
- Có thời gian cập nhật gần nhất.
- Cho phép cấu hình chu kỳ lấy mẫu.

## 5.3. Irrigation

- Cấu hình HMIN và HMAX.
- Cấu hình lịch tưới.
- Cấu hình thời lượng tưới.
- Bật/tắt chế độ tự động.
- Tưới khi độ ẩm dưới HMIN.
- Tưới theo lịch nếu độ ẩm không vượt HMAX.
- Bơm thủ công.
- Trả về trạng thái bơm hiện tại.

## 5.4. Fertilizer

- Cấu hình NMIN, PMIN, KMIN.
- Cấu hình nồng độ phân C.
- Cấu hình lượng nước V.
- Bật/tắt chế độ tự động.
- Kiểm tra NPK từ snapshot sensor.
- Tính khối lượng phân mô phỏng C * V.
- Bón thủ công.
- Trả về trạng thái bón phân.

## 5.5. Light

- Cấu hình công suất P (W).
- Cấu hình lịch bật/tắt.
- Bật/tắt chế độ lịch.
- Bật/tắt thủ công.
- Trả về trạng thái đèn.

---

# 6. Phân công 3 thành viên

## 6.1. Tổng quan

| Thành viên | Phụ trách chính | Kết quả bàn giao |
|---|---|---|
| Người 1 | Server Networking & Security | TCP server, UDP discovery responder, framing, authentication, token, password change, parser, dispatcher, thread pool |
| Người 2 | Controller Client & Garden Management | UDP scan, TCP client, quản lý vườn, CLI, cấu hình, gửi lệnh, hiển thị thông tin, tích hợp end-to-end |
| Người 3 | Device Logic & Automation | Sensor, irrigation, fertilizer, light, scheduler, DeviceContext, logging và API nghiệp vụ |

## 6.2. Người 1 — Server Networking & Security

Phụ trách:

1. Tạo TCP socket server.
2. Bind và listen trên port của thiết bị.
3. Accept kết nối từ Client.
4. Tạo UDP socket nhận Broadcast.
5. Xử lý yêu cầu DISCOVER.
6. Trả lời DEVICE qua UDP unicast.
7. Cài đặt TCP framing.
8. Cài đặt send_all và recv_all.
9. Cài đặt send_frame và recv_frame.
10. Parse message.
11. Kiểm tra số trường và dữ liệu đầu vào.
12. Xử lý HELLO và xác thực password.
13. Sinh token.
14. Quản lý session.
15. Xử lý đổi password.
16. Xây dựng Command Dispatcher.
17. Tích hợp với API logic của Người 3.
18. Xây dựng Thread Pool.
19. Xử lý lỗi và đóng kết nối an toàn.

Các file phụ trách chính:

```text
include/
    protocol.h

src/common/
    framing.c
    parser.c

src/device_server/
    device_server.c
    discovery.c
    auth.c
    worker_pool.c
    dispatcher.c
```

Người 1 không viết logic tưới/bón/đèn trực tiếp trong server.

## 6.3. Người 2 — Controller Client & Garden Management

Phụ trách:

1. Tạo UDP socket.
2. Gửi Broadcast DISCOVER.
3. Nhận DEVICE response.
4. Lưu danh sách thiết bị được phát hiện.
5. Loại bỏ thiết bị trùng ID.
6. Hiển thị danh sách thiết bị.
7. Quản lý nhiều vườn.
8. Thêm/xóa thiết bị khỏi vườn.
9. Lưu danh sách vườn.
10. Kết nối TCP tới thiết bị.
11. Gửi HELLO.
12. Xử lý AUTH_OK và AUTH_FAIL.
13. Quản lý token phía Client.
14. Gửi GET_INFO.
15. Gửi SET_PARAM.
16. Gửi CONTROL và MANUAL.
17. Gửi CHANGE_PASSWORD.
18. Hiển thị response và error.
19. Đọc dữ liệu sensor.
20. Chuyển tiếp snapshot sensor cho Irrigation và Fertilizer.
21. Chủ trì kiểm thử tích hợp toàn hệ thống.

Các file phụ trách chính:

```text
include/
    garden.h
    tcp_client.h

src/client/
    main.c
    discovery_client.c
    tcp_client.c
    garden.c
    cli.c
```

Người 2 không tự cài đặt logic nghiệp vụ của thiết bị. Client gửi lệnh và hiển thị kết quả.

## 6.4. Người 3 — Device Logic & Automation

Phụ trách:

1. Thiết kế DeviceContext.
2. Thiết kế cấu trúc trạng thái chung.
3. Thiết kế SensorSnapshot.
4. Cài đặt mô phỏng cảm biến.
5. Cài đặt chu kỳ lấy mẫu.
6. Cài đặt logic tưới nước.
7. Cài đặt logic bón phân.
8. Cài đặt logic đèn.
9. Cài đặt scheduler.
10. Cài đặt manual override.
11. Nhận và lưu snapshot sensor từ Controller.
12. Kiểm tra miền giá trị tham số.
13. Xử lý trạng thái thiết bị.
14. Ghi log.
15. Bảo vệ dữ liệu dùng chung bằng mutex.
16. Cung cấp API cho Người 1 gọi.

Các file phụ trách chính:

```text
include/
    device_state.h
    sensor_snapshot.h
    device_logic.h

src/device_logic/
    device.c
    sensor.c
    irrigation.c
    fertilizer.c
    light.c
    scheduler.c

src/common/
    logger.c
```

Người 3 không tự tạo TCP server riêng. Server của Người 1 sẽ gọi các hàm nghiệp vụ do Người 3 cung cấp.

## 6.5. Trách nhiệm tích hợp

Người 1:

- Đảm bảo Server hoạt động theo protocol.
- Cung cấp interface cho Client và Device Logic.
- Hỗ trợ xử lý lỗi networking.

Người 2:

- Chủ trì chạy thử toàn hệ thống.
- Kiểm tra luồng giao tiếp Client–Device.
- Kiểm tra các kịch bản thực tế của người dùng.
- Tổng hợp lỗi tích hợp.

Người 3:

- Đảm bảo các hàm logic hoạt động độc lập.
- Kiểm tra trạng thái và dữ liệu thiết bị.
- Phối hợp Người 1 để tích hợp logic vào Dispatcher.

Cả ba cùng chịu trách nhiệm review protocol và kiểm thử nghiệm thu.

---

# 7. Cấu trúc dữ liệu và interface chung

Đây là phần phải thống nhất trước khi code song song.

## 7.1. protocol.h

Người 1 chịu trách nhiệm.

Header này chứa:

- Protocol version.
- UDP discovery port.
- TCP port mặc định.
- Maximum payload size.
- Device type.
- Command code.
- Error code.
- Các prototype framing.
- Các hằng số chung.

Ví dụ định hướng:

```c
#define PROTOCOL_VERSION 1
#define DISCOVERY_PORT 37020
#define MAX_PAYLOAD_SIZE 4096

typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;
```

Các giá trị thực tế phải được cả nhóm thống nhất và chỉ định nghĩa một lần.

## 7.2. Kiểu dữ liệu dùng chung

`DeviceType` chỉ định nghĩa ở `protocol.h`. Người 3 giữ `DeviceState` trong `device_state.h` và `SensorSnapshot` trong `sensor_snapshot.h` (file 03, mục 10.4). Controller dùng lại các kiểu chung.

## 7.3. device_logic.h

Người 3 sở hữu bộ API `device_logic_*` ở file 03, mục 3.3. Người 1 gọi qua header đó. `get_info` chỉ trả chuỗi `KEY=VALUE;KEY=VALUE` kèm NUL; Server ghép vỏ INFO. `apply_snapshot` nhận mẫu đã parse từ lệnh relay. `set_param` cập nhật cấu hình. Mã kết quả dùng bảng ở file 01, mục 7.4.

## 7.4. Client interface

Người 2 chịu trách nhiệm.

Client cần có các thành phần:

- DiscoveryResult.
- Garden.
- DeviceEntry.
- TCP connection information.
- Token/session information.
- Các hàm gửi và nhận frame.
- Các hàm gửi command.

Client chỉ lưu trạng thái cần thiết để quản lý và giao tiếp; không được thay thế trạng thái thực tế của Device Simulator.

---

# 8. Cấu trúc thư mục dự án

```text
garden-system/
|
|-- include/
|   |-- protocol.h
|   |-- common.h
|   |-- device_state.h
|   |-- sensor_snapshot.h
|   |-- device_logic.h
|   |-- garden.h
|   |-- tcp_client.h
|
|-- src/
|   |
|   |-- common/
|   |   |-- framing.c
|   |   |-- parser.c
|   |   |-- logger.c
|   |
|   |-- device_server/
|   |   |-- device_server.c
|   |   |-- discovery.c
|   |   |-- auth.c
|   |   |-- worker_pool.c
|   |   |-- dispatcher.c
|   |
|   |-- device_logic/
|   |   |-- device.c
|   |   |-- sensor.c
|   |   |-- irrigation.c
|   |   |-- fertilizer.c
|   |   |-- light.c
|   |   |-- scheduler.c
|   |
|   |-- client/
|       |-- main.c
|       |-- discovery_client.c
|       |-- tcp_client.c
|       |-- garden.c
|       |-- cli.c
|
|-- config/
|   |-- sensor.conf
|   |-- irrigation.conf
|   |-- fertilizer.conf
|   |-- light.conf
|
|-- logs/
|
|-- Makefile
|
|-- README.md
```

Có thể tách thêm file nếu cần, nhưng không nên chia quá nhỏ khi chưa cần thiết.

---

# 9. Đa luồng và đồng bộ

## 9.1. Phân biệt các khái niệm

**pthread_create()**

Là API tạo một thread mới.

Nếu mỗi lần accept một client lại tạo một thread riêng, đó là mô hình thread-per-connection.

**Thread Pool**

Là một nhóm worker thread được tạo sẵn. Công việc hoặc kết nối được đưa vào hàng đợi, worker lấy ra xử lý.

Thread Pool thường được triển khai bằng:

- `pthread_create()`
- `pthread_mutex_t`
- `pthread_cond_t`

**select(), poll(), epoll()**

Là các cơ chế I/O multiplexing, cho phép theo dõi nhiều socket.

`epoll` là API đặc trưng Linux, không phải Thread Pool.

## 9.2. Lựa chọn cho dự án

Đề xuất sử dụng pthread Thread Pool nhỏ, ví dụ 4 worker.

Luồng hoạt động:

1. Main thread tạo TCP socket.
2. Bind và listen.
3. Main thread accept kết nối.
4. Socket client được đưa vào bounded queue.
5. Worker lấy socket từ queue.
6. Worker xử lý handshake và request.
7. Khi Client disconnect hoặc lỗi, worker đóng socket và giải phóng session.

Ngoài ra:

- Một thread nhận UDP Discovery.
- Một thread scheduler/sampling cho logic thiết bị.
- Worker Pool xử lý TCP client.

## 9.3. Đồng bộ dữ liệu

Các dữ liệu dùng chung giữa thread phải được bảo vệ.

Ví dụ:

- SensorSnapshot.
- Trạng thái bơm.
- Trạng thái đèn.
- Các tham số cấu hình.
- Trạng thái AUTO_ENABLED.

Quy tắc:

1. Dùng mutex bảo vệ trạng thái dùng chung.
2. Không giữ mutex trong lúc `recv()` hoặc `send()` có thể block lâu.
3. Chỉ có một nơi quyết định trạng thái cuối cùng của bơm/đèn.
4. Scheduler và Manual Control phải dùng chung hàm điều khiển trạng thái.
5. Khi shutdown, phải dừng thread và giải phóng tài nguyên đúng cách.

## 9.4. Lựa chọn phạm vi

Không cần triển khai epoll trong bản đầu.

Nếu Thread Pool gây khó khăn khi tích hợp, có thể dùng thread-per-connection cho bản demo, nhưng cần thống nhất với giảng viên và các thành viên trước khi thay đổi thiết kế.

---

# 10. Kế hoạch triển khai theo giai đoạn

| Giai đoạn | Công việc | Người chính |
|---|---|---|
| 1. Chốt thiết kế | Protocol, command, cấu trúc dữ liệu, interface | Cả 3 |
| 2. Networking cơ bản | TCP connect/listen, framing, UDP discovery | Người 1 + 2 |
| 3. Device skeleton | DeviceContext, khởi tạo thiết bị | Người 3 |
| 4. Authentication | HELLO, password, token, session | Người 1 |
| 5. Client cơ bản | Scan, thêm thiết bị, kết nối, CLI | Người 2 |
| 6. Device logic | Sensor, irrigation, fertilizer, light | Người 3 |
| 7. Automation | Sampling, scheduler, điều kiện tự động | Người 3 |
| 8. Dispatcher | Gọi API logic theo command | Người 1 + 3 |
| 9. Cấu hình | GET_INFO, SET_PARAM, MANUAL | Cả 3 |
| 10. Integration | Ghép Client, Server và Device Logic | Cả 3 |
| 11. Test/demo | Chạy nhiều tiến trình, kiểm thử lỗi | Cả 3 |

## 10.1. Mốc bàn giao quan trọng

**Mốc 1: Chốt interface**

- Người 1 hoàn thành `protocol.h`.
- Người 3 hoàn thành bản đầu `device_state.h` và `device_logic.h`.
- Người 2 thống nhất cách dùng protocol phía Client.

Cả nhóm phải review các header này trước khi code song song.

**Mốc 2: Networking skeleton**

- Server nhận được TCP connection.
- Client kết nối được.
- Framing hoạt động.
- UDP Discovery tìm thấy thiết bị.

**Mốc 3: Authentication**

- HELLO đúng.
- Password sai bị từ chối.
- Password đúng nhận AUTH_OK.
- Token được kiểm tra.

**Mốc 4: Device logic**

- Bốn loại thiết bị khởi tạo được.
- GET_INFO hoạt động.
- SET_PARAM hoạt động.
- MANUAL hoạt động.

**Mốc 5: Integration**

- Controller điều khiển được cả bốn loại thiết bị.
- Sensor data được chuyển tới thiết bị tưới/bón.
- Scheduler hoạt động.
- Log được ghi.

---

# 11. Kịch bản demo bắt buộc

## 11.1. Discovery

1. Khởi chạy một Sensor.
2. Khởi chạy một Irrigation.
3. Khởi chạy một Fertilizer.
4. Khởi chạy một Light.
5. Chạy Controller.
6. Quét thiết bị.
7. Hiển thị ID, loại thiết bị, IP và TCP port.
8. Thêm thiết bị vào một vườn.

## 11.2. Authentication

1. Chọn một thiết bị.
2. Kết nối TCP.
3. Thử password sai trong phiên mới và xác nhận bị từ chối.
4. Kết nối lại với password đúng, kiểm tra AUTH_OK.
5. Ngắt kết nối rồi đăng nhập lại để kiểm tra phiên mới.

## 11.3. Device information

1. Lấy thông tin Sensor.
2. Lấy thông tin Irrigation.
3. Lấy thông tin Fertilizer.
4. Lấy thông tin Light.
5. Hiển thị các tham số và trạng thái.

## 11.4. Configuration

1. Thay đổi chu kỳ lấy mẫu Sensor.
2. Thay đổi HMIN/HMAX.
3. Thay đổi lịch tưới.
4. Thay đổi NMIN/PMIN/KMIN.
5. Thay đổi C và V.
6. Thay đổi công suất đèn.
7. Thay đổi lịch đèn.

## 11.5. Manual Control

1. Bật/tắt thiết bị.
2. Bật/tắt bơm.
3. Bón phân thủ công.
4. Bật/tắt đèn.
5. Kiểm tra trạng thái sau khi điều khiển.

## 11.6. Automatic Control

1. Dùng fixture ở file 03, mục 21. Chạy demo tự động trước MANUAL hoặc sau khi hết override.
2. Controller đọc dữ liệu.
3. Controller chuyển dữ liệu sang Irrigation và Fertilizer.
4. Nếu độ ẩm dưới HMIN, Irrigation tự tưới.
5. Nếu N/P/K thấp hơn ngưỡng, Fertilizer tự bón.
6. Light bật/tắt theo lịch.
7. Kiểm tra log của từng thiết bị.

## 11.7. Security và disconnect

1. Đổi password.
2. Password cũ không còn hợp lệ.
3. Password mới xác thực được.
4. Disconnect.
5. Token cũ không còn được chấp nhận.

---

# 12. Kiểm thử và xử lý lỗi

## 12.1. Networking

- Client gửi frame đầy đủ.
- Client gửi frame bị chia thành nhiều lần send.
- Server nhận frame bị chia thành nhiều lần recv.
- Client đóng kết nối giữa frame.
- Payload vượt giới hạn.
- Payload sai định dạng.
- Không nhận được UDP response.
- Thiết bị disconnect bất ngờ.

## 12.2. Authentication

- Password đúng.
- Password sai.
- Token sai.
- Token của thiết bị khác.
- Token sau disconnect.
- Đổi password.
- Kết nối khi thiết bị đang bận.

## 12.3. Device logic

- Giá trị sensor nằm trong miền hợp lệ.
- HMIN/HMAX hợp lệ.
- HMIN >= HMAX phải bị từ chối.
- C và V phải lớn hơn 0.
- NPK không âm.
- Scheduler không chạy khi AUTO_ENABLED=OFF.
- Không kích hoạt bơm hai lần đồng thời.
- Không bón phân liên tục trên cùng snapshot.

## 12.4. Threading

- Nhiều request liên tiếp.
- Client disconnect khi worker đang xử lý.
- Scheduler cập nhật trạng thái trong lúc Client GET_INFO.
- Manual Control xảy ra cùng thời điểm scheduler.
- Shutdown khi còn worker đang chờ.

---

# 13. Logging

Mỗi thiết bị có file log riêng.

Ví dụ:

```text
logs/
    DEV-S01.log
    DEV-I01.log
    DEV-F01.log
    DEV-L01.log
```

Mỗi log nên có:

- Timestamp.
- Device ID.
- Event.
- Source.
- Result.
- Thông tin cần thiết để debug.

Ví dụ:

```text
2026-12-08 08:00:00 | DEV-I01 | PUMP_ON | AUTO | SUCCESS
2026-12-08 08:05:00 | DEV-F01 | FERTILIZE | AUTO | SUCCESS
2026-12-08 08:10:00 | DEV-L01 | LIGHT_ON | SCHEDULE | SUCCESS
```

Không ghi password hoặc token vào log.

Nếu nhiều thread có thể ghi cùng một file, phải sử dụng mutex bảo vệ thao tác ghi.

---

# 14. Tiêu chí nghiệm thu và thang điểm

| Hạng mục | Điểm | Thành viên chính |
|---|---:|---|
| Xử lý truyền dòng | 1 | Người 1 |
| I/O socket trên Server | 2 | Người 1 |
| Xác thực truy cập điều khiển | 1 | Người 1 |
| Khởi tạo thông số thiết bị | 1 | Người 3 |
| Quét thiết bị | 2 | Người 1 + 2 |
| Kết nối thiết bị | 2 | Người 1 + 2 |
| Đổi mật khẩu | 1 | Người 1 + 2 |
| Bật/tắt | 1 | Người 1 + 3 |
| Thông số tưới nước | 1 | Người 2 + 3 |
| Thông số bón phân | 2 | Người 2 + 3 |
| Thông số đèn | 1 | Người 2 + 3 |
| Điều khiển trực tiếp | 1 | Người 2 + 3 |
| Lấy thông tin 4 loại thiết bị | 2 | Cả 3 |
| Log từng thiết bị | 1 | Người 3 |
| Quản lý vườn | 1 | Người 2 |
| **Tổng** | **20** | |

---

# 15. Những phần không nên làm sớm

Ưu tiên hoàn thành đầy đủ chức năng cơ bản trước.

Không nên làm sớm:

- GUI phức tạp.
- Database server.
- TLS.
- epoll.
- Hàng trăm thiết bị đồng thời.
- Giao thức JSON phức tạp.
- Hệ thống phân quyền nhiều cấp.
- Coordinator trung tâm phức tạp.

Các phần này có thể mở rộng sau khi hệ thống cơ bản hoạt động ổn định.

---

# 16. Quy tắc làm việc nhóm và Git

## 16.1. Repository

Cả nhóm sử dụng một repository chung.

Các nhánh:

```text
main
person1-server
person2-client
person3-device-logic
```

## 16.2. Quy tắc code

- Không tự ý thay đổi interface chung.
- Mỗi commit tập trung vào một chức năng.
- Không commit password thật.
- Không commit file log lớn.
- Không sửa module của thành viên khác nếu chưa trao đổi.
- Mỗi module phải có hướng dẫn build/run.
- Luôn giữ nhánh main ở trạng thái build được.

## 16.3. Thứ tự tích hợp

Xem lịch giao việc và mốc ghép phần việc ở [file 04](04_Todo_list.md).

```text
1. protocol.h
       |
2. device_state.h / device_logic.h
       |
3. Server skeleton
       |
4. Device logic
       |
5. Client
       |
6. Authentication + Dispatcher
       |
7. Integration
       |
8. Testing + Demo
```

## 16.4. Quy tắc khi thay đổi Protocol

Nếu cần bổ sung command hoặc tham số:

1. Người đề xuất mô tả chức năng.
2. Cả nhóm thống nhất request và response.
3. Người 1 cập nhật `protocol.h` và `protocol.md`.
4. Người 2 cập nhật Client.
5. Người 3 cập nhật Device Logic nếu cần.
6. Cả nhóm kiểm thử lại các chức năng liên quan.

Không tự thay đổi giao thức chỉ để phù hợp với code riêng của một thành viên.

---

# 17. Kết luận

Mục tiêu của dự án là xây dựng một hệ thống mô phỏng có giao tiếp mạng thực sự, trong đó mỗi thiết bị hoạt động độc lập và Controller quản lý, cấu hình, điều khiển chúng.

Ba thành viên có trách nhiệm chính riêng biệt:

- Người 1: giao tiếp mạng, protocol và bảo mật.
- Người 2: ứng dụng điều khiển, quản lý vườn và tích hợp.
- Người 3: mô phỏng thiết bị và tự động hóa.

Ba module phải tuân thủ các header và protocol chung.

Ưu tiên quan trọng nhất là hoàn thành một luồng hoạt động end-to-end:

```text
DISCOVERY
    |
TCP CONNECT
    |
AUTHENTICATION
    |
GET_INFO
    |
SET_PARAM / CONTROL
    |
DEVICE LOGIC
    |
RESPONSE
```

=======
# KẾ HOẠCH VÀ PHÂN CÔNG DỰ ÁN

## Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động

---

# 1. Tổng quan dự án

## 1.1. Mục tiêu

Xây dựng ứng dụng bằng ngôn ngữ C mô phỏng hệ thống chăm sóc vườn cây tự động thông qua giao tiếp mạng.

Hệ thống gồm hai thành phần chính:

**1. Device Simulator**

Mô phỏng các thiết bị chăm sóc vườn cây:

- Cảm biến môi trường (Sensor).
- Thiết bị tưới nước (Irrigation).
- Thiết bị bón phân NPK (Fertilizer).
- Đèn quang hợp (Light).

Mỗi thiết bị hoạt động như một tiến trình độc lập, có ID duy nhất, loại thiết bị, mật khẩu và cổng TCP điều khiển riêng.

Thiết bị có khả năng:

- Phát hiện yêu cầu tìm kiếm từ Controller.
- Trả lời thông tin nhận diện qua UDP.
- Nhận kết nối TCP.
- Xác thực ứng dụng.
- Cấp token cho phiên kết nối.
- Nhận lệnh cấu hình và điều khiển.
- Mô phỏng trạng thái hoạt động.
- Tự động thực hiện chức năng theo điều kiện và lịch đã cấu hình.
- Ghi log hoạt động.

**2. Controller Client**

Là chương trình phía người dùng, cho phép:

- Quản lý nhiều khu vườn.
- Tìm kiếm thiết bị trong mạng LAN.
- Thêm thiết bị vào vườn.
- Kết nối và xác thực với thiết bị.
- Đổi mật khẩu thiết bị.
- Xem thông tin và trạng thái thiết bị.
- Cấu hình các thông số hoạt động.
- Điều khiển thiết bị thủ công.
- Theo dõi hoạt động của hệ thống.

Đây là ứng dụng mô phỏng. Giá trị cảm biến được sinh giả lập; bơm nước, phân bón và đèn được mô phỏng bằng trạng thái và log, không yêu cầu phần cứng thật.

## 1.2. Phạm vi triển khai

Ngôn ngữ: C.

Môi trường triển khai mục tiêu: Linux.

Các công nghệ chính:

- TCP Socket.
- UDP Socket và Broadcast.
- POSIX Threads (`pthread`).
- Mutex và Condition Variable.
- File I/O.
- Cấu trúc dữ liệu và xử lý chuỗi.

Hệ thống được triển khai thành hai executable chính:

- `device_simulator`: chương trình mô phỏng một thiết bị.
- `garden_client`: chương trình điều khiển và quản lý vườn.

Mỗi lần chạy `device_simulator` sẽ mô phỏng một thiết bị. Do đó, muốn chạy bốn loại thiết bị thì khởi chạy bốn tiến trình riêng biệt.

---

# 2. Kiến trúc tổng thể

## 2.1. Mô hình tiến trình

- Mỗi thiết bị mô phỏng chạy như một tiến trình độc lập.
- Mỗi thiết bị có `device_id`, `device_type`, mật khẩu và cổng TCP riêng.
- Tất cả thiết bị cùng lắng nghe gói UDP Broadcast trên một cổng discovery cố định.
- Controller gửi UDP Broadcast để tìm thiết bị.
- Thiết bị nhận được yêu cầu sẽ trả lời unicast về địa chỉ và cổng nguồn của Controller.
- Controller sử dụng IP nhận được từ UDP source address và TCP port trong response để kết nối trực tiếp tới thiết bị.
- Sau khi kết nối TCP, Controller thực hiện xác thực và điều khiển.
- Controller có thể quản lý nhiều vườn; mỗi vườn lưu danh sách thiết bị đã thêm.

## 2.2. Sơ đồ kiến trúc

```text
                         CONTROLLER CLIENT
                 +--------------------------------+
                 | Garden Manager                 |
                 | Device Discovery (UDP)         |
                 | TCP Connection / Authentication|
                 | Device Control                 |
                 | Sensor Data Relay              |
                 | CLI                            |
                 +---------------+----------------+
                                 |
                 UDP Broadcast   |    TCP Unicast
                  (Discovery)    |   (Authentication/
                                 |       Control)
             +-------------------+--------------------+
             |                   |                    |
    +--------v--------+  +-------v---------+  +--------v---------+
    | Sensor Device   |  | Irrigation      |  | Fertilizer       |
    |                 |  | Device          |  | Device           |
    | UDP Discovery   |  | UDP Discovery   |  | UDP Discovery    |
    | TCP Server      |  | TCP Server      |  | TCP Server       |
    | Sensor Logic    |  | Pump Logic      |  | NPK Logic        |
    | Sampling Thread |  | Scheduler       |  | Scheduler        |
    +-----------------+  +-----------------+  +------------------+
             |
    +--------v--------+
    | Light Device    |
    |                 |
    | UDP Discovery   |
    | TCP Server      |
    | Light Logic     |
    | Scheduler       |
    +-----------------+
```

## 2.3. Phân lớp trách nhiệm

Hệ thống chia thành các lớp:

**Networking Layer**

Chịu trách nhiệm:

- Socket.
- Bind, listen, accept.
- Send/receive.
- TCP framing.
- UDP discovery.
- Quản lý kết nối.

**Protocol Layer**

Chịu trách nhiệm:

- Định dạng message.
- Command.
- Response.
- Error code.
- Request ID.
- Token.
- Kiểm tra dữ liệu đầu vào.

**Device Domain Layer**

Chịu trách nhiệm:

- Trạng thái thiết bị.
- Dữ liệu cảm biến.
- Logic tưới nước.
- Logic bón phân.
- Logic đèn.
- Scheduler.
- Các điều kiện tự động hóa.

**Application Layer**

Chịu trách nhiệm:

- Quản lý vườn.
- Quản lý danh sách thiết bị.
- Giao diện dòng lệnh.
- Gửi lệnh và hiển thị kết quả.

**Persistence / Logging Layer**

Chịu trách nhiệm:

- Đọc file cấu hình.
- Lưu thông tin thiết bị.
- Ghi log.
- Lưu thông tin vườn.

Nguyên tắc quan trọng: Không đặt logic tưới nước, bón phân hoặc điều khiển đèn trực tiếp trong hàm xử lý socket.

Server chỉ tiếp nhận request, xác thực, kiểm tra dữ liệu rồi gọi hàm nghiệp vụ tương ứng.

---

# 3. Giao thức mạng thống nhất

Đây là phần quan trọng nhất để ba thành viên có thể phát triển độc lập.

Cả nhóm phải sử dụng cùng một protocol. Không tự ý thay đổi tên command, thứ tự trường hoặc định dạng response sau khi đã thống nhất.

## 3.1. Quy định chung

| Thuộc tính | Giá trị |
|---|---|
| Protocol Version | 1 |
| Discovery Protocol | UDP Broadcast |
| Discovery Port | 37020 |
| Control Protocol | TCP |
| TCP Framing | 4-byte length + payload |
| Byte Order | Network Byte Order |
| Payload Encoding | ASCII |
| Maximum Payload | 4096 bytes |
| Field Separator | `\|` |
| INFO Key-Value Separator | `=` |
| INFO Pair Separator | `;` |

Protocol Version là phiên bản quy tắc giao tiếp. Nhóm chỉ triển khai Version 1, không cần triển khai Version 2.

Cần phân biệt:

- Protocol Version: xác định cấu trúc và quy tắc giao tiếp.
- Request ID: xác định một request cụ thể để ghép với response tương ứng.

Ví dụ:

```text
HELLO|1|APP-001|123456
```

Số `1` là Protocol Version.

```text
GET_INFO|2|TOKEN_XYZ
```

Số `2` là Request ID.

## 3.2. UDP Discovery

Cổng UDP Discovery: `37020`.

Controller gửi Broadcast:

```text
DISCOVER|1|<app_id>
```

Ví dụ:

```text
DISCOVER|1|APP-001
```

Thiết bị trả lời Unicast:

```text
DEVICE|1|<device_id>|<device_type>|<tcp_port>|<device_name>
```

Ví dụ:

```text
DEVICE|1|DEV-S01|SENSOR|41001|Soil-Sensor
```

Các loại thiết bị hợp lệ:

- `SENSOR`
- `IRRIGATION`
- `FERTILIZER`
- `LIGHT`

Quy định:

1. Tất cả thiết bị lắng nghe UDP port `37020`.
2. Controller gửi Broadcast đến `255.255.255.255:37020` hoặc broadcast address phù hợp với LAN.
3. Thiết bị trả lời unicast về địa chỉ IP và UDP port nguồn của Controller.
4. Controller lấy IP từ địa chỉ nguồn của datagram, không lấy IP từ payload.
5. Discovery chỉ cung cấp thông tin nhận diện và cổng TCP.
6. Discovery không chứa password hoặc token.
7. Discovery không cho phép điều khiển thiết bị.

Controller đặt timeout cho quá trình scan là `DISCOVERY_TIMEOUT_SEC` = 3 giây (mục 3.9), và loại bỏ kết quả trùng lặp theo `device_id`.

## 3.3. TCP Framing

TCP là một luồng byte. Một lần `send()` không nhất thiết tương ứng với một lần `recv()`.

Vì vậy, mọi TCP message đều phải được đóng gói theo cấu trúc:

```text
+-------------------------------+---------------------------+
| 4-byte payload length (N)     | N bytes payload           |
| unsigned, network byte order  | ASCII text                 |
+-------------------------------+---------------------------+
```

Quy định:

- Header là số nguyên unsigned 32-bit.
- Sử dụng `htonl()` khi gửi và `ntohl()` khi nhận.
- Header chỉ biểu diễn số byte của payload.
- Không tính 4 byte header vào length.
- Không tính byte `\0` do chương trình tự thêm vào buffer.
- Payload tối đa 4096 byte.
- Payload không chứa newline hoặc byte NUL.

Ví dụ payload:

```text
GET_INFO|2|TOKEN_XYZ
```

Nếu payload có độ dài N byte thì frame được gửi như sau:

1. Gửi 4 byte biểu diễn N.
2. Gửi N byte payload.

Các hàm dùng chung cần triển khai:

```c
int send_all(int fd, const void *buffer, size_t length);

int recv_all(int fd, void *buffer, size_t length);

int send_frame(int fd, const char *payload);

int recv_frame(int fd, char *buffer, size_t capacity);
```

Yêu cầu xử lý:

- Phải xử lý trường hợp send/recv chỉ truyền một phần dữ liệu.
- Phải xử lý `EINTR`.
- Phải xử lý peer đóng kết nối.
- Phải xử lý timeout theo mục 3.9.
- Phải kiểm tra length trước khi đọc payload.
- Từ chối frame có length bằng 0 hoặc vượt giới hạn.
- Receiver tự thêm `\0` sau khi đọc đủ payload.
- Không dùng `strlen()` trên buffer nhận trước khi đảm bảo chuỗi kết thúc hợp lệ.

## 3.4. TCP Handshake và Authentication

Sau khi TCP connect thành công, Client bắt buộc gửi `HELLO` trước.

Request:

```text
HELLO|1|<app_id>|<password>
```

Ví dụ:

```text
HELLO|1|APP-001|123456
```

Trong đó:

- `HELLO`: command.
- `1`: Protocol Version.
- `APP-001`: Application ID.
- `123456`: password.

Nếu xác thực thành công, Server trả:

```text
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
```

Ví dụ:

```text
AUTH_OK|1|DEV-S01|TOKEN_XYZ|SENSOR|Soil-Sensor
```

Nếu xác thực thất bại:

```text
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Nếu Protocol Version không được hỗ trợ:

```text
ERROR|0|UNSUPPORTED_VERSION|Protocol version not supported
```

Quy định:

1. Message đầu tiên sau TCP connect phải là HELLO.
2. Chỉ HELLO được phép gửi trước xác thực.
3. Server kiểm tra Application ID và password.
4. Nếu xác thực thành công, Server tạo token ngẫu nhiên.
5. Token được gắn với Application ID và phiên TCP hiện tại.
6. Mọi command sau xác thực phải có token hợp lệ.
7. Token chỉ được chấp nhận trên đúng kết nối đã cấp token.
8. Khi disconnect, token của phiên đó bị thu hồi.
9. Khi đổi password, token và các phiên hiện tại bị vô hiệu hóa.

Token phải được tạo bằng nguồn ngẫu nhiên của hệ điều hành, ví dụ `/dev/urandom` trên Linux. Không sử dụng `rand()` làm cơ chế tạo token bảo mật.

Lưu ý: Password truyền qua TCP thường trong bản mô phỏng LAN chưa phải giải pháp bảo mật production. Không ghi password hoặc token vào log.

## 3.5. Request ID

Sau khi nhận `AUTH_OK`, Client bắt đầu sử dụng Request ID từ `2`.

Request ID tăng dần trong một kết nối TCP.

Ví dụ:

```text
GET_INFO|2|TOKEN_XYZ
SET_PARAM|3|TOKEN_XYZ|HMIN|30
CONTROL|4|TOKEN_XYZ|POWER|ON
MANUAL|5|TOKEN_XYZ|PUMP_ON|-
```

Server phải trả về đúng Request ID tương ứng.

Ví dụ:

```text
INFO|2|DEV-S01|SENSOR|HUMIDITY=42.5;N=18;P=20;K=16
OK|3|HMIN_UPDATED
OK|4|POWER_ON
OK|5|PUMP_STARTED
```

Request ID không phải Protocol Version.

Trong bản đầu, Client chỉ gửi một request và chờ response tương ứng trước khi gửi request tiếp theo. Không cần triển khai nhiều request đồng thời trên cùng một connection.

## 3.6. Cấu trúc các command

Tất cả message dưới đây đều là payload, phải được đóng gói bằng TCP framing.

| Chức năng | Request |
|---|---|
| Lấy thông tin | `GET_INFO|<id>|<token>` |
| Bật thiết bị | `CONTROL|<id>|<token>|POWER|ON` |
| Tắt thiết bị | `CONTROL|<id>|<token>|POWER|OFF` |
| Đặt tham số | `SET_PARAM|<id>|<token>|<key>|<value>` |
| Điều khiển thủ công | `MANUAL|<id>|<token>|<action>|<args>` |
| Đổi mật khẩu | `CHANGE_PASSWORD|<id>|<token>|<old_password>|<new_password>` |

Response thành công:

```text
OK|<id>|<message>
```

Response lấy thông tin:

```text
INFO|<id>|<device_id>|<device_type>|<key=value;key=value>
```

Response lỗi:

```text
ERROR|<id>|<error_code>|<message>
```

Các mã lỗi:

| Error Code | Ý nghĩa |
|---|---|
| `BAD_FORMAT` | Message sai định dạng |
| `UNKNOWN_COMMAND` | Command không tồn tại |
| `UNAUTHORIZED` | Chưa xác thực hoặc token không hợp lệ |
| `INVALID_ARGUMENT` | Giá trị không hợp lệ |
| `UNSUPPORTED_COMMAND` | Thiết bị không hỗ trợ command |
| `UNSUPPORTED_VERSION` | Protocol Version không hỗ trợ |
| `DEVICE_BUSY` | Thiết bị đang có Client khác điều khiển |
| `INTERNAL_ERROR` | Lỗi xử lý nội bộ |

Nếu message sai định dạng đến mức không đọc được Request ID, Server có thể trả ID `0` rồi đóng kết nối.

## 3.7. Quy ước tham số theo loại thiết bị

### Sensor

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `SAMPLE_INTERVAL_MIN` | Integer | Chu kỳ lấy mẫu, 1–10 phút, mặc định 5 |

INFO trả về:

- `HUMIDITY`: độ ẩm đất (%).
- `N`: hàm lượng Nitrogen (mg/kg).
- `P`: hàm lượng Phosphorus (mg/kg).
- `K`: hàm lượng Potassium (mg/kg).
- `SAMPLE_INTERVAL_MIN`: chu kỳ lấy mẫu.
- `LAST_UPDATE`: thời điểm cập nhật gần nhất.

### Irrigation

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `HMIN` | Float | Ngưỡng độ ẩm thấp |
| `HMAX` | Float | Ngưỡng độ ẩm cao |
| `SCHEDULE` | String | Danh sách giờ tưới |
| `WATER_DURATION_SEC` | Integer | Thời lượng tưới |
| `AUTO_ENABLED` | ON/OFF | Bật/tắt tự động |

Điều kiện:

```text
0 <= HMIN < HMAX <= 100
```

SCHEDULE sử dụng định dạng:

```text
06:00,17:30
```

Manual action:

- `PUMP_ON`
- `PUMP_OFF`

### Fertilizer

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `NMIN` | Float | Ngưỡng N |
| `PMIN` | Float | Ngưỡng P |
| `KMIN` | Float | Ngưỡng K |
| `CONCENTRATION_G_PER_L` | Float | Nồng độ phân, gam/lít |
| `VOLUME_L` | Float | Lượng nước, lít |
| `AUTO_ENABLED` | ON/OFF | Bật/tắt tự động |

Điều kiện:

- NMIN, PMIN, KMIN không âm.
- CONCENTRATION_G_PER_L > 0.
- VOLUME_L > 0.

Khối lượng phân mô phỏng:

```text
fertilizer_mass = CONCENTRATION_G_PER_L * VOLUME_L
```

Đơn vị kết quả: gram.

Manual action:

- `FERTILIZE`

### Light

Các tham số:

| Key | Kiểu | Ý nghĩa |
|---|---|---|
| `POWER_WATT` | Float | Công suất đèn |
| `SCHEDULE` | String | Khoảng thời gian bật |
| `SCHEDULE_ENABLED` | ON/OFF | Bật/tắt lịch |

Ví dụ:

```text
18:00-22:00
```

Manual action:

- `LIGHT_ON`
- `LIGHT_OFF`

## 3.8. Chia sẻ dữ liệu Sensor

Đây là quy ước quan trọng để tránh dữ liệu giữa các thiết bị không nhất quán.

Trong phiên bản đầu, Controller đóng vai trò chuyển tiếp dữ liệu sensor.

Luồng xử lý:

1. Controller kết nối Sensor.
2. Controller gửi `GET_INFO`.
3. Sensor trả về độ ẩm và NPK mới nhất.
4. Controller lưu snapshot dữ liệu vừa nhận.
5. Controller kết nối Irrigation và gửi giá trị độ ẩm.
6. Controller kết nối Fertilizer và gửi N, P, K.
7. Các thiết bị sử dụng snapshot nhận được để thực hiện logic tự động.

Các key truyền dữ liệu:

```text
SENSOR_HUMIDITY
SENSOR_N
SENSOR_P
SENSOR_K
```

Ví dụ:

```text
SET_PARAM|10|TOKEN_I|SENSOR_HUMIDITY|25.5
SET_PARAM|11|TOKEN_F|SENSOR_N|18
SET_PARAM|12|TOKEN_F|SENSOR_P|20
SET_PARAM|13|TOKEN_F|SENSOR_K|16
```

Irrigation và Fertilizer phải lưu snapshot mới nhất.

Không để từng thiết bị tự sinh một bộ dữ liệu sensor riêng vì sẽ gây ra tình trạng độ ẩm và NPK không nhất quán.

Mỗi snapshot chỉ được đánh giá một lần để tránh kích hoạt tưới/bón liên tục.

## 3.9. Timeout và thông số thời gian (bảng chuẩn)

Đây là nguồn duy nhất cho các giá trị thời gian. Ba file nhiệm vụ phải dùng đúng bảng này. Các hằng số được định nghĩa một lần trong `protocol.h`; muốn đổi giá trị phải theo mục 16.4.

| Hằng số | Giá trị | Bên áp dụng | Ý nghĩa và xử lý khi hết hạn |
|---|---:|---|---|
| `DISCOVERY_TIMEOUT_SEC` | 3 giây | Client | Tổng thời gian chờ response sau khi gửi DISCOVER; hết hạn thì kết thúc quét |
| `CONNECT_TIMEOUT_SEC` | 3 giây | Client | Chờ TCP connect; hết hạn thì đóng socket, báo lỗi |
| `HELLO_TIMEOUT_SEC` | 5 giây | Server | Chờ bắt đầu nhận HELLO sau khi accept; hết hạn thì đóng kết nối |
| `IO_TIMEOUT_SEC` | 5 giây | Cả hai | Giới hạn mỗi lần `recv()`/`send()` bị chặn khi đang truyền frame; Client cũng dùng để chờ response. Hết hạn thì đóng kết nối |
| `SESSION_IDLE_TIMEOUT_SEC` | 60 giây | Server | Sau AUTH_OK không nhận request mới thì thu hồi token, đóng kết nối |
| `KEEPALIVE_INTERVAL_SEC` | 20 giây | Client | Session không gửi request nào trong khoảng này thì gửi `GET_INFO` để giữ kết nối |
| `SENSOR_POLL_INTERVAL_SEC` | 5 giây | Client | Chu kỳ đọc Sensor để phát hiện mẫu mới |
| `SENSOR_FRESH_SEC` | 660 giây | Irrigation, Fertilizer | Thời hạn của snapshot, tính từ lúc thiết bị nhận |
| `SCHEDULER_TICK_SEC` | 1 giây | Thiết bị | Chu kỳ kiểm tra timer và lịch |
| `MANUAL_OVERRIDE_SEC` | 60 giây | Thiết bị | Thời gian tự động và lịch không được ghi đè lệnh thủ công |
| `FERTILIZE_DURATION_SEC` | 5 giây | Fertilizer | Thời lượng một chu kỳ bón mô phỏng |
| `FERTILIZER_COOLDOWN_SEC` | 60 giây | Fertilizer | Thời gian nghỉ, tính từ lúc chu kỳ bón kết thúc |

Tham số người dùng cấu hình:

| Key | Mặc định | Miền hợp lệ |
|---|---:|---|
| `SAMPLE_INTERVAL_MIN` | 5 phút | Số nguyên 1–10 |
| `WATER_DURATION_SEC` | 10 giây | Số nguyên lớn hơn 0 |

Quy tắc kèm theo:

1. Controller đọc Sensor mỗi 5 giây nhưng **chỉ chuyển tiếp khi `LAST_UPDATE` thay đổi** (mẫu mới). Mỗi thiết bị đích nhận thành công một mẫu đúng một lần; gửi lỗi thì thử lại ở chu kỳ sau.
2. `SENSOR_FRESH_SEC` bằng chu kỳ lấy mẫu lớn nhất (10 phút) cộng 60 giây dự phòng, nên dữ liệu không hết hạn giữa hai lần lấy mẫu bình thường.
3. Timeout và thời lượng đo bằng `CLOCK_MONOTONIC`. Lịch tưới, lịch đèn và timestamp trong log dùng giờ hệ thống.
4. Không dùng `sleep()` dài để chờ hết thời lượng.

---

# 4. Quyết định kiến trúc và cấu hình

## 4.1. Device ID

Mỗi tiến trình có một Device ID duy nhất trong mạng LAN.

Quy ước đặt tên:

| Loại | Device ID ví dụ |
|---|---|
| Sensor | `DEV-S01` |
| Irrigation | `DEV-I01` |
| Fertilizer | `DEV-F01` |
| Light | `DEV-L01` |

Device ID được cấu hình trong file config, không sinh ngẫu nhiên mỗi lần chạy.

## 4.2. TCP Port

Để demo dễ dàng, sử dụng port tĩnh:

| Thiết bị | TCP Port |
|---|---:|
| Sensor | 41001 |
| Irrigation | 41002 |
| Fertilizer | 41003 |
| Light | 41004 |

Tất cả thiết bị cùng sử dụng UDP port `37020`.

## 4.3. Kết nối đồng thời

Trong phiên bản đầu, mỗi thiết bị chỉ phục vụ một Client điều khiển tại một thời điểm.

Nếu có Client thứ hai kết nối khi thiết bị đang được sử dụng:

- Thiết bị từ chối kết nối điều khiển.
- Trả về lỗi `DEVICE_BUSY` nếu có thể xử lý request phù hợp.
- Khi Client hiện tại disconnect, thiết bị cho phép Client mới kết nối.

Không cần triển khai quản lý nhiều session đồng thời trên cùng một thiết bị trong bản đầu.

## 4.4. Token và session

- Token được tạo sau khi xác thực thành công.
- Token gắn với đúng TCP connection.
- Không chia sẻ token giữa các thiết bị.
- Khi disconnect, token bị thu hồi.
- Khi đổi mật khẩu, token hiện tại bị thu hồi.
- Không lưu token hoặc password trong log.

## 4.5. Chính sách điều khiển thủ công và tự động

**Irrigation**

- Khi `AUTO_ENABLED=OFF`, scheduler không tự tưới.
- Manual control vẫn hoạt động.
- Khi độ ẩm `< HMIN`, yêu cầu tưới.
- Tại thời điểm lịch, chỉ tưới nếu độ ẩm `<= HMAX`.
- Hai điều kiện phải gọi chung một hàm bắt đầu tưới.
- Không được để hai chu trình tưới chạy đồng thời.

**Fertilizer**

- Khi `AUTO_ENABLED=OFF`, scheduler không tự bón.
- Khi có snapshot sensor mới, kiểm tra N/P/K.
- Nếu một hoặc nhiều giá trị thấp hơn ngưỡng, kích hoạt tối đa một chu trình bón cho snapshot đó.
- Mỗi snapshot chỉ được xử lý một lần; giữa hai chu kỳ bón phải nghỉ `FERTILIZER_COOLDOWN_SEC` = 60 giây.

**Light**

- Khi `SCHEDULE_ENABLED=OFF`, scheduler không điều khiển đèn theo lịch.
- Manual ON/OFF ghi đè trạng thái lịch trong `MANUAL_OVERRIDE_SEC` = 60 giây.
- Sau đó scheduler trở lại điều khiển theo lịch.

---

# 5. Phạm vi chức năng chi tiết

## 5.1. Chức năng chung của thiết bị

Mỗi thiết bị phải có:

- Device ID.
- Device Type.
- Device Name.
- Password.
- TCP Port.
- Trạng thái hoạt động.
- UDP Discovery.
- TCP Server.
- Authentication.
- Token.
- GET_INFO.
- SET_PARAM.
- CONTROL.
- MANUAL.
- CHANGE_PASSWORD.
- Logging.

## 5.2. Sensor

- Lấy mẫu mỗi T phút.
- Sinh độ ẩm đất.
- Sinh N, P, K.
- Giá trị cảm biến nằm trong miền hợp lệ.
- Có thể sinh biến động ngẫu nhiên có giới hạn.
- GET_INFO trả dữ liệu mới nhất.
- Có thời gian cập nhật gần nhất.
- Cho phép cấu hình chu kỳ lấy mẫu.

## 5.3. Irrigation

- Cấu hình HMIN và HMAX.
- Cấu hình lịch tưới.
- Cấu hình thời lượng tưới.
- Bật/tắt chế độ tự động.
- Tưới khi độ ẩm dưới HMIN.
- Tưới theo lịch nếu độ ẩm không vượt HMAX.
- Bơm thủ công.
- Trả về trạng thái bơm hiện tại.

## 5.4. Fertilizer

- Cấu hình NMIN, PMIN, KMIN.
- Cấu hình nồng độ phân C.
- Cấu hình lượng nước V.
- Bật/tắt chế độ tự động.
- Kiểm tra NPK từ snapshot sensor.
- Tính khối lượng phân mô phỏng C * V.
- Bón thủ công.
- Trả về trạng thái bón phân.

## 5.5. Light

- Cấu hình công suất P (W).
- Cấu hình lịch bật/tắt.
- Bật/tắt chế độ lịch.
- Bật/tắt thủ công.
- Trả về trạng thái đèn.

---

# 6. Phân công 3 thành viên

## 6.1. Tổng quan

| Thành viên | Phụ trách chính | Kết quả bàn giao |
|---|---|---|
| Người 1 | Server Networking & Security | TCP server, UDP discovery responder, framing, authentication, token, password change, parser, dispatcher, thread pool |
| Người 2 | Controller Client & Garden Management | UDP scan, TCP client, quản lý vườn, CLI, cấu hình, gửi lệnh, hiển thị thông tin, tích hợp end-to-end |
| Người 3 | Device Logic & Automation | Sensor, irrigation, fertilizer, light, scheduler, DeviceContext, logging và API nghiệp vụ |

## 6.2. Người 1 — Server Networking & Security

Phụ trách:

1. Tạo TCP socket server.
2. Bind và listen trên port của thiết bị.
3. Accept kết nối từ Client.
4. Tạo UDP socket nhận Broadcast.
5. Xử lý yêu cầu DISCOVER.
6. Trả lời DEVICE qua UDP unicast.
7. Cài đặt TCP framing.
8. Cài đặt send_all và recv_all.
9. Cài đặt send_frame và recv_frame.
10. Parse message.
11. Kiểm tra số trường và dữ liệu đầu vào.
12. Xử lý HELLO và xác thực password.
13. Sinh token.
14. Quản lý session.
15. Xử lý đổi password.
16. Xây dựng Command Dispatcher.
17. Tích hợp với API logic của Người 3.
18. Xây dựng Thread Pool.
19. Xử lý lỗi và đóng kết nối an toàn.

Các file phụ trách chính:

```text
include/
    protocol.h

src/common/
    framing.c
    parser.c

src/device_server/
    device_server.c
    discovery.c
    auth.c
    worker_pool.c
    dispatcher.c
```

Người 1 không viết logic tưới/bón/đèn trực tiếp trong server.

## 6.3. Người 2 — Controller Client & Garden Management

Phụ trách:

1. Tạo UDP socket.
2. Gửi Broadcast DISCOVER.
3. Nhận DEVICE response.
4. Lưu danh sách thiết bị được phát hiện.
5. Loại bỏ thiết bị trùng ID.
6. Hiển thị danh sách thiết bị.
7. Quản lý nhiều vườn.
8. Thêm/xóa thiết bị khỏi vườn.
9. Lưu danh sách vườn.
10. Kết nối TCP tới thiết bị.
11. Gửi HELLO.
12. Xử lý AUTH_OK và AUTH_FAIL.
13. Quản lý token phía Client.
14. Gửi GET_INFO.
15. Gửi SET_PARAM.
16. Gửi CONTROL và MANUAL.
17. Gửi CHANGE_PASSWORD.
18. Hiển thị response và error.
19. Đọc dữ liệu sensor.
20. Chuyển tiếp snapshot sensor cho Irrigation và Fertilizer.
21. Chủ trì kiểm thử tích hợp toàn hệ thống.

Các file phụ trách chính:

```text
include/
    garden.h
    client.h

src/client/
    main.c
    discovery_client.c
    tcp_client.c
    garden.c
    cli.c
```

Người 2 không tự cài đặt logic nghiệp vụ của thiết bị. Client gửi lệnh và hiển thị kết quả.

## 6.4. Người 3 — Device Logic & Automation

Phụ trách:

1. Thiết kế DeviceContext.
2. Thiết kế cấu trúc trạng thái chung.
3. Thiết kế SensorSnapshot.
4. Cài đặt mô phỏng cảm biến.
5. Cài đặt chu kỳ lấy mẫu.
6. Cài đặt logic tưới nước.
7. Cài đặt logic bón phân.
8. Cài đặt logic đèn.
9. Cài đặt scheduler.
10. Cài đặt manual override.
11. Nhận và lưu snapshot sensor từ Controller.
12. Kiểm tra miền giá trị tham số.
13. Xử lý trạng thái thiết bị.
14. Ghi log.
15. Bảo vệ dữ liệu dùng chung bằng mutex.
16. Cung cấp API cho Người 1 gọi.

Các file phụ trách chính:

```text
include/
    device.h
    device_logic.h

src/device_logic/
    device.c
    sensor.c
    irrigation.c
    fertilizer.c
    light.c
    scheduler.c
    logger.c
```

Người 3 không tự tạo TCP server riêng. Server của Người 1 sẽ gọi các hàm nghiệp vụ do Người 3 cung cấp.

## 6.5. Trách nhiệm tích hợp

Người 1:

- Đảm bảo Server hoạt động theo protocol.
- Cung cấp interface cho Client và Device Logic.
- Hỗ trợ xử lý lỗi networking.

Người 2:

- Chủ trì chạy thử toàn hệ thống.
- Kiểm tra luồng giao tiếp Client–Device.
- Kiểm tra các kịch bản thực tế của người dùng.
- Tổng hợp lỗi tích hợp.

Người 3:

- Đảm bảo các hàm logic hoạt động độc lập.
- Kiểm tra trạng thái và dữ liệu thiết bị.
- Phối hợp Người 1 để tích hợp logic vào Dispatcher.

Cả ba cùng chịu trách nhiệm review protocol và kiểm thử nghiệm thu.

---

# 7. Cấu trúc dữ liệu và interface chung

Đây là phần phải thống nhất trước khi code song song.

## 7.1. protocol.h

Người 1 chịu trách nhiệm.

Header này chứa:

- Protocol version.
- UDP discovery port.
- TCP port mặc định.
- Maximum payload size.
- Device type.
- Command code.
- Error code.
- Các prototype framing.
- Các hằng số chung.

Ví dụ định hướng:

```c
#define PROTOCOL_VERSION 1
#define DISCOVERY_PORT 37020
#define MAX_PAYLOAD_SIZE 4096

typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;
```

Các giá trị thực tế phải được cả nhóm thống nhất và chỉ định nghĩa một lần.

## 7.2. device.h

Người 3 chịu trách nhiệm.

Header này chứa cấu trúc trạng thái và thông tin thiết bị.

Ví dụ định hướng:

```c
typedef struct {
    float humidity;
    float nitrogen;
    float phosphorus;
    float potassium;
    time_t last_update;
} SensorSnapshot;
```

```c
typedef struct {
    char device_id[32];
    char device_name[64];
    DeviceType type;

    int enabled;

    pthread_mutex_t lock;

    SensorSnapshot sensor_data;

    /* Các trạng thái và tham số riêng của thiết bị */
} DeviceContext;
```

Đây chỉ là cấu trúc định hướng. Người 3 cần hoàn thiện các trường cho từng loại thiết bị và thống nhất với Người 1 trước khi tích hợp.

## 7.3. device_logic.h

Người 3 chịu trách nhiệm.

Header này định nghĩa API nghiệp vụ để Người 1 gọi từ Dispatcher.

Ví dụ định hướng:

```c
int device_get_info(DeviceContext *ctx,
                    char *buffer,
                    size_t capacity);

int device_set_param(DeviceContext *ctx,
                     const char *key,
                     const char *value);

int device_control(DeviceContext *ctx,
                   const char *action,
                   const char *value);

int device_manual_action(DeviceContext *ctx,
                         const char *action,
                         const char *args);
```

Không để Người 1 truy cập trực tiếp các trường nội bộ nếu có thể gọi qua API.

## 7.4. Client interface

Người 2 chịu trách nhiệm.

Client cần có các thành phần:

- DiscoveryResult.
- Garden.
- DeviceEntry.
- TCP connection information.
- Token/session information.
- Các hàm gửi và nhận frame.
- Các hàm gửi command.

Client chỉ lưu trạng thái cần thiết để quản lý và giao tiếp; không được thay thế trạng thái thực tế của Device Simulator.

---

# 8. Cấu trúc thư mục dự án

```text
garden-system/
|
|-- include/
|   |-- protocol.h
|   |-- common.h
|   |-- device.h
|   |-- device_logic.h
|   |-- garden.h
|   |-- client.h
|
|-- src/
|   |
|   |-- common/
|   |   |-- framing.c
|   |   |-- parser.c
|   |   |-- logger.c
|   |
|   |-- device_server/
|   |   |-- device_server.c
|   |   |-- discovery.c
|   |   |-- auth.c
|   |   |-- worker_pool.c
|   |   |-- dispatcher.c
|   |
|   |-- device_logic/
|   |   |-- device.c
|   |   |-- sensor.c
|   |   |-- irrigation.c
|   |   |-- fertilizer.c
|   |   |-- light.c
|   |   |-- scheduler.c
|   |
|   |-- client/
|       |-- main.c
|       |-- discovery_client.c
|       |-- tcp_client.c
|       |-- garden.c
|       |-- cli.c
|
|-- config/
|   |-- sensor.conf
|   |-- irrigation.conf
|   |-- fertilizer.conf
|   |-- light.conf
|
|-- logs/
|
|-- Makefile
|
|-- README.md
```

Có thể tách thêm file nếu cần, nhưng không nên chia quá nhỏ khi chưa cần thiết.

---

# 9. Đa luồng và đồng bộ

## 9.1. Phân biệt các khái niệm

**pthread_create()**

Là API tạo một thread mới.

Nếu mỗi lần accept một client lại tạo một thread riêng, đó là mô hình thread-per-connection.

**Thread Pool**

Là một nhóm worker thread được tạo sẵn. Công việc hoặc kết nối được đưa vào hàng đợi, worker lấy ra xử lý.

Thread Pool thường được triển khai bằng:

- `pthread_create()`
- `pthread_mutex_t`
- `pthread_cond_t`

**select(), poll(), epoll()**

Là các cơ chế I/O multiplexing, cho phép theo dõi nhiều socket.

`epoll` là API đặc trưng Linux, không phải Thread Pool.

## 9.2. Lựa chọn cho dự án

Đề xuất sử dụng pthread Thread Pool nhỏ, ví dụ 4 worker.

Luồng hoạt động:

1. Main thread tạo TCP socket.
2. Bind và listen.
3. Main thread accept kết nối.
4. Socket client được đưa vào bounded queue.
5. Worker lấy socket từ queue.
6. Worker xử lý handshake và request.
7. Khi Client disconnect hoặc lỗi, worker đóng socket và giải phóng session.

Ngoài ra:

- Một thread nhận UDP Discovery.
- Một thread scheduler/sampling cho logic thiết bị.
- Worker Pool xử lý TCP client.

## 9.3. Đồng bộ dữ liệu

Các dữ liệu dùng chung giữa thread phải được bảo vệ.

Ví dụ:

- SensorSnapshot.
- Trạng thái bơm.
- Trạng thái đèn.
- Các tham số cấu hình.
- Trạng thái AUTO_ENABLED.

Quy tắc:

1. Dùng mutex bảo vệ trạng thái dùng chung.
2. Không giữ mutex trong lúc `recv()` hoặc `send()` có thể block lâu.
3. Chỉ có một nơi quyết định trạng thái cuối cùng của bơm/đèn.
4. Scheduler và Manual Control phải dùng chung hàm điều khiển trạng thái.
5. Khi shutdown, phải dừng thread và giải phóng tài nguyên đúng cách.

## 9.4. Lựa chọn phạm vi

Không cần triển khai epoll trong bản đầu.

Nếu Thread Pool gây khó khăn khi tích hợp, có thể dùng thread-per-connection cho bản demo, nhưng cần thống nhất với giảng viên và các thành viên trước khi thay đổi thiết kế.

---

# 10. Kế hoạch triển khai theo giai đoạn

| Giai đoạn | Công việc | Người chính |
|---|---|---|
| 1. Chốt thiết kế | Protocol, command, cấu trúc dữ liệu, interface | Cả 3 |
| 2. Networking cơ bản | TCP connect/listen, framing, UDP discovery | Người 1 + 2 |
| 3. Device skeleton | DeviceContext, khởi tạo thiết bị | Người 3 |
| 4. Authentication | HELLO, password, token, session | Người 1 |
| 5. Client cơ bản | Scan, thêm thiết bị, kết nối, CLI | Người 2 |
| 6. Device logic | Sensor, irrigation, fertilizer, light | Người 3 |
| 7. Automation | Sampling, scheduler, điều kiện tự động | Người 3 |
| 8. Dispatcher | Gọi API logic theo command | Người 1 + 3 |
| 9. Cấu hình | GET_INFO, SET_PARAM, MANUAL | Cả 3 |
| 10. Integration | Ghép Client, Server và Device Logic | Cả 3 |
| 11. Test/demo | Chạy nhiều tiến trình, kiểm thử lỗi | Cả 3 |

## 10.1. Mốc bàn giao quan trọng

**Mốc 1: Chốt interface**

- Người 1 hoàn thành `protocol.h`.
- Người 3 hoàn thành bản đầu `device.h` và `device_logic.h`.
- Người 2 thống nhất cách dùng protocol phía Client.

Cả nhóm phải review các header này trước khi code song song.

**Mốc 2: Networking skeleton**

- Server nhận được TCP connection.
- Client kết nối được.
- Framing hoạt động.
- UDP Discovery tìm thấy thiết bị.

**Mốc 3: Authentication**

- HELLO đúng.
- Password sai bị từ chối.
- Password đúng nhận AUTH_OK.
- Token được kiểm tra.

**Mốc 4: Device logic**

- Bốn loại thiết bị khởi tạo được.
- GET_INFO hoạt động.
- SET_PARAM hoạt động.
- MANUAL hoạt động.

**Mốc 5: Integration**

- Controller điều khiển được cả bốn loại thiết bị.
- Sensor data được chuyển tới thiết bị tưới/bón.
- Scheduler hoạt động.
- Log được ghi.

---

# 11. Kịch bản demo bắt buộc

## 11.1. Discovery

1. Khởi chạy một Sensor.
2. Khởi chạy một Irrigation.
3. Khởi chạy một Fertilizer.
4. Khởi chạy một Light.
5. Chạy Controller.
6. Quét thiết bị.
7. Hiển thị ID, loại thiết bị, IP và TCP port.
8. Thêm thiết bị vào một vườn.

## 11.2. Authentication

1. Chọn một thiết bị.
2. Kết nối TCP.
3. Nhập password đúng.
4. Nhận AUTH_OK và token.
5. Thử password sai.
6. Chứng minh Server từ chối.
7. Ngắt kết nối.
8. Kết nối lại và nhận token mới.

## 11.3. Device information

1. Lấy thông tin Sensor.
2. Lấy thông tin Irrigation.
3. Lấy thông tin Fertilizer.
4. Lấy thông tin Light.
5. Hiển thị các tham số và trạng thái.

## 11.4. Configuration

1. Thay đổi chu kỳ lấy mẫu Sensor.
2. Thay đổi HMIN/HMAX.
3. Thay đổi lịch tưới.
4. Thay đổi NMIN/PMIN/KMIN.
5. Thay đổi C và V.
6. Thay đổi công suất đèn.
7. Thay đổi lịch đèn.

## 11.5. Manual Control

1. Bật/tắt thiết bị.
2. Bật/tắt bơm.
3. Bón phân thủ công.
4. Bật/tắt đèn.
5. Kiểm tra trạng thái sau khi điều khiển.

## 11.6. Automatic Control

1. Sensor tạo dữ liệu mới.
2. Controller đọc dữ liệu.
3. Controller chuyển dữ liệu sang Irrigation và Fertilizer.
4. Nếu độ ẩm dưới HMIN, Irrigation tự tưới.
5. Nếu N/P/K thấp hơn ngưỡng, Fertilizer tự bón.
6. Light bật/tắt theo lịch.
7. Kiểm tra log của từng thiết bị.

## 11.7. Security và disconnect

1. Đổi password.
2. Password cũ không còn hợp lệ.
3. Password mới xác thực được.
4. Disconnect.
5. Token cũ không còn được chấp nhận.

---

# 12. Kiểm thử và xử lý lỗi

## 12.1. Networking

- Client gửi frame đầy đủ.
- Client gửi frame bị chia thành nhiều lần send.
- Server nhận frame bị chia thành nhiều lần recv.
- Client đóng kết nối giữa frame.
- Payload vượt giới hạn.
- Payload sai định dạng.
- Không nhận được UDP response.
- Thiết bị disconnect bất ngờ.

## 12.2. Authentication

- Password đúng.
- Password sai.
- Token sai.
- Token của thiết bị khác.
- Token sau disconnect.
- Đổi password.
- Kết nối khi thiết bị đang bận.

## 12.3. Device logic

- Giá trị sensor nằm trong miền hợp lệ.
- HMIN/HMAX hợp lệ.
- HMIN >= HMAX phải bị từ chối.
- C và V phải lớn hơn 0.
- NPK không âm.
- Scheduler không chạy khi AUTO_ENABLED=OFF.
- Không kích hoạt bơm hai lần đồng thời.
- Không bón phân liên tục trên cùng snapshot.

## 12.4. Threading

- Nhiều request liên tiếp.
- Client disconnect khi worker đang xử lý.
- Scheduler cập nhật trạng thái trong lúc Client GET_INFO.
- Manual Control xảy ra cùng thời điểm scheduler.
- Shutdown khi còn worker đang chờ.

---

# 13. Logging

Mỗi thiết bị có file log riêng.

Ví dụ:

```text
logs/
    DEV-S01.log
    DEV-I01.log
    DEV-F01.log
    DEV-L01.log
```

Mỗi log nên có:

- Timestamp.
- Device ID.
- Event.
- Source.
- Result.
- Thông tin cần thiết để debug.

Ví dụ:

```text
2026-12-08 08:00:00 | DEV-I01 | PUMP_ON | AUTO | SUCCESS
2026-12-08 08:05:00 | DEV-F01 | FERTILIZE | AUTO | SUCCESS
2026-12-08 08:10:00 | DEV-L01 | LIGHT_ON | SCHEDULE | SUCCESS
```

Không ghi password hoặc token vào log.

Nếu nhiều thread có thể ghi cùng một file, phải sử dụng mutex bảo vệ thao tác ghi.

---

# 14. Tiêu chí nghiệm thu và thang điểm

| Hạng mục | Điểm | Thành viên chính |
|---|---:|---|
| Xử lý truyền dòng | 1 | Người 1 |
| I/O socket trên Server | 2 | Người 1 |
| Xác thực truy cập điều khiển | 1 | Người 1 |
| Khởi tạo thông số thiết bị | 1 | Người 3 |
| Quét thiết bị | 2 | Người 1 + 2 |
| Kết nối thiết bị | 2 | Người 1 + 2 |
| Đổi mật khẩu | 1 | Người 1 + 2 |
| Bật/tắt | 1 | Người 1 + 3 |
| Thông số tưới nước | 1 | Người 2 + 3 |
| Thông số bón phân | 2 | Người 2 + 3 |
| Thông số đèn | 1 | Người 2 + 3 |
| Điều khiển trực tiếp | 1 | Người 2 + 3 |
| Lấy thông tin 4 loại thiết bị | 2 | Cả 3 |
| Log từng thiết bị | 1 | Người 3 |
| Quản lý vườn | 1 | Người 2 |
| **Tổng** | **20** | |

---

# 15. Những phần không nên làm sớm

Ưu tiên hoàn thành đầy đủ chức năng cơ bản trước.

Không nên làm sớm:

- GUI phức tạp.
- Database server.
- TLS.
- epoll.
- Hàng trăm thiết bị đồng thời.
- Giao thức JSON phức tạp.
- Hệ thống phân quyền nhiều cấp.
- Coordinator trung tâm phức tạp.

Các phần này có thể mở rộng sau khi hệ thống cơ bản hoạt động ổn định.

---

# 16. Quy tắc làm việc nhóm và Git

## 16.1. Repository

Cả nhóm sử dụng một repository chung.

Các nhánh:

```text
main
person1-server
person2-client
person3-device-logic
```

## 16.2. Quy tắc code

- Không tự ý thay đổi interface chung.
- Mỗi commit tập trung vào một chức năng.
- Không commit password thật.
- Không commit file log lớn.
- Không sửa module của thành viên khác nếu chưa trao đổi.
- Mỗi module phải có hướng dẫn build/run.
- Luôn giữ nhánh main ở trạng thái build được.

## 16.3. Thứ tự tích hợp

```text
1. protocol.h
       |
2. device.h / device_logic.h
       |
3. Server skeleton
       |
4. Device logic
       |
5. Client
       |
6. Authentication + Dispatcher
       |
7. Integration
       |
8. Testing + Demo
```

## 16.4. Quy tắc khi thay đổi Protocol

Nếu cần bổ sung command hoặc tham số:

1. Người đề xuất mô tả chức năng.
2. Cả nhóm thống nhất request và response.
3. Người 1 cập nhật `protocol.h` và `protocol.md`.
4. Người 2 cập nhật Client.
5. Người 3 cập nhật Device Logic nếu cần.
6. Cả nhóm kiểm thử lại các chức năng liên quan.

Không tự thay đổi giao thức chỉ để phù hợp với code riêng của một thành viên.

---

# 17. Kết luận

Mục tiêu của dự án là xây dựng một hệ thống mô phỏng có giao tiếp mạng thực sự, trong đó mỗi thiết bị hoạt động độc lập và Controller quản lý, cấu hình, điều khiển chúng.

Ba thành viên có trách nhiệm chính riêng biệt:

- Người 1: giao tiếp mạng, protocol và bảo mật.
- Người 2: ứng dụng điều khiển, quản lý vườn và tích hợp.
- Người 3: mô phỏng thiết bị và tự động hóa.

Ba module phải tuân thủ các header và protocol chung.

Ưu tiên quan trọng nhất là hoàn thành một luồng hoạt động end-to-end:

```text
DISCOVERY
    |
TCP CONNECT
    |
AUTHENTICATION
    |
GET_INFO
    |
SET_PARAM / CONTROL
    |
DEVICE LOGIC
    |
RESPONSE
```

>>>>>>> origin/Hoang1
Sau khi luồng này hoạt động ổn định, nhóm tiếp tục hoàn thiện scheduler, sensor data relay, logging và các kịch bản tự động hóa.