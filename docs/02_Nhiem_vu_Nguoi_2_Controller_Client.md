# NHIỆM VỤ NGƯỜI 2

# Controller Client, Discovery và Quản lý vườn cây

## 1. Mục tiêu

Phụ trách toàn bộ chương trình phía người dùng trong dự án **Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động**.

Xây dựng chương trình `garden_client` bằng C trên Linux, cho phép người dùng:

- Khởi tạo và quản lý danh tính ứng dụng Controller.
- Quét các thiết bị đang hoạt động trong mạng LAN.
- Hiển thị danh sách thiết bị được phát hiện.
- Tạo và quản lý nhiều vườn cây.
- Thêm hoặc xóa thiết bị khỏi từng vườn.
- Kết nối TCP tới thiết bị.
- Xác thực bằng password và nhận token.
- Xem thông tin và trạng thái thiết bị.
- Bật/tắt thiết bị.
- Cấu hình các thông số tưới nước, bón phân và đèn.
- Điều khiển thiết bị thủ công.
- Đổi password thiết bị.
- Lấy dữ liệu cảm biến và chuyển tiếp tới các thiết bị sử dụng dữ liệu đó.

Người 2 phụ trách giao diện CLI, quản lý dữ liệu phía Controller và giao tiếp mạng phía client.

Người 2 **không phụ trách**:

- TCP Server phía thiết bị.
- UDP Discovery Responder.
- Xác thực và quản lý token phía Server.
- Thuật toán tưới nước tự động.
- Thuật toán bón phân tự động.
- Thuật toán điều khiển đèn.
- Thuật toán lấy mẫu cảm biến.

---

## 2. Kiến trúc và trách nhiệm

### 2.1. Vị trí của Controller

Controller là chương trình trung tâm để người dùng thao tác với các thiết bị trong hệ thống.

Executable:

```text
garden_client
```

Controller có nhiệm vụ giao tiếp với nhiều Device Simulator thông qua UDP và TCP.

```text
                    GARDEN CLIENT
                         |
             +-----------+-----------+
             |           |           |
             v           v           v
         DISCOVERY     GARDEN      DEVICE
          CLIENT      MANAGER     MANAGER
             |           |           |
             |           |           |
             v           v           v
         UDP Scan     Storage     TCP Client
                                     |
                                     v
                               Authentication
                                     |
                                     v
                               Command Request
                                     |
                                     v
                              DEVICE SERVERS
```

### 2.2. Luồng hoạt động tổng thể

```text
START GARDEN CLIENT
        |
        v
LOAD APP ID
        |
        v
LOAD GARDEN DATA
        |
        v
DISPLAY MAIN MENU
        |
        v
SCAN DEVICES
        |
        v
RECEIVE UDP DISCOVERY RESPONSES
        |
        v
DISPLAY DISCOVERED DEVICES
        |
        v
ADD DEVICE TO GARDEN
        |
        v
SELECT DEVICE
        |
        v
TCP CONNECT
        |
        v
SEND HELLO + PASSWORD
        |
        v
RECEIVE AUTH_OK
        |
        v
STORE TOKEN IN MEMORY
        |
        v
SEND COMMANDS
        |
        v
RECEIVE AND DISPLAY RESPONSES
        |
        v
DISCONNECT
        |
        v
CLEAR TOKEN
```

### 2.3. Các thành phần chính

| Thành phần | Trách nhiệm |
|---|---|
| App Identity | Tạo và quản lý App ID |
| Discovery Client | Quét thiết bị qua UDP |
| TCP Client | Kết nối và giao tiếp với Device Server |
| Authentication Client | Gửi HELLO và nhận token |
| Garden Manager | Quản lý vườn và thiết bị |
| Device Manager | Quản lý thông tin và trạng thái kết nối |
| Command Handler | Tạo request và xử lý response |
| Sensor Relay | Chuyển tiếp dữ liệu cảm biến |
| CLI | Giao diện dòng lệnh |
| Storage | Lưu và đọc dữ liệu ứng dụng |

---

## 3. Khởi tạo ứng dụng và App ID

### 3.1. Mục đích

Mỗi Controller cần có một `app_id` duy nhất để Device Server nhận diện ứng dụng đang kết nối.

App ID không phải password và không thay thế quá trình xác thực.

App ID được tạo trong lần chạy đầu tiên và được lưu lại để các lần chạy tiếp theo sử dụng cùng một ID.

Ví dụ:

```text
APP-7F3A91C2
```

### 3.2. Yêu cầu

Khi khởi động:

1. Kiểm tra file lưu App ID.
2. Nếu file tồn tại và dữ liệu hợp lệ, đọc App ID.
3. Nếu chưa tồn tại, sinh App ID mới. Nếu đã có nhưng sai cú pháp hoặc lỗi đọc, báo lỗi khởi động.
4. Lưu App ID vào file.
5. Sử dụng App ID cho các lần Discovery và Authentication.

Lưu tại:

```text
data/
    app_id.conf
```

### 3.3. Sinh App ID

Sinh phần đuôi App ID bằng 16 byte ngẫu nhiên mã hóa hex và thêm tiền tố `APP-`. Đọc/ghi theo cú pháp file 00, mục 3.1. Lưu file nguyên tử trước khi dùng ID.

Có thể sử dụng:

```text
/dev/urandom
```

hoặc API sinh số ngẫu nhiên an toàn của hệ điều hành.

App ID chỉ dùng để định danh Controller. Token mới là thông tin xác thực được cấp sau khi password hợp lệ.

---

## 4. Quản lý vườn cây

### 4.1. Chức năng

Người dùng có thể:

- Tạo vườn mới.
- Đặt tên vườn.
- Liệt kê tất cả vườn.
- Chọn vườn đang thao tác.
- Đổi tên vườn.
- Xóa vườn.
- Thêm thiết bị vào vườn.
- Xóa thiết bị khỏi vườn.
- Xem danh sách thiết bị thuộc một vườn.

Một Controller có thể quản lý nhiều vườn.

Mỗi Device ID thuộc tối đa một vườn và mỗi vườn có tối đa một Sensor.

### 4.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef GARDEN_H
#define GARDEN_H

#include "protocol.h"

#define MAX_GARDENS 50
#define MAX_DEVICES_PER_GARDEN 100

typedef struct {
    char device_id[MAX_DEVICE_ID_LENGTH + 1];
    DeviceType type;
    char device_name[MAX_DEVICE_NAME_LENGTH + 1];

    char ip_address[64];
    int tcp_port;

    int is_connected;
} DeviceRecord;

typedef struct {
    char garden_id[64];
    char garden_name[128];

    DeviceRecord devices[MAX_DEVICES_PER_GARDEN];
    int device_count;
} Garden;

typedef struct {
    Garden gardens[MAX_GARDENS];
    int garden_count;

    int selected_garden;
} GardenManager;

#endif
```

Có thể bổ sung các trường nếu cần, nhưng phải thống nhất với module Device Manager.

### 4.3. Các thao tác quản lý

Các hàm gợi ý:

```c
int garden_create(const char *name);

int garden_rename(
    const char *garden_id,
    const char *new_name
);

int garden_remove(const char *garden_id);

int garden_add_device(
    const char *garden_id,
    const DeviceRecord *device
);

int garden_remove_device(
    const char *garden_id,
    const char *device_id
);

int garden_list(void);

int garden_select(const char *garden_id);
```

Yêu cầu:

- Kiểm tra giới hạn số lượng vườn.
- Kiểm tra giới hạn số lượng thiết bị.
- Mỗi Device ID chỉ thuộc một vườn trong Controller. Mỗi vườn có tối đa một Sensor. Kiểm tra khi thêm và khi tải từ file.
- Đồng bộ danh sách vườn giữa CLI và relay. Lấy bản sao danh sách dưới mutex, giải phóng mutex trước I/O. Khi xóa thiết bị hoặc vườn, ngừng tạo lượt relay mới, cho request đã gửi kết thúc rồi xóa trạng thái relay liên quan.
- Kiểm tra Garden ID trước khi thao tác.
- Kiểm tra dữ liệu đầu vào.
- Cập nhật dữ liệu lưu trữ sau khi thay đổi.

### 4.4. Lưu trữ

Phiên bản đầu không cần database.

Dùng file text theo mẫu sau. Đọc các file theo thứ tự tên; bỏ cả file sai cấu trúc hoặc xung đột Device ID với vườn đã tải và báo rõ file lỗi.

Ví dụ:

```text
data/
    app_id.conf
    gardens/
        garden_001.dat
        garden_002.dat
```

Thông tin một vườn:

```text
GARDEN_ID=G001
GARDEN_NAME=Garden A

DEVICE_COUNT=2

DEVICE=DEV-S01|SENSOR|Soil Sensor|192.168.1.10|41001
DEVICE=DEV-I01|IRRIGATION|Irrigation Controller|192.168.1.11|41002
```

Yêu cầu:

- Đọc được dữ liệu khi khởi động.
- Lưu dữ liệu sau khi tạo, sửa hoặc xóa.
- Không làm mất toàn bộ dữ liệu nếu một file bị lỗi.
- Kiểm tra dữ liệu khi đọc.
- Không lưu token vào file vườn.
- Không lưu password trong file vườn.

Nên ghi file tạm rồi đổi tên sang file chính sau khi ghi thành công để giảm nguy cơ hỏng dữ liệu khi chương trình bị dừng đột ngột.

---

## 5. Quét thiết bị qua UDP Discovery

### 5.1. Mục tiêu

Controller phải tìm được các Device Simulator đang hoạt động trong cùng mạng LAN.

Discovery sử dụng UDP Broadcast.

UDP Discovery Port:

```text
37020
```

### 5.2. Request

Controller gửi:

```text
DISCOVER|1|<app_id>
```

Ví dụ:

```text
DISCOVER|1|APP-7F3A91C2
```

### 5.3. Response

Device Server phản hồi:

```text
DEVICE|1|<device_id>|<device_type>|<tcp_port>|<device_name>
```

Ví dụ:

```text
DEVICE|1|DEV-S01|SENSOR|41001|Soil Sensor
DEVICE|1|DEV-I01|IRRIGATION|41002|Irrigation Controller
DEVICE|1|DEV-F01|FERTILIZER|41003|Fertilizer Controller
DEVICE|1|DEV-L01|LIGHT|41004|Garden Light
```

IP address được lấy từ địa chỉ nguồn của UDP packet, không lấy từ nội dung response.

### 5.4. Quy trình quét

```text
START DISCOVERY
       |
       v
CREATE UDP SOCKET
       |
       v
ENABLE SO_BROADCAST
       |
       v
SEND DISCOVER REQUEST
       |
       v
WAIT FOR RESPONSES
       |
       v
RECEIVE UDP PACKETS
       |
       v
PARSE DEVICE RESPONSE
       |
       v
CHECK DEVICE ID
       |
       +---- DUPLICATE ----> UPDATE/IGNORE
       |
       v
ADD TO DISCOVERED LIST
       |
       v
TIMEOUT
       |
       v
DISPLAY DEVICE LIST
```

### 5.5. Yêu cầu kỹ thuật

- Tạo UDP socket bằng `socket(AF_INET, SOCK_DGRAM, 0)`.
- Bật `SO_BROADCAST`.
- Gửi request đến broadcast address và port 37020.
- Dùng `select()` hoặc `poll()` để chờ response có timeout.
- Tổng thời gian chờ: `DISCOVERY_TIMEOUT_SEC` = 3 giây (không đặt lại sau mỗi response).
- Nhận response bằng `recvfrom()`.
- Lấy IP từ `sockaddr_in` của packet nguồn.
- Parse response.
- Kiểm tra Protocol Version.
- Loại bỏ bản ghi trùng theo Device ID.
- Không ghi nhận response sai format.

Có thể sử dụng broadcast address phù hợp với subnet demo, ví dụ:

```text
192.168.1.255
```

Không nên mặc định rằng `255.255.255.255` luôn được router hoặc hệ điều hành chuyển tiếp.

Broadcast thường không đi qua subnet/VLAN. Các tiến trình demo nên chạy trên cùng LAN/subnet.

### 5.6. API

```c
int discover_devices(
    DeviceRecord *out,
    int capacity
);
```

Quy ước:

```text
>= 0 : Số thiết bị tìm thấy
-1   : Lỗi tạo socket hoặc gửi request
-2   : Lỗi xử lý discovery
```

Có thể bổ sung timeout và broadcast address vào tham số nếu cần.

### 5.7. Danh sách thiết bị tìm thấy

Cần phân biệt:

- Discovered Devices: các thiết bị vừa tìm thấy qua lần quét.
- Garden Devices: các thiết bị đã được người dùng thêm vào vườn.
- Connected Devices: các thiết bị đang có TCP session.

Không được coi thiết bị đã được phát hiện là thiết bị đã kết nối hoặc đã xác thực.

---

## 6. TCP Client và Authentication

### 6.1. Kết nối TCP

Sau khi người dùng chọn thiết bị, Controller sử dụng:

- IP address lấy từ Discovery.
- TCP port lấy từ Discovery.

Quy trình:

```text
1. socket(AF_INET, SOCK_STREAM, 0)
2. connect()
3. Gửi HELLO
4. Nhận AUTH_OK hoặc AUTH_FAIL
5. Lưu token nếu xác thực thành công
```

### 6.2. TCP framing

Người 2 phải sử dụng các hàm framing đã thống nhất với Người 1:

```c
int send_frame(int fd, const char *payload, const struct timespec *deadline);
int recv_frame(int fd, char *buffer, size_t capacity,
               const struct timespec *deadline);
```

Không tự xây dựng framing khác.

Format frame:

```text
[4-byte payload length][payload]
```

Header 4 byte sử dụng Network Byte Order.

Payload tối đa 4096 byte. Cấp buffer nhận 4097 byte và truyền deadline monotonic chung của request/response cho `send_frame()` và `recv_frame()`.

### 6.3. Authentication Request

Sau khi TCP connect, Controller gửi:

```text
HELLO|1|<app_id>|<password>
```

Ví dụ:

```text
HELLO|1|APP-7F3A91C2|mypassword
```

### 6.4. Authentication Response

Nếu thành công:

```text
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
```

Nếu thất bại:

```text
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Nếu thiết bị đang có session khác:

```text
ERROR|0|DEVICE_BUSY|Device already has an active session
```

### 6.5. Quản lý session phía Controller

`DeviceSession` do `tcp_client.h` sở hữu. Mỗi `DeviceRecord` dùng một session ổn định theo Device ID, có fd, trạng thái xác thực, token, metadata đã xác thực (`device_id`, `type`, `device_name`), `uint32_t next_request_id`, thời điểm response cuối và một mutex.

Khi nhận `AUTH_OK`, Client kiểm tra version, số trường, cú pháp token, Device ID và loại so với `DeviceRecord` đã chọn. Tên hợp lệ từ `AUTH_OK` được giữ để hiển thị. Nếu metadata không khớp hoặc response sai cấu trúc, đóng socket và xóa token. Sau xác thực hợp lệ, đặt Request ID đầu là 2.

CLI, keepalive và relay đi qua cùng session API. Mutex bao việc kiểm tra trạng thái, cấp Request ID, tạo payload, gửi, đọc và xác thực response, cập nhật trạng thái hoặc đóng fd. Không giữ mutex quản lý vườn trong các bước mạng. Đóng/xóa token dưới cùng mutex để thread nền không dùng fd đã bị thay thế. Trước khi hủy session, ngừng cấp tham chiếu mới và đợi các tác vụ đang dùng session hoàn tất.

### 6.6. Xử lý lỗi kết nối

Các trường hợp cần xử lý:

- Thiết bị không hoạt động.
- IP không còn hợp lệ.
- TCP port không mở.
- `connect()` thất bại.
- Password sai.
- Server trả `DEVICE_BUSY`.
- Server đóng connection.
- Request timeout.
- Response sai format.

Khi gặp lỗi mất kết nối, phải đóng socket và cập nhật trạng thái session.

Không để lỗi của một thiết bị làm chương trình Controller bị crash.

### 6.7. Timeout và giữ kết nối phía Controller

Giá trị lấy theo mục 3.9 của file `00_Ke_hoach_va_phan_cong.md`.

| Thao tác | Giới hạn | Xử lý |
|---|---:|---|
| TCP connect | `CONNECT_TIMEOUT_SEC` = 3 giây | Dùng non-blocking connect và `poll()` |
| Gửi request, chờ response (kể cả HELLO) | `IO_TIMEOUT_SEC` = 5 giây | Đóng socket, xóa token, báo lỗi |
| Session không có request | `KEEPALIVE_INTERVAL_SEC` = 20 giây | Gửi `GET_INFO` |

Quy tắc:

- Nhập password **trước** khi gọi `connect()`, vì Server chỉ chờ HELLO 5 giây.
- Keepalive và Sensor Relay chạy trên thread nền để không bị dừng khi CLI đang chờ người dùng nhập.
- Dùng một deadline monotonic chung kể từ lúc bắt đầu gửi payload đến khi nhận đủ response. Keepalive kiểm tra lại độ rảnh sau khi lấy mutex session. Poll Sensor thành công đã tính là hoạt động của session Sensor.
- Request hết hạn có thể đã được thực hiện. Chỉ relay tự thử lại mẫu theo mục 13. Trường hợp `CHANGE_PASSWORD` mất ACK, hướng dẫn người dùng xác minh password bằng một phiên mới.
- Mất session thì không tự đăng nhập lại; thông báo để người dùng kết nối và nhập password.

---

## 7. Gửi Request và xử lý Response

### 7.1. Request ID

Sau khi xác thực thành công, Controller sử dụng Request ID tăng dần.

Ví dụ:

```text
GET_INFO|2|TOKEN_ABC
CONTROL|3|TOKEN_ABC|POWER|ON
SET_PARAM|4|TOKEN_ABC|HMIN|30
```

Mỗi request phải có một Request ID riêng trong session.

Trong phiên bản đầu:

- Một request được gửi tại một thời điểm.
- Controller chờ response tương ứng.
- Sau khi nhận response mới gửi request tiếp theo.

Không cần triển khai nhiều request đồng thời trên cùng TCP connection.

### 7.2. Hàm gửi request chung

```c
int client_send_request(DeviceSession *session, const char *command,
                        const char *const args[], size_t arg_count,
                        char *response, size_t response_capacity);
```

Caller truyền tên lệnh và các trường đứng sau token; `GET_INFO` có `arg_count=0`. Hàm tự cấp Request ID, chèn token và làm trọn trao đổi dưới mutex session. Buffer response cấp ít nhất 4097 byte. Trả `0` khi nhận response protocol hợp lệ, kể cả `ERROR` hợp lệ của Server. Nếu lỗi I/O, hết hạn, lệch Request ID, sai cấu trúc hoặc sai định danh trong `INFO`, đóng session và trả giá trị âm. Sau `UNAUTHORIZED` hoặc `PASSWORD_CHANGED` hợp lệ, cập nhật và đóng session trước khi nhả mutex.

### 7.3. Phân loại response

Response thành công:

```text
OK|<request_id>|<message>
```

Response thông tin:

```text
INFO|<request_id>|<device_id>|<device_type>|<data>
```

Response lỗi:

```text
ERROR|<request_id>|<error_code>|<message>
```

Controller cần:

- Kiểm tra Request ID.
- Kiểm tra loại response.
- Kiểm tra số trường.
- Hiển thị thông báo phù hợp.
- Không giả định mọi response đều là `OK`.

`GET_INFO` chỉ thành công với `INFO` đúng loại và đúng ID thiết bị. Các lệnh còn lại chỉ thành công với `OK` và mã thông báo tương ứng trong file 00, mục 3.6. CLI hiển thị lỗi protocol hoặc lỗi thao tác tương ứng.

---

## 8. Lấy thông tin thiết bị

### 8.1. GET_INFO

Request:

```text
GET_INFO|<request_id>|<token>
```

Ví dụ:

```text
GET_INFO|2|TOKEN_ABC
```

Response ví dụ:

```text
INFO|2|DEV-S01|SENSOR|HUMIDITY=45;N=30;P=20;K=25;SAMPLE_INTERVAL_MIN=5
```

Controller không được hard-code thông tin mẫu để thay thế dữ liệu thực tế nhận từ thiết bị.

### 8.2. Sensor

Hiển thị các trường được Sensor cung cấp:

- Độ ẩm đất (Humidity).
- N.
- P.
- K.
- Thời điểm cập nhật, đổi từ `LAST_UPDATE` (Unix giây UTC) sang giờ cục bộ.
- Chu kỳ lấy mẫu và trạng thái Sensor có dữ liệu. Relay đọc thêm `SAMPLE_ID` và `SAMPLE_AGE_SEC`.

Ví dụ:

```text
===== SENSOR INFORMATION =====

Device ID: DEV-S01
Device Name: Soil Sensor

Humidity: 45 %
Nitrogen: 30 mg/kg
Phosphorus: 20 mg/kg
Potassium: 25 mg/kg

Sample Interval: 5 minutes
Last Update: 10:30:00
```

Khi `SENSOR_DATA_VALID=NO`, hiển thị chưa có mẫu và bỏ qua relay.

### 8.3. Irrigation

Hiển thị:

- Trạng thái bật/tắt.
- Trạng thái máy bơm.
- Chế độ tự động.
- HMIN.
- HMAX.
- Lịch tưới.
- Thời lượng tưới.

Ví dụ:

```text
===== IRRIGATION INFORMATION =====

Device ID: DEV-I01
Power: ON
Pump State: OFF

Auto Enabled: ON
HMIN: 30 %
HMAX: 70 %

Schedule: 06:00,17:30
Water Duration: 10 seconds
```

### 8.4. Fertilizer

Hiển thị:

- Trạng thái thiết bị.
- Chế độ tự động.
- NMIN.
- PMIN.
- KMIN.
- Nồng độ phân bón.
- Thể tích dung dịch.
- Trạng thái bón phân.

Ví dụ:

```text
===== FERTILIZER INFORMATION =====

Device ID: DEV-F01
Power: ON

Auto Enabled: ON

NMIN: 20
PMIN: 15
KMIN: 25

Concentration: 2.5 g/L
Volume: 5 L

Fertilizer Mass: 12.5 g
```

Khối lượng phân bón mô phỏng cho một lần:

\[
m = C \times V
\]

Trong đó:

- \(C\): nồng độ phân bón (g/L).
- \(V\): thể tích dung dịch (L).
- \(m\): khối lượng phân bón (g).

### 8.5. Light

Hiển thị:

- Trạng thái bật/tắt.
- Công suất.
- Chế độ lịch.
- Lịch bật/tắt.
- Trạng thái đèn.

Ví dụ:

```text
===== LIGHT INFORMATION =====

Device ID: DEV-L01
Power: ON

Power Rating: 60 W
Schedule Enabled: ON

Schedule: 18:00-22:00
Light State: OFF
```

Đọc đúng các key INFO được liệt kê ở file 03, mục 14. Từ chối key bắt buộc thiếu hoặc trùng. Có thể bỏ qua key bổ sung hợp lệ về cú pháp.

---

## 9. Bật/Tắt thiết bị và điều khiển thủ công

### 9.1. CONTROL

Dùng để bật/tắt thiết bị.

Request bật:

```text
CONTROL|<request_id>|<token>|POWER|ON
```

Request tắt:

```text
CONTROL|<request_id>|<token>|POWER|OFF
```

Ví dụ:

```text
CONTROL|3|TOKEN_ABC|POWER|ON
```

Response:

```text
OK|3|POWER_CHANGED
```

Controller chỉ hiển thị thao tác phù hợp với loại thiết bị.

Tuy nhiên, kiểm tra ở Controller chỉ nhằm cải thiện trải nghiệm người dùng. Device Server vẫn phải kiểm tra command và loại thiết bị.

### 9.2. MANUAL

Điều khiển thủ công được thực hiện qua command `MANUAL`.

Các action thống nhất:

| Thiết bị | Action |
|---|---|
| Irrigation | `PUMP_ON` |
| Irrigation | `PUMP_OFF` |
| Fertilizer | `FERTILIZE` |
| Light | `LIGHT_ON` |
| Light | `LIGHT_OFF` |

Ví dụ:

```text
MANUAL|4|TOKEN_I|PUMP_ON|-
MANUAL|5|TOKEN_I|PUMP_OFF|-
MANUAL|6|TOKEN_F|FERTILIZE|-
MANUAL|7|TOKEN_L|LIGHT_ON|-
MANUAL|8|TOKEN_L|LIGHT_OFF|-
```

Response:

```text
OK|4|MANUAL_ACTION_COMPLETED
```

Controller cần:

- Hiển thị đúng action theo device type.
- Yêu cầu xác nhận nếu thao tác có thể làm thiết bị hoạt động.
- Hiển thị kết quả từ server.
- Không tự giả định thao tác thành công khi chưa nhận response.

Người 3 chịu trách nhiệm xử lý xung đột giữa điều khiển thủ công và chế độ tự động.

---

## 10. Cấu hình thiết bị tưới nước

### 10.1. Các tham số

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `HMIN` | Ngưỡng độ ẩm thấp | % |
| `HMAX` | Ngưỡng độ ẩm cao | % |
| `HUMIDITY_RANGE` | Đổi đồng thời hai ngưỡng | % |
| `SCHEDULE` | Lịch tưới | Giờ |
| `WATER_DURATION_SEC` | Thời lượng tưới | Giây |
| `AUTO_ENABLED` | Bật/tắt tự động | ON/OFF |

### 10.2. Ví dụ command

Bật chế độ tự động:

```text
SET_PARAM|9|TOKEN_I|AUTO_ENABLED|ON
```

Tắt chế độ tự động:

```text
SET_PARAM|10|TOKEN_I|AUTO_ENABLED|OFF
```

Đặt ngưỡng độ ẩm:

```text
SET_PARAM|11|TOKEN_I|HUMIDITY_RANGE|30,70
```

Đặt lịch tưới:

```text
SET_PARAM|13|TOKEN_I|SCHEDULE|06:00,17:30
```

Đặt thời lượng tưới:

```text
SET_PARAM|14|TOKEN_I|WATER_DURATION_SEC|10
```

Response:

```text
OK|11|PARAMETER_UPDATED
```

### 10.3. Kiểm tra đầu vào

Controller cần kiểm tra:

- HMIN và HMAX là số hợp lệ.
- Giá trị độ ẩm nằm trong khoảng 0–100.
- HMIN phải nhỏ hơn HMAX. Menu gửi cặp qua `HUMIDITY_RANGE` để tránh lỗi khi một giá trị trung gian vượt ngưỡng cũ.
- Thời lượng tưới phải lớn hơn 0.
- Lịch phải đúng format giờ.

Điều kiện:

\[
0 \leq HMIN < HMAX \leq 100
\]

Server và Device Logic vẫn phải kiểm tra lại. Không được chỉ dựa vào kiểm tra ở Controller.

### 10.4. Menu cấu hình

```text
===== IRRIGATION CONFIGURATION =====

1. Enable automatic mode
2. Disable automatic mode
3. Set HMIN
4. Set HMAX
5. Set watering schedule
6. Set watering duration
7. View current configuration
8. Set HMIN and HMAX together
0. Back
```

---

## 11. Cấu hình thiết bị bón phân NPK

### 11.1. Các tham số

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `NMIN` | Ngưỡng Nitrogen | Theo đơn vị Sensor |
| `PMIN` | Ngưỡng Phosphorus | Theo đơn vị Sensor |
| `KMIN` | Ngưỡng Potassium | Theo đơn vị Sensor |
| `CONCENTRATION_G_PER_L` | Nồng độ phân bón | g/L |
| `VOLUME_L` | Thể tích dung dịch | L |
| `AUTO_ENABLED` | Bật/tắt tự động | ON/OFF |

### 11.2. Ví dụ command

```text
SET_PARAM|15|TOKEN_F|NMIN|20
SET_PARAM|16|TOKEN_F|PMIN|15
SET_PARAM|17|TOKEN_F|KMIN|25
```

Đặt nồng độ:

```text
SET_PARAM|18|TOKEN_F|CONCENTRATION_G_PER_L|2.5
```

Đặt thể tích:

```text
SET_PARAM|19|TOKEN_F|VOLUME_L|5
```

Bật/tắt tự động:

```text
SET_PARAM|20|TOKEN_F|AUTO_ENABLED|ON
SET_PARAM|21|TOKEN_F|AUTO_ENABLED|OFF
```

Response:

```text
OK|18|PARAMETER_UPDATED
```

### 11.3. Hiển thị đơn vị

Controller phải hiển thị rõ đơn vị:

```text
Nitrogen threshold: 20 mg/kg
Phosphorus threshold: 15 mg/kg
Potassium threshold: 25 mg/kg

Concentration: 2.5 g/L
Volume: 5 L

Total fertilizer mass: 12.5 g
```

Khối lượng phân bón:

\[
m = C \times V
\]

Với ví dụ trên:

\[
m = 2.5 \times 5 = 12.5\text{ g}
\]

### 11.4. Menu cấu hình

```text
===== FERTILIZER CONFIGURATION =====

1. Set NMIN
2. Set PMIN
3. Set KMIN
4. Set concentration (g/L)
5. Set volume (L)
6. Enable automatic mode
7. Disable automatic mode
8. View current configuration
0. Back
```

---

## 12. Cấu hình đèn quang hợp

### 12.1. Các tham số

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `POWER_WATT` | Công suất đèn | W |
| `SCHEDULE` | Lịch bật/tắt | HH:MM-HH:MM |
| `SCHEDULE_ENABLED` | Bật/tắt chế độ lịch | ON/OFF |

### 12.2. Ví dụ command

Đặt công suất:

```text
SET_PARAM|22|TOKEN_L|POWER_WATT|60
```

Đặt lịch:

```text
SET_PARAM|23|TOKEN_L|SCHEDULE|18:00-22:00
```

Bật chế độ lịch:

```text
SET_PARAM|24|TOKEN_L|SCHEDULE_ENABLED|ON
```

Tắt chế độ lịch:

```text
SET_PARAM|25|TOKEN_L|SCHEDULE_ENABLED|OFF
```

Response:

```text
OK|22|PARAMETER_UPDATED
```

### 12.3. Menu cấu hình

```text
===== LIGHT CONFIGURATION =====

1. Set power (W)
2. Set schedule
3. Enable schedule
4. Disable schedule
5. Manual ON
6. Manual OFF
7. View current configuration
0. Back
```

Khi nhập lịch, Controller cần kiểm tra format cơ bản.

Device Logic chịu trách nhiệm xử lý lịch và điều phối giữa điều khiển thủ công với tự động.

---

## 13. Chuyển tiếp dữ liệu cảm biến

Đây là nhiệm vụ quan trọng của Controller trong kiến trúc phiên bản đầu.

Irrigation và Fertilizer cần sử dụng dữ liệu từ Sensor để thực hiện thuật toán tự động.

Thay vì để hai thiết bị tự tạo dữ liệu cảm biến riêng, Controller chịu trách nhiệm lấy snapshot từ Sensor và chuyển tiếp đến các thiết bị liên quan.

### 13.1. Luồng hoạt động

Thread relay duyệt các vườn có Sensor, độc lập với vườn đang chọn. Với mỗi vườn, đọc `GET_INFO` từ session Sensor đã xác thực, kiểm tra nguồn và đủ trường, rồi chuyển mẫu hiện tại tới các session Irrigation/Fertilizer đang kết nối trong cùng vườn. Chỉ thực hiện một lượt relay đang gửi trên mỗi đích. Đích được cấu hình `SENSOR_SOURCE_ID` bằng ID của Sensor trong vườn.

### 13.2. SensorSnapshot

Dùng `sensor_snapshot.h` ở file 03, mục 10.4. `LAST_UPDATE` dùng để hiển thị. Relay phân biệt mẫu bằng nguồn và `SAMPLE_ID`, tính tuổi từ `SAMPLE_AGE_SEC` và đồng hồ monotonic của Client theo file 00, mục 3.8.

### 13.3. Request chuyển tiếp

```text
SET_PARAM|10|TOKEN_I|SENSOR_SAMPLE|DEV-S01,0123456789abcdef0123456789abcdef.1,0,25.5
SET_PARAM|11|TOKEN_F|SENSOR_SAMPLE|DEV-S01,0123456789abcdef0123456789abcdef.1,0,18,20,16
```

Mỗi request mang cả mẫu cần thiết cho một đích. Key `SENSOR_SAMPLE` dùng riêng cho relay.

### 13.4. Chu kỳ và retry

Cứ `SENSOR_POLL_INTERVAL_SEC` (5 giây), đọc Sensor nếu session hoạt động. Nếu lượt trước chưa xong thì dời lượt tiếp theo, không chạy song song trên cùng đích. Chỉ thử gửi nếu mẫu hiện tại hợp lệ và còn hạn. Ghi nhận ACK `SAMPLE_ACCEPTED` độc lập cho từng đích. Khi đích mất kết nối hoặc không nhận được ACK, thử lại mẫu hiện tại ở lượt sau khi cả hai đã kết nối; nếu có mẫu mới hơn, gửi mẫu mới. Nếu đích vừa xác thực lại, có thể gửi lại mẫu hiện tại để phục hồi sau khi đích khởi động lại. Đích đang chạy xác nhận mẫu lặp mà không gia hạn hay kích hoạt lại.

Khi Sensor không có mẫu hợp lệ hoặc mất kết nối, dừng relay vườn đó, báo trạng thái trên CLI và chờ người dùng đăng nhập lại nếu cần. Thiết bị đích tự hết hạn mẫu cũ.

---

## 14. Đổi password thiết bị

### 14.1. Quy trình

Controller yêu cầu người dùng nhập:

- Password hiện tại.
- Password mới.
- Xác nhận password mới.

Sau đó gửi:

```text
CHANGE_PASSWORD|<request_id>|<token>|<old_password>|<new_password>
```

Ví dụ:

```text
CHANGE_PASSWORD|34|TOKEN_ABC|oldpass|newpass
```

### 14.2. Response

Thành công:

```text
OK|34|PASSWORD_CHANGED
```

Thất bại:

```text
ERROR|34|INVALID_ARGUMENT|Invalid password
```

### 14.3. Xử lý sau khi đổi password

Theo chính sách đã thống nhất, Device Server thu hồi session/token cũ sau khi đổi password.

Controller cần:

1. Hiển thị kết quả.
2. Đóng TCP connection cũ.
3. Xóa token khỏi bộ nhớ.
4. Đánh dấu thiết bị chưa xác thực.
5. Yêu cầu người dùng đăng nhập lại bằng password mới nếu muốn tiếp tục điều khiển.

Không hiển thị password ra terminal khi nhập.

Trên Linux có thể sử dụng `termios` để tắt echo khi nhập password.

Không lưu password hoặc token trong file vườn hay log.

---

## 15. Menu CLI

### 15.1. Main Menu

Đề xuất:

```text
=================================
       GARDEN CONTROLLER
=================================

1. Quan ly vuon
2. Quet thiet bi
3. Danh sach thiet bi da tim thay
4. Them thiet bi vao vuon
5. Ket noi thiet bi
6. Danh sach thiet bi trong vuon
7. Xem thong tin thiet bi
8. Bat/Tat thiet bi
9. Cau hinh tuoi nuoc
10. Cau hinh bon phan NPK
11. Cau hinh den quang hop
12. Dieu khien thu cong
13. Doi mat khau
14. Cap nhat du lieu cam bien
0. Thoat

Lua chon:
```

### 15.2. Garden Menu

```text
========== GARDEN MANAGEMENT ==========

1. Tao vuon
2. Doi ten vuon
3. Xoa vuon
4. Danh sach vuon
5. Chon vuon
6. Them thiet bi vao vuon
7. Xoa thiet bi khoi vuon
8. Danh sach thiet bi trong vuon
0. Quay lai
```

### 15.3. Device Menu

Sau khi chọn một thiết bị:

```text
========== DEVICE MANAGEMENT ==========

Device ID: DEV-I01
Device Type: IRRIGATION
Connection: CONNECTED
Authentication: SUCCESS

1. Xem thong tin
2. Bat thiet bi
3. Tat thiet bi
4. Cau hinh
5. Dieu khien thu cong
6. Doi password
7. Ngat ket noi
0. Quay lai
```

### 15.4. Nguyên tắc thiết kế CLI

- Chỉ hiển thị chức năng phù hợp với loại thiết bị.
- Không hiển thị cấu hình tưới cho Sensor.
- Không hiển thị cấu hình NPK cho Light.
- Không hiển thị điều khiển máy bơm cho Fertilizer.
- Kiểm tra đầu vào trước khi gửi command.
- Hiển thị response thực tế từ Server.
- Không coi thao tác gửi request thành công là thao tác thiết bị đã thành công.
- Không in password/token ra terminal.

---

## 16. Cấu trúc file phụ trách

```text
include/
    garden.h
    tcp_client.h
    discovery_client.h
    app_identity.h
    device_manager.h
    cli.h
    storage.h

src/
    client/
        main.c
        app_identity.c
        discovery_client.c
        tcp_client.c
        garden.c
        device_manager.c
        device_menu.c
        command_handler.c
        sensor_relay.c
        cli.c
        storage.c
```

### 16.1. `app_identity.c`

Phụ trách:

- Đọc App ID.
- Sinh App ID nếu chưa tồn tại.
- Lưu App ID.
- Kiểm tra format.

### 16.2. `discovery_client.c`

Phụ trách:

- Tạo UDP socket.
- Bật `SO_BROADCAST`.
- Gửi DISCOVER.
- Nhận DEVICE response.
- Parse thông tin.
- Loại bỏ bản ghi trùng.

### 16.3. `tcp_client.c`

Phụ trách:

- TCP socket.
- Connect.
- Authentication.
- Gửi request.
- Nhận response.
- Disconnect.
- Quản lý session.

Sử dụng framing API từ Người 1.

### 16.4. `garden.c`

Phụ trách:

- Tạo vườn.
- Đổi tên vườn.
- Xóa vườn.
- Thêm thiết bị.
- Xóa thiết bị.
- Liệt kê vườn.
- Chọn vườn.

### 16.5. `command_handler.c`

Phụ trách:

- Tạo command.
- Quản lý Request ID.
- Gắn token.
- Gửi request.
- Parse response.
- Chuyển response thành kết quả hiển thị.

### 16.6. `sensor_relay.c`

Phụ trách:

- Lấy thông tin Sensor.
- Parse SensorSnapshot.
- Kiểm tra dữ liệu.
- Chuyển độ ẩm tới Irrigation.
- Chuyển N/P/K tới Fertilizer.
- Quản lý trạng thái cập nhật dữ liệu.

### 16.7. `storage.c`

Phụ trách:

- Đọc file vườn.
- Lưu file vườn.
- Đọc dữ liệu thiết bị.
- Kiểm tra dữ liệu file.
- Ghi file an toàn.

---

## 17. API cần bàn giao

### 17.1. Discovery

```c
int discover_devices(
    DeviceRecord *out,
    int capacity
);
```

### 17.2. TCP Client

```c
int connect_device(const char *ip, int port);
int client_authenticate(DeviceSession *session, const DeviceRecord *expected,
                        const char *app_id, const char *password);
int client_send_request(DeviceSession *session, const char *command,
                        const char *const args[], size_t arg_count,
                        char *response, size_t response_capacity);
void disconnect_device(DeviceSession *session);
```

`connect_device()` trả fd hoặc lỗi. `client_authenticate()` xác thực trên fd đã gắn vào session, trả `0` hoặc lỗi âm, giữ đầy đủ metadata `AUTH_OK` nếu khớp thiết bị đích.

### 17.3. Garden Management

```c
int garden_create(const char *name);

int garden_add_device(
    const char *garden_id,
    const DeviceRecord *device
);

int garden_remove_device(
    const char *garden_id,
    const char *device_id
);

int garden_save(void);

int garden_load(void);
```

### 17.4. Sensor Relay

```c
int sensor_get_snapshot(
    DeviceSession *sensor_session,
    SensorSnapshot *snapshot
);

int relay_snapshot_to_irrigation(
    const SensorSnapshot *snapshot,
    DeviceSession *irrigation_session
);

int relay_snapshot_to_fertilizer(
    const SensorSnapshot *snapshot,
    DeviceSession *fertilizer_session
);
```

Các API là định hướng. Người 2 có thể điều chỉnh chữ ký nhưng phải thống nhất với Người 1 và Người 3.

---

## 18. Phối hợp với các thành viên

### 18.1. Với Người 1 - Device Server

Người 2 cần nhận:

- `protocol.h`.
- `framing.h`.
- Quy tắc TCP framing.
- UDP Discovery format.
- TCP port của từng thiết bị.
- Authentication format.
- Token format.
- Danh sách command.
- Danh sách response.
- Error code.

Người 2 phải sử dụng đúng giao thức đã thống nhất.

Không tự thay đổi tên command hoặc thứ tự trường trong message.

### 18.2. Với Người 3 - Device Logic

Người 2 cần thống nhất:

- Các tham số của từng loại thiết bị.
- Tên parameter.
- Đơn vị của từng parameter.
- Format lịch tưới.
- Format lịch đèn.
- Format trạng thái thiết bị.
- Các action manual.
- Các key nhận dữ liệu cảm biến.
- Quy tắc cập nhật SensorSnapshot.

Người 2 chịu trách nhiệm chuyển dữ liệu từ Sensor tới các thiết bị liên quan.

Người 3 chịu trách nhiệm sử dụng snapshot đó để đánh giá điều kiện tự động.

### 18.3. Các file cần thống nhất

| File | Người phụ trách chính | Người cần phối hợp |
|---|---|---|
| `protocol.h` | Người 1 | Người 2, Người 3 |
| `framing.h` | Người 1 | Người 2 |
| `garden.h` | Người 2 | Người 1 |
| `tcp_client.h` | Người 2 | Người 1 |
| `device_logic.h` | Người 3 | Người 1, Người 2 |
| `SensorSnapshot` | Người 3 | Người 2 |
| `README.md` | Cả nhóm | Cả nhóm |

---

## 19. Các bước triển khai

### Giai đoạn 1: Khởi tạo ứng dụng

- Tạo project `garden_client`.
- Tạo App ID.
- Lưu App ID.
- Đọc lại App ID khi chạy lần tiếp theo.
- Tạo Main Menu.

Kết quả: Controller có thể khởi động và nhận diện chính nó.

### Giai đoạn 2: UDP Discovery

- Tạo UDP socket.
- Bật `SO_BROADCAST`.
- Gửi DISCOVER.
- Nhận DEVICE response.
- Parse thông tin.
- Loại bỏ thiết bị trùng.
- Hiển thị danh sách.

Kết quả: Controller tìm thấy các Device Simulator đang hoạt động.

### Giai đoạn 3: Garden Management

- Tạo vườn.
- Đổi tên vườn.
- Xóa vườn.
- Thêm thiết bị.
- Xóa thiết bị.
- Lưu và đọc dữ liệu.

Kết quả: Người dùng quản lý được nhiều vườn và danh sách thiết bị.

### Giai đoạn 4: TCP Client

- Kết nối TCP.
- Tích hợp framing từ Người 1.
- Gửi HELLO.
- Nhận AUTH_OK hoặc AUTH_FAIL.
- Lưu token.
- Xử lý disconnect.

Kết quả: Controller có thể kết nối và xác thực với một thiết bị.

### Giai đoạn 5: Command Handler

- Tạo hàm gửi request chung.
- Quản lý Request ID.
- Gửi GET_INFO.
- Parse INFO.
- Gửi CONTROL.
- Gửi SET_PARAM.
- Gửi MANUAL.

Kết quả: Controller có thể điều khiển thiết bị.

### Giai đoạn 6: Các menu cấu hình

- Cấu hình tưới nước.
- Cấu hình NPK.
- Cấu hình đèn.
- Đổi password.
- Kiểm tra dữ liệu đầu vào.

Kết quả: Người dùng có thể cấu hình từng loại thiết bị.

### Giai đoạn 7: Sensor Relay

- Lấy dữ liệu từ Sensor.
- Parse snapshot.
- Chuyển độ ẩm tới Irrigation.
- Chuyển N/P/K tới Fertilizer.
- Thực hiện polling.
- Xử lý khi thiết bị mất kết nối.

Kết quả: Các thiết bị tự động có thể sử dụng cùng một nguồn dữ liệu cảm biến.

### Giai đoạn 8: Tích hợp và kiểm thử

- Chạy các Device Simulator.
- Quét thiết bị.
- Thêm thiết bị vào vườn.
- Kết nối và xác thực.
- Gửi command.
- Kiểm tra response.
- Kiểm tra dữ liệu được lưu.
- Kiểm tra Sensor Relay.
- Kiểm tra lỗi mạng.

---

## 20. Test bắt buộc

### 20.1. App Identity

- [ ] Lần đầu chạy tự tạo App ID.
- [ ] App ID được lưu vào file.
- [ ] Lần chạy tiếp theo sử dụng lại App ID, file lỗi báo rõ.
- [ ] App ID không bị tạo lại mỗi lần khởi động bình thường.

### 20.2. UDP Discovery

- [ ] Quét được nhiều thiết bị đang chạy.
- [ ] Nhận đúng Device ID.
- [ ] Nhận đúng Device Type.
- [ ] Nhận đúng Device Name.
- [ ] Nhận đúng IP nguồn.
- [ ] Nhận đúng TCP Port.
- [ ] Không hiển thị trùng Device ID.
- [ ] Không bị treo nếu không có thiết bị phản hồi.
- [ ] Không crash khi nhận packet sai format.

### 20.3. Garden Management

- [ ] Tạo được vườn.
- [ ] Đổi tên được vườn.
- [ ] Xóa được vườn.
- [ ] Liệt kê được các vườn.
- [ ] Chọn được vườn.
- [ ] Thêm được thiết bị vào vườn.
- [ ] Không thêm trùng thiết bị.
- [ ] Xóa được thiết bị khỏi vườn.
- [ ] Dữ liệu vườn còn sau khi tắt và chạy lại chương trình.

### 20.4. TCP và Authentication

- [ ] Kết nối được thiết bị qua TCP.
- [ ] Password đúng được xác thực.
- [ ] Password sai bị từ chối.
- [ ] Nhận và lưu token khi xác thực thành công.
- [ ] Không gửi command khi chưa xác thực.
- [ ] Mọi request đều có token.
- [ ] Request ID tăng đúng.
- [ ] Disconnect xóa token.
- [ ] Server disconnect không làm client crash.
- [ ] Thiết bị không hoạt động được thông báo đúng.
- [ ] Connect và request hết thời gian chờ đúng 3 giây và 5 giây, client không bị treo.
- [ ] Để menu chờ hơn 60 giây, session vẫn còn nhờ keepalive.

### 20.5. Device Information

- [ ] GET_INFO trả thông tin Sensor.
- [ ] GET_INFO trả thông tin Irrigation.
- [ ] GET_INFO trả thông tin Fertilizer.
- [ ] GET_INFO trả thông tin Light.
- [ ] Dữ liệu hiển thị lấy từ response thực tế.
- [ ] Không sử dụng dữ liệu hard-code thay cho response.

### 20.6. Device Control

- [ ] Bật/tắt thiết bị hoạt động.
- [ ] Chỉ hiển thị command phù hợp device type.
- [ ] Manual Irrigation hoạt động.
- [ ] Manual Fertilizer hoạt động.
- [ ] Manual Light hoạt động.
- [ ] Response lỗi được hiển thị đúng.

### 20.7. Configuration

- [ ] Cấu hình HMIN.
- [ ] Cấu hình HMAX.
- [ ] Cấu hình lịch tưới.
- [ ] Cấu hình thời lượng tưới.
- [ ] Cấu hình NMIN.
- [ ] Cấu hình PMIN.
- [ ] Cấu hình KMIN.
- [ ] Cấu hình nồng độ phân bón.
- [ ] Cấu hình thể tích dung dịch.
- [ ] Cấu hình công suất đèn.
- [ ] Cấu hình lịch đèn.
- [ ] Bật/tắt chế độ tự động.
- [ ] Dữ liệu không hợp lệ bị từ chối ở phía client.

### 20.8. Password

- [ ] Đổi password thành công.
- [ ] Password cũ không còn sử dụng được.
- [ ] Token cũ bị xóa.
- [ ] Có thể đăng nhập lại bằng password mới.
- [ ] Password không xuất hiện trong log.

### 20.9. Sensor Relay

- [ ] Lấy được dữ liệu từ Sensor.
- [ ] Parse đúng Humidity.
- [ ] Parse đúng N/P/K.
- [ ] Chuyển được Humidity tới Irrigation.
- [ ] Chuyển được N/P/K tới Fertilizer.
- [ ] Không chuyển snapshot sai format.
- [ ] Không coi dữ liệu cũ là dữ liệu mới.
- [ ] Chống lặp theo `SAMPLE_ID` và đích. Thử lại khi mất ACK hoặc reconnect mà không làm đích kích hoạt hai lần.
- [ ] Hai vườn lấy mẫu từ Sensor riêng, kể cả khi đổi vườn đang xem.
- [ ] CLI, keepalive và relay không đan xen các frame trong một session.
- [ ] Xử lý được khi Sensor mất kết nối.
- [ ] Xử lý được khi Irrigation hoặc Fertilizer mất kết nối.

---

## 21. Kịch bản demo bắt buộc

Người 2 cần phối hợp với Người 1 và Người 3 để thực hiện kịch bản end-to-end.

### Bước 1: Khởi động Controller

```text
./garden_client
```

Controller đọc App ID và dữ liệu vườn.

### Bước 2: Quét thiết bị

```text
Select: 2

Scanning devices...

1. DEV-S01 | SENSOR     | 192.168.1.10 | 41001
2. DEV-I01 | IRRIGATION | 192.168.1.11 | 41002
3. DEV-F01 | FERTILIZER | 192.168.1.12 | 41003
4. DEV-L01 | LIGHT      | 192.168.1.13 | 41004
```

### Bước 3: Tạo vườn

```text
Select: 1
Create garden: Garden A
```

### Bước 4: Thêm thiết bị

Thêm cả bốn thiết bị vào Garden A.

### Bước 5: Kết nối Sensor

Nhập password và xác thực.

Gửi GET_INFO và hiển thị dữ liệu cảm biến.

### Bước 6: Cấu hình Irrigation

- Đặt HMIN.
- Đặt HMAX.
- Đặt lịch tưới.
- Bật chế độ tự động.

### Bước 7: Cấu hình Fertilizer

- Đặt NMIN.
- Đặt PMIN.
- Đặt KMIN.
- Đặt nồng độ.
- Đặt thể tích.
- Bật chế độ tự động.

### Bước 8: Cấu hình Light

- Đặt công suất.
- Đặt lịch.
- Bật chế độ lịch.

### Bước 9: Chuyển tiếp dữ liệu Sensor

Controller lấy snapshot từ Sensor và chuyển tới Irrigation/Fertilizer.

Kiểm tra các thiết bị nhận được dữ liệu.

### Bước 10: Kiểm tra tự động

Quan sát log và trạng thái thiết bị để chứng minh logic tự động hoạt động.

### Bước 11: Điều khiển thủ công

Thực hiện bật/tắt hoặc manual action.

### Bước 12: Đổi password

Đổi password, đóng session cũ và xác thực lại.

### Bước 13: Kiểm tra lưu trữ

Thoát Controller và chạy lại.

Kiểm tra dữ liệu vườn và thiết bị vẫn còn.

---

## 22. Tiêu chí hoàn thành

Người 2 được xem là hoàn thành khi:

- [ ] Controller khởi động được.
- [ ] App ID được tạo và lưu.
- [ ] UDP Discovery tìm thấy các thiết bị.
- [ ] Hiển thị chính xác thông tin thiết bị.
- [ ] Quản lý được nhiều vườn.
- [ ] Thêm/xóa thiết bị khỏi vườn.
- [ ] Dữ liệu vườn được lưu.
- [ ] TCP Client hoạt động.
- [ ] Authentication hoạt động.
- [ ] Token được quản lý đúng.
- [ ] GET_INFO hoạt động.
- [ ] CONTROL hoạt động.
- [ ] SET_PARAM hoạt động.
- [ ] MANUAL hoạt động.
- [ ] CHANGE_PASSWORD hoạt động.
- [ ] Sensor Relay hoạt động.
- [ ] Xử lý được lỗi kết nối.
- [ ] Tích hợp thành công với Người 1 và Người 3.

---

## 23. Sản phẩm bàn giao

Người 2 cần bàn giao:

1. Source code Controller Client.
2. Module UDP Discovery Client.
3. Module TCP Client.
4. Module Authentication Client.
5. Module Garden Management.
6. Module Device Manager.
7. Module Command Handler.
8. Module Sensor Relay.
9. Module Storage.
10. File cấu hình và dữ liệu vườn mẫu.
11. Hướng dẫn build và run.
12. Hướng dẫn sử dụng CLI.
13. Danh sách test và kết quả.
14. Ảnh chụp terminal chứng minh các chức năng.

**Mục tiêu cuối cùng:** Xây dựng được một Controller cho phép người dùng tìm kiếm thiết bị qua UDP, quản lý thiết bị theo từng vườn, kết nối và xác thực qua TCP, xem thông tin, cấu hình, điều khiển thiết bị và chuyển tiếp dữ liệu cảm biến để hệ thống tự động hoạt động.
