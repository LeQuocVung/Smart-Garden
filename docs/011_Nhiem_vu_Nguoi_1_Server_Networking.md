<<<<<<< HEAD
# NHIỆM VỤ NGƯỜI 1

# Device Server, Networking, Authentication và Protocol

## 1. Mục tiêu

Phụ trách toàn bộ phần lõi mạng phía thiết bị mô phỏng trong dự án **Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động**.

Xây dựng chương trình Device Server bằng C/POSIX Socket trên Linux, có khả năng:

- Nhận kết nối TCP từ Controller.
- Phát hiện và phản hồi yêu cầu tìm kiếm thiết bị thông qua UDP Broadcast.
- Xác thực Controller bằng ID và password.
- Sinh, quản lý và kiểm tra token xác thực.
- Tiếp nhận, phân tích và xử lý các command từ Controller.
- Chuyển command hợp lệ tới module xử lý logic thiết bị của Người 3.
- Quản lý nhiều kết nối và xử lý đồng thời.
- Xử lý lỗi mạng, lỗi giao thức và các trường hợp client ngắt kết nối.

Người 1 **không phụ trách**:

- Thuật toán tưới nước tự động.
- Thuật toán bón phân tự động.
- Thuật toán điều khiển đèn.
- Thuật toán lấy mẫu cảm biến.
- Giao diện và quản lý vườn phía Controller.

Người 1 chịu trách nhiệm bảo đảm giao tiếp giữa Controller và Device Server hoạt động ổn định, thống nhất và an toàn trong phạm vi mô phỏng.

---

## 2. Kiến trúc và trách nhiệm

### 2.1. Vị trí của Device Server

Mỗi thiết bị mô phỏng là một process độc lập, chạy chương trình `device_simulator`.

Ví dụ:

```text
Device Simulator - Sensor
    UDP Discovery: 37020
    TCP Server:    41001

Device Simulator - Irrigation
    UDP Discovery: 37020
    TCP Server:    41002

Device Simulator - Fertilizer
    UDP Discovery: 37020
    TCP Server:    41003

Device Simulator - Light
    UDP Discovery: 37020
    TCP Server:    41004
```

Mỗi process có một Device Server riêng.

Device Server cung cấp hai dịch vụ mạng:

1. UDP Discovery Responder: nhận yêu cầu tìm kiếm thiết bị và trả về thông tin thiết bị.
2. TCP Server: nhận kết nối, xác thực Controller và xử lý command.

### 2.2. Luồng xử lý tổng thể

```text
                    CONTROLLER
                         |
             UDP Broadcast Discovery
                         |
                         v
                 DEVICE DISCOVERY
                         |
                 DEVICE Information
                         |
                         v
                 TCP Connection
                         |
                         v
                  DEVICE SERVER
                         |
                  HELLO + Password
                         |
                         v
                  AUTHENTICATION
                         |
                    Create Token
                         |
                         v
                   TCP SESSION
                         |
                    Receive Frame
                         |
                         v
                    PARSER
                         |
                  Validate Token
                         |
                         v
                 COMMAND DISPATCHER
                         |
                         v
                  DEVICE LOGIC API
                         |
                         v
                 DEVICE LOGIC (NGƯỜI 3)
                         |
                         v
                  RESPONSE TO CLIENT
```

Người 1 phụ trách các thành phần từ Discovery đến Command Dispatcher.

Người 3 cung cấp các hàm xử lý nghiệp vụ được gọi từ Command Dispatcher.

Người 2 xây dựng Controller Client để gửi request và nhận response.

---

## 3. Giao thức mạng chung

Đây là phần quan trọng nhất cần thống nhất giữa ba thành viên.

Người 1 chịu trách nhiệm điều phối và duy trì tài liệu giao thức chung. Các module không được tự ý định nghĩa format request/response riêng.

### 3.1. Các thông số chung

| Thành phần | Giá trị |
|---|---|
| Transport Discovery | UDP |
| Transport Control | TCP |
| UDP Discovery Port | 37020 |
| TCP Sensor Port | 41001 |
| TCP Irrigation Port | 41002 |
| TCP Fertilizer Port | 41003 |
| TCP Light Port | 41004 |
| Protocol Version | 1 |
| Maximum Payload | 4096 bytes |
| TCP Frame Header | 4 bytes |
| Encoding | ASCII |
| Field Separator | `\|` |

Device ID mẫu:

```text
DEV-S01
DEV-I01
DEV-F01
DEV-L01
```

App ID được lưu lại và dùng qua các lần chạy Controller, ví dụ:

```text
APP-123456
```

### 3.2. Quy tắc Protocol Version và Request ID

Cần phân biệt hai khái niệm:

**Protocol Version**

Xác định phiên bản quy tắc giao tiếp giữa hai chương trình.

Trong dự án này, sử dụng:

```text
VERSION = 1
```

**Request ID**

Xác định một request cụ thể do Controller gửi tới Device Server.

Ví dụ:

```text
GET_INFO|2|TOKEN_ABC
SET_PARAM|3|TOKEN_ABC|HMIN|30
CONTROL|4|TOKEN_ABC|POWER|ON
```

Request ID tăng dần trong một TCP session.

Response phải chứa đúng Request ID tương ứng để Controller biết response thuộc request nào.

Trong phiên bản đầu tiên, Controller chỉ gửi một request và chờ response trước khi gửi request tiếp theo. Không hỗ trợ nhiều request đồng thời trên cùng một connection.

### 3.3. TCP framing

TCP là byte stream, không bảo đảm mỗi lần `send()` tương ứng với một lần `recv()`.

Do đó, không được sử dụng trực tiếp `recv()` với giả định sẽ nhận đầy đủ một message.

Dự án sử dụng cơ chế Length-Prefix Framing.

Cấu trúc một frame:

```text
+----------------------+-------------------------+
| Payload Length       | Payload                 |
| 4 bytes              | N bytes                 |
+----------------------+-------------------------+
```

Trong đó:

- Header gồm 4 byte unsigned integer.
- Length được lưu theo Network Byte Order.
- Payload là chuỗi ASCII.
- Payload tối đa 4096 byte. Buffer nhận tối thiểu 4097 byte.

Ví dụ payload:

```text
GET_INFO|2|TOKEN_ABC
```

Nếu payload có độ dài 20 bytes thì frame được gửi như sau:

```text
[4-byte length = 20][20-byte payload]
```

Các hàm cần triển khai:

```c
int send_all(int fd, const void *buf, size_t len,
             const struct timespec *deadline);

int recv_all(int fd, void *buf, size_t len,
             const struct timespec *deadline);

int send_frame(int fd, const char *payload, const struct timespec *deadline);

int recv_frame(int fd, char *buffer, size_t capacity,
               const struct timespec *deadline);
```

Yêu cầu:

- Xử lý trường hợp `send()` chỉ gửi được một phần dữ liệu.
- Xử lý trường hợp `recv()` chỉ nhận được một phần dữ liệu.
- Xử lý `EINTR`.
- Xử lý client đóng kết nối.
- Kiểm tra payload length trước khi cấp phát hoặc đọc payload.
- Từ chối frame có length bằng 0 hoặc vượt quá giới hạn.
- Không đọc vượt quá kích thước buffer.
- Không sử dụng `strlen()` trên buffer nhận dữ liệu nếu chưa bảo đảm có ký tự kết thúc chuỗi `'\0'`.

Quy ước giá trị trả về:

```text
 0  : Thành công
-1  : Lỗi
-2  : Peer đã đóng kết nối
-3  : Hết thời gian chờ (timeout)
```

Nhóm có thể điều chỉnh quy ước nhưng phải thống nhất trong `framing.h`.

### 3.4. UDP Discovery Protocol

Controller gửi UDP Broadcast:

```text
DISCOVER|1|<app_id>
```

Ví dụ:

```text
DISCOVER|1|APP-123456
```

Device Server nhận request và trả lời Unicast về đúng địa chỉ IP và cổng UDP nguồn:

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

Dùng `DeviceType` từ `protocol.h`.

Yêu cầu:

- UDP socket đặt `SO_REUSEADDR` trước khi bind `INADDR_ANY:37020`.
- Cho phép nhận Broadcast.
- Response phải gửi về địa chỉ và cổng nguồn của request.
- IP của thiết bị được Controller lấy từ địa chỉ nguồn của UDP packet.
- Không gửi password hoặc token qua UDP.
- Không thực hiện điều khiển thiết bị qua UDP.
- Kiểm tra format request trước khi phản hồi.

Người 1 cung cấp hàm khởi tạo Discovery để chương trình `device_simulator` có thể gọi.

---

## 4. TCP Server

### 4.1. Khởi tạo server

Sử dụng POSIX Socket API:

```c
socket();
setsockopt();
bind();
listen();
accept();
send();
recv();
shutdown();
close();
```

Trình tự khởi tạo:

```text
1. socket(AF_INET, SOCK_STREAM, 0)
2. setsockopt(SO_REUSEADDR)
3. bind()
4. listen()
5. accept()
6. Xử lý client
```

TCP Server phải:

- Bind đúng TCP port của thiết bị.
- Cho phép tái sử dụng địa chỉ khi restart server.
- Xử lý lỗi socket.
- Không bị dừng khi một client gửi dữ liệu không hợp lệ.
- Quản lý các client connection.
- Đóng socket đúng cách khi client disconnect.

### 4.2. Quản lý nhiều kết nối

Đề xuất sử dụng pthread Thread Pool.

Kiến trúc:

```text
                  MAIN THREAD
                       |
                       v
                     accept()
                       |
                       v
                 CLIENT SOCKET
                       |
                       v
                  TASK QUEUE
                 /     |     \
                /      |      \
               v       v       v
          WORKER 1 WORKER 2 WORKER 3
               \       |       /
                \      |      /
                 PROCESS CLIENT
```

Các thành phần:

- Main thread: nhận kết nối bằng `accept()`.
- Task Queue: lưu các client socket đang chờ xử lý.
- Worker threads: lấy socket từ queue và xử lý connection.
- Mutex: bảo vệ queue.
- Condition Variable: thông báo cho worker khi có công việc mới.

Cấu trúc queue định hướng:

```c
typedef struct {
    int *client_fds;

    int capacity;
    int front;
    int rear;
    int size;

    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} ClientQueue;
```

Cần xác định:

- Số worker cố định, ví dụ 4.
- Số connection tối đa đang chờ trong queue.
- Xử lý khi queue đầy.
- Xử lý khi worker gặp lỗi.
- Cơ chế dừng worker khi server shutdown.

Nếu queue đầy, server có thể trả lỗi phù hợp nếu giao thức cho phép hoặc đóng connection mới nhận được. Không được để socket bị bỏ quên mà không đóng.

**Lưu ý:** Thread Pool là lựa chọn chính cho phiên bản hoàn chỉnh. Có thể dùng thread-per-connection trong giai đoạn thử nghiệm ban đầu, nhưng không cần triển khai đồng thời cả hai mô hình.

Không cần kết hợp thêm `epoll` trong phiên bản đầu tiên.

### 4.3. Vòng đời của một connection

Mỗi worker xử lý một connection theo trình tự:

```text
ACCEPT CONNECTION
       |
       v
WAIT FOR HELLO
       |
       v
AUTHENTICATE
       |
       +------ FAIL ------> AUTH_FAIL -> CLOSE
       |
       v
CREATE SESSION + TOKEN
       |
       v
SEND AUTH_OK
       |
       v
RECEIVE REQUEST
       |
       v
PARSE REQUEST
       |
       v
VALIDATE TOKEN
       |
       v
DISPATCH COMMAND
       |
       v
SEND RESPONSE
       |
       v
WAIT FOR NEXT REQUEST
       |
       v
CLIENT DISCONNECT
       |
       v
REVOKE SESSION
       |
       v
CLOSE SOCKET
```

Quy tắc:

- `HELLO` phải là message đầu tiên sau khi TCP connection được thiết lập.
- Chưa xác thực thì không được gọi command dispatcher.
- Sau khi xác thực, mọi command yêu cầu quyền truy cập đều phải có token.
- Khi client disconnect, phải thu hồi session và token tương ứng.
- Khi connection kết thúc, worker phải giải phóng tài nguyên.

Trong phiên bản đầu tiên, mỗi thiết bị chỉ cho phép một controller session tại một thời điểm. Nếu đã có session hoạt động, connection mới bị từ chối hoặc đóng theo chính sách `DEVICE_BUSY` đã thống nhất.

### 4.4. Timeout phía Server

Giá trị lấy theo mục 3.9 của file `00_Ke_hoach_va_phan_cong.md`.

| Giai đoạn | Giới hạn | Cách thực hiện gợi ý | Khi hết hạn |
|---|---:|---|---|
| Nhận trọn HELLO | `HELLO_TIMEOUT_SEC` = 5 giây | Tính từ lúc `accept()`, gồm thời gian chờ trong queue | Đóng kết nối |
| Chờ request tiếp theo | `SESSION_IDLE_TIMEOUT_SEC` = 60 giây | `poll()` trước `recv_frame()` | Thu hồi token, đóng kết nối |
| Đang nhận hoặc gửi frame | `IO_TIMEOUT_SEC` = 5 giây | Deadline monotonic chung cho header và payload | `recv_frame()`/`send_frame()` trả `-3`, thu hồi session, đóng kết nối |

Lưu ý:

- Queue lưu fd và giờ accept. Đọc từng phần hoặc gặp EINTR giữ nguyên deadline.
- Không gửi thêm response khi đóng kết nối do timeout.
- Ghi log sự kiện timeout, không kèm token.

---

## 5. Authentication và Session Management

### 5.1. Luồng xác thực

Sau khi TCP connection được thiết lập, Controller gửi:

```text
HELLO|1|<app_id>|<password>
```

Ví dụ:

```text
HELLO|1|APP-123456|mypassword
```

Device Server kiểm tra:

1. Message có đúng format không?
2. Protocol Version có được hỗ trợ không?
3. App ID có hợp lệ không?
4. Password có chính xác không?
5. Thiết bị có đang phục vụ session khác không?

Nếu xác thực thành công:

```text
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
```

Ví dụ:

```text
AUTH_OK|1|DEV-S01|A8F3D912|SENSOR|Soil Sensor
```

Nếu password sai:

```text
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Nếu phiên bản protocol không được hỗ trợ:

```text
ERROR|0|UNSUPPORTED_VERSION|Protocol version not supported
```

Nếu thiết bị đang có session khác:

```text
ERROR|0|DEVICE_BUSY|Device already has an active session
```

### 5.2. Sinh token

Token được sinh sau khi password được xác thực thành công.

Yêu cầu:

- Token phải có tính ngẫu nhiên đủ mạnh.
- Không sử dụng `rand()` hoặc `srand()` để sinh token.
- Có thể đọc dữ liệu từ `/dev/urandom`.
- Token nên có độ dài cố định, ví dụ 32 bytes trước khi chuyển thành chuỗi hexadecimal.
- Token gắn với App ID và TCP connection hiện tại.

Ví dụ cấu trúc:

```c
typedef struct {
    int active;

    char app_id[64];
    char token[65];

    int client_fd;

    time_t created_at;
} DeviceSession;
```

Trong đó token 32 bytes biểu diễn bằng hexadecimal sẽ cần 64 ký tự, cộng thêm `'\0'`.

### 5.3. Kiểm tra token

Sau khi xác thực, Controller gửi command có chứa token.

Ví dụ:

```text
GET_INFO|2|A8F3D912
CONTROL|3|A8F3D912|POWER|ON
SET_PARAM|4|A8F3D912|HMIN|30
```

Server phải kiểm tra:

- Session còn hoạt động.
- Token đúng với session hiện tại.
- Connection gửi request chính là connection đã xác thực.
- Request có đúng format.

Không chỉ kiểm tra token mà bỏ qua connection. Token phải gắn với session và socket đã được xác thực.

Nếu token sai hoặc session không hợp lệ:

```text
ERROR|2|UNAUTHORIZED|Invalid or expired token
```

### 5.4. Thu hồi token

Token bị thu hồi trong các trường hợp:

- Client disconnect.
- Server đóng connection.
- Session hết thời gian chờ (mục 4.4).
- Password thay đổi.
- Session bị kết thúc bởi server.
- Server shutdown.

Khi token bị thu hồi, không được tiếp tục sử dụng token cũ để điều khiển thiết bị.

### 5.5. Lưu trữ password

Trong phiên bản mô phỏng:

- Có thể lưu password trong file cấu hình riêng của từng thiết bị.
- Không commit password thật lên Git.
- Hạn chế quyền đọc file cấu hình.
- Không ghi password vào log.
- Không gửi password trong response.

Nếu có thời gian, có thể mở rộng sang lưu password dạng hash có salt.

**Giới hạn bảo mật:** Giao thức hiện tại truyền password qua TCP dưới dạng plaintext. Cách này chỉ phù hợp với mô hình demo trong mạng LAN kiểm soát được. Không nên xem đây là cơ chế xác thực an toàn khi triển khai qua Internet hoặc mạng không tin cậy. Muốn triển khai thực tế cần bổ sung TLS và cơ chế lưu trữ thông tin xác thực phù hợp.

---

## 6. Command Protocol

### 6.1. Cấu trúc request

Sau khi xác thực thành công, Controller có thể gửi các command sau:

```text
COMMAND|<request_id>|<token>|<arguments>
```

Một số command không có arguments bổ sung.

### 6.2. Danh sách command

| Command | Chức năng |
|---|---|
| `GET_INFO` | Lấy thông tin thiết bị |
| `CONTROL` | Bật/tắt thiết bị |
| `SET_PARAM` | Cập nhật tham số |
| `MANUAL` | Điều khiển thủ công |
| `CHANGE_PASSWORD` | Đổi password |

### 6.3. GET_INFO

Request:

```text
GET_INFO|2|TOKEN_ABC
```

Response:

```text
INFO|2|DEV-S01|SENSOR|POWER=ON;SENSOR_DATA_VALID=YES;HUMIDITY=45;N=30;P=20;K=25;SAMPLE_INTERVAL_MIN=5;LAST_UPDATE=1796821200;SAMPLE_ID=abc123.1;SAMPLE_AGE_SEC=2
```

Các ví dụ tiếp theo lược bớt trường. Danh sách INFO đầy đủ theo file 03, mục 14.

Ví dụ với thiết bị tưới:

```text
INFO|3|DEV-I01|IRRIGATION|POWER=ON;HMIN=30;HMAX=70;AUTO_ENABLED=ON
```

Ví dụ với thiết bị bón phân:

```text
INFO|4|DEV-F01|FERTILIZER|POWER=ON;NMIN=20;PMIN=15;KMIN=25;AUTO_ENABLED=ON
```

Ví dụ với thiết bị đèn:

```text
INFO|5|DEV-L01|LIGHT|POWER=ON;POWER_WATT=20;SCHEDULE_ENABLED=ON
```

Yêu cầu:

- Request ID trong response phải khớp với request.
- Thông tin trả về phải phù hợp loại thiết bị.
- Người 1 chịu trách nhiệm đóng gói response.
- Người 3 cung cấp dữ liệu trạng thái thông qua interface logic.

### 6.4. CONTROL

Dùng để bật/tắt thiết bị.

Request:

```text
CONTROL|3|TOKEN_ABC|POWER|ON
```

Hoặc:

```text
CONTROL|4|TOKEN_ABC|POWER|OFF
```

Response thành công:

```text
OK|3|POWER_CHANGED
```

Nếu thiết bị không hỗ trợ command:

```text
ERROR|3|UNSUPPORTED_COMMAND|Power control not supported
```

Người 1 kiểm tra format và quyền truy cập, sau đó gọi hàm xử lý từ Người 3.

### 6.5. SET_PARAM

Dùng để cập nhật tham số cấu hình.

Ví dụ thiết bị tưới:

```text
SET_PARAM|5|TOKEN_ABC|HMIN|30
SET_PARAM|6|TOKEN_ABC|HMAX|70
SET_PARAM|7|TOKEN_ABC|WATER_DURATION_SEC|10
SET_PARAM|8|TOKEN_ABC|AUTO_ENABLED|ON
```

Ví dụ thiết bị bón phân:

```text
SET_PARAM|9|TOKEN_ABC|NMIN|20
SET_PARAM|10|TOKEN_ABC|PMIN|15
SET_PARAM|11|TOKEN_ABC|KMIN|25
SET_PARAM|12|TOKEN_ABC|CONCENTRATION_G_PER_L|2
SET_PARAM|13|TOKEN_ABC|VOLUME_L|1
```

Ví dụ thiết bị đèn:

```text
SET_PARAM|14|TOKEN_ABC|POWER_WATT|20
SET_PARAM|15|TOKEN_ABC|SCHEDULE|06:00-18:00
```

Response:

```text
OK|5|PARAMETER_UPDATED
```

Nếu tham số không hợp lệ:

```text
ERROR|5|INVALID_ARGUMENT|Invalid parameter value
```

Người 1 kiểm tra cấu trúc và kiểu dữ liệu cơ bản. Người 3 kiểm tra các ràng buộc nghiệp vụ.

Ví dụ:

```text
0 <= HMIN < HMAX <= 100
```

Không nên để Người 1 tự triển khai các quy tắc nghiệp vụ của tưới/bón phân/đèn.

### 6.6. Dữ liệu cảm biến chuyển tiếp

Dispatcher parse một `SENSOR_SAMPLE` theo loại đích và gọi `device_logic_apply_snapshot()`. Khi thành công hoặc trùng mẫu hợp lệ, trả `OK|<id>|SAMPLE_ACCEPTED`. Định dạng mẫu theo file 00, mục 3.8.

### 6.7. MANUAL

Dùng để điều khiển thủ công.

Ví dụ:

```text
MANUAL|20|TOKEN_I|PUMP_ON|-
MANUAL|21|TOKEN_I|PUMP_OFF|-
```

Với thiết bị bón phân:

```text
MANUAL|22|TOKEN_F|FERTILIZE|-
```

Với thiết bị đèn:

```text
MANUAL|23|TOKEN_L|LIGHT_ON|-
```

Response:

```text
OK|20|MANUAL_ACTION_COMPLETED
```

Người 1 không tự điều khiển relay, máy bơm hoặc đèn. Người 1 chỉ chuyển yêu cầu tới module logic.

### 6.8. CHANGE_PASSWORD

Request:

```text
CHANGE_PASSWORD|24|TOKEN_ABC|old_password|new_password
```

Quy trình:

1. Kiểm tra request format.
2. Kiểm tra token và session.
3. Kiểm tra password hiện tại.
4. Kiểm tra độ dài password mới.
5. Lưu password mới. Nếu ghi thất bại, trả `INTERNAL_ERROR` và giữ password cùng phiên cũ.
6. Thu hồi token, gửi ACK cuối rồi đóng phiên.

Response thành công:

```text
OK|24|PASSWORD_CHANGED
```

Sau khi đổi password thành công, connection hiện tại phải kết thúc và token cũ bị thu hồi.

Controller cần đăng nhập lại bằng password mới.

Không được gửi password cũ hoặc mới trong response hay log.

### 6.9. Response và mã lỗi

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

Các mã lỗi thống nhất:

| Error Code | Ý nghĩa |
|---|---|
| `BAD_FORMAT` | Sai cấu trúc message |
| `UNKNOWN_COMMAND` | Command không tồn tại |
| `UNAUTHORIZED` | Token không hợp lệ |
| `INVALID_ARGUMENT` | Tham số không hợp lệ |
| `INVALID_STATE` | Trạng thái hiện tại không cho phép thao tác |
| `UNSUPPORTED_COMMAND` | Thiết bị không hỗ trợ command |
| `UNSUPPORTED_VERSION` | Protocol Version không được hỗ trợ |
| `DEVICE_BUSY` | Thiết bị đang có session khác |
| `INTERNAL_ERROR` | Lỗi xử lý nội bộ |

---

## 7. Command Dispatcher

### 7.1. Trách nhiệm

Command Dispatcher là thành phần trung gian giữa Device Server và Device Logic.

Nhiệm vụ:

1. Nhận payload đã được đọc từ TCP frame.
2. Parse thành các trường dữ liệu.
3. Kiểm tra request ID.
4. Kiểm tra token và session.
5. Kiểm tra command có hợp lệ không.
6. Kiểm tra command có phù hợp với loại thiết bị không.
7. Gọi API của Người 3.
8. Đóng gói response.
9. Gửi response về Controller.

Dispatcher không thực hiện thuật toán nghiệp vụ.

### 7.2. Luồng xử lý

```text
TCP FRAME
    |
    v
RECV_FRAME()
    |
    v
PARSE MESSAGE
    |
    v
CHECK REQUEST FORMAT
    |
    v
CHECK REQUEST ID
    |
    v
VALIDATE TOKEN
    |
    v
CHECK DEVICE TYPE
    |
    v
CALL DEVICE LOGIC API
    |
    v
BUILD RESPONSE
    |
    v
SEND_FRAME()
```

### 7.3. Interface với Người 3

Dùng `device_logic.h` theo file 03, mục 3.3. Người 1 truyền `DeviceConfig` lúc khởi tạo, gọi API từ dispatcher và ghép vỏ INFO. Người 3 quản lý trạng thái và mutex nghiệp vụ.

### 7.4. Quy ước kết quả API

Người 3 cần cung cấp quy ước kết quả thống nhất, ví dụ:

```text
 0 : Thành công
-1 : Tham số không hợp lệ
-2 : Thiết bị không hỗ trợ thao tác
-3 : Lỗi nội bộ
-4 : Trạng thái hiện tại không cho phép thao tác (INVALID_STATE)
```

Dispatcher chuyển các kết quả này thành response protocol tương ứng.

Ví dụ:

```text
device_logic_set_param("HMIN", "30")
```

Nếu thành công:

```text
OK|5|PARAMETER_UPDATED
```

Nếu giá trị không hợp lệ:

```text
ERROR|5|INVALID_ARGUMENT|Invalid HMIN
```

---

## 8. Parser và kiểm tra dữ liệu

### 8.1. Parser

Người 1 phụ trách xây dựng parser để chuyển payload thành các trường.

Ví dụ:

```text
SET_PARAM|5|TOKEN_ABC|HMIN|30
```

Sau khi parse:

```text
command   = SET_PARAM
request_id = 5
token     = TOKEN_ABC
parameter = HMIN
value     = 30
```

Giữ các trường rỗng khi tách theo `|` để kiểm tra số trường. Áp dụng giới hạn của `protocol.h`.

### 8.2. Kiểm tra dữ liệu

Các trường phải được kiểm tra trước khi gọi logic:

- Command không được rỗng.
- Request ID phải hợp lệ.
- Token không được rỗng.
- Tên tham số phải nằm trong giới hạn.
- Giá trị tham số phải nằm trong giới hạn buffer.
- Không chấp nhận message thiếu trường.
- Không chấp nhận message có số trường vượt quy định.

Không sử dụng trực tiếp dữ liệu từ client làm chuỗi format của `printf()` hoặc các hàm tương tự.

---

## 9. Đa luồng và đồng bộ dữ liệu

### 9.1. Các thread chính

Trong một `device_simulator`, dự kiến có:

```text
MAIN
 |
 +---- UDP Discovery Thread
 |
 +---- TCP Accept Thread
 |          |
 |          +---- Client Task Queue
 |                    |
 |                    +---- Worker 1
 |                    +---- Worker 2
 |                    +---- Worker 3
 |                    +---- Worker 4
 |
 +---- Device Logic / Scheduler Threads
```

Người 1 chịu trách nhiệm các thread liên quan tới mạng và worker pool.

Người 3 chịu trách nhiệm các thread lấy mẫu cảm biến và scheduler nghiệp vụ.

### 9.2. Đồng bộ

Các dữ liệu cần bảo vệ:

- Client Task Queue.
- Device Session.
- Token và trạng thái authentication.
- Password nếu có thể được cập nhật đồng thời.
- Các trạng thái dùng chung giữa networking và device logic.

Sử dụng:

```c
pthread_mutex_t
pthread_cond_t
```

Không giữ mutex trong lúc thực hiện thao tác socket có thể block lâu.

Ví dụ không nên:

```text
LOCK MUTEX
    recv() chờ dữ liệu từ client
UNLOCK MUTEX
```

Vì một client không gửi dữ liệu có thể khiến các thread khác bị chặn theo.

Thay vào đó, chỉ khóa khi đọc hoặc cập nhật dữ liệu dùng chung.

### 9.3. Phối hợp với module logic

Người 1 không tự quản lý trạng thái nghiệp vụ.

Ví dụ, khi Controller gửi:

```text
CONTROL|3|TOKEN_ABC|POWER|ON
```

Dispatcher gọi:

```c
device_logic_set_power(1);
```

Người 3 chịu trách nhiệm:

- Cập nhật trạng thái thiết bị.
- Đồng bộ với scheduler.
- Ngăn xung đột giữa điều khiển thủ công và tự động.
- Ghi nhận trạng thái thực tế.

---

## 10. Cấu trúc file phụ trách

```text
include/
    protocol.h
    framing.h
    auth.h
    worker_pool.h
    device_server.h

src/
    common/
        framing.c
        parser.c

    device_server/
        device_server.c
        discovery.c
        auth.c
        worker_pool.c
        dispatcher.c
```

### 10.1. `protocol.h`

Định nghĩa:

- Protocol Version.
- Discovery Port.
- Device Type.
- Command Type.
- Response Type.
- Error Code.
- Maximum Payload.
- Các hằng số chung của protocol.

Ví dụ:

```c
#ifndef PROTOCOL_H
#define PROTOCOL_H

#define PROTOCOL_VERSION 1

#define DISCOVERY_PORT 37020

#define MAX_PAYLOAD_SIZE 4096

/* Thời gian (giây), theo mục 3.9 của file 00 */
#define DISCOVERY_TIMEOUT_SEC     3
#define CONNECT_TIMEOUT_SEC       3
#define HELLO_TIMEOUT_SEC         5
#define IO_TIMEOUT_SEC            5
#define SESSION_IDLE_TIMEOUT_SEC 60
#define KEEPALIVE_INTERVAL_SEC   20
#define SENSOR_POLL_INTERVAL_SEC  5
#define SENSOR_FRESH_SEC        660
#define SCHEDULER_TICK_SEC        1
#define MANUAL_OVERRIDE_SEC      60
#define FERTILIZE_DURATION_SEC    5
#define FERTILIZER_COOLDOWN_SEC  60

#define MAX_TOKEN_LENGTH 64
#define MAX_APP_ID_LENGTH 63

#define MAX_DEVICE_ID_LENGTH 31
#define MAX_DEVICE_NAME_LENGTH 63

typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;

typedef enum {
    CMD_GET_INFO,
    CMD_CONTROL,
    CMD_SET_PARAM,
    CMD_MANUAL,
    CMD_CHANGE_PASSWORD
} CommandType;

#endif
```

Các thành viên khác phải sử dụng định nghĩa trong file này thay vì tự tạo enum hoặc hằng số trùng lặp.

### 10.2. `framing.h`

```c
#ifndef FRAMING_H
#define FRAMING_H

#include <stddef.h>
#include <time.h>

int send_all(int fd, const void *buf, size_t len,
             const struct timespec *deadline);

int recv_all(int fd, void *buf, size_t len,
             const struct timespec *deadline);

int send_frame(int fd, const char *payload, const struct timespec *deadline);

int recv_frame(int fd, char *buffer, size_t capacity,
               const struct timespec *deadline);

#endif
```

### 10.3. `auth.h`

```c
#ifndef AUTH_H
#define AUTH_H

#include <stddef.h>

int authenticate_app(
    int client_fd,
    const char *app_id,
    const char *password,
    char *token_out,
    size_t token_capacity
);

int validate_token(
    int client_fd,
    const char *token
);

void revoke_session(int client_fd);

#endif
```

Phiên gắn với đúng `client_fd`. Server kiểm tra và cập nhật phiên dùng chung dưới mutex.

### 10.4. `device_server.h`

```c
#ifndef DEVICE_SERVER_H
#define DEVICE_SERVER_H

int device_server_start(int tcp_port);

void device_server_stop(void);

#endif
```

### 10.5. `worker_pool.h`

```c
#ifndef WORKER_POOL_H
#define WORKER_POOL_H

#include <time.h>

int worker_pool_init(int worker_count, int queue_capacity);

int worker_pool_submit(int client_fd, struct timespec accepted_at);

void worker_pool_shutdown(void);

#endif
```

### 10.6. `discovery.h`

```c
#ifndef DISCOVERY_H
#define DISCOVERY_H

int discovery_server_start(int udp_port);

void discovery_server_stop(void);

#endif
```

---

## 11. API cần bàn giao

Người 1 phải công bố các API để Người 2 và Người 3 có thể tích hợp.

| API | Chức năng |
|---|---|
| `device_server_start()` | Khởi động TCP Server |
| `device_server_stop()` | Dừng TCP Server |
| `discovery_server_start()` | Khởi động UDP Discovery |
| `discovery_server_stop()` | Dừng UDP Discovery |
| `send_all()` | Gửi đủ dữ liệu |
| `recv_all()` | Nhận đủ dữ liệu |
| `send_frame()` | Gửi một TCP frame |
| `recv_frame()` | Nhận một TCP frame |
| `authenticate_app()` | Xác thực Controller |
| `validate_token()` | Kiểm tra token |
| `revoke_session()` | Thu hồi session |
| `dispatch_command()` | Điều phối command |

Các chữ ký trong tài liệu là interface định hướng. Nếu thay đổi, cần cập nhật header và thông báo cho cả nhóm.

---

## 12. Các bước triển khai

Nên triển khai theo thứ tự để dễ kiểm tra và tránh phải debug nhiều thành phần cùng lúc.

### Giai đoạn 1: Làm quen TCP Socket

- Viết TCP Echo Server.
- Viết TCP Echo Client.
- Kiểm tra kết nối giữa hai process.
- Thử gửi và nhận chuỗi.
- Kiểm tra lỗi khi client disconnect.

Kết quả: Hai chương trình có thể giao tiếp qua TCP.

### Giai đoạn 2: Xây dựng TCP Framing

- Viết `send_all()`.
- Viết `recv_all()`.
- Viết `send_frame()`.
- Viết `recv_frame()`.
- Kiểm tra frame có payload lớn.
- Kiểm tra frame bị chia nhỏ thành nhiều lần gửi.

Kết quả: Có thể gửi và nhận message hoàn chỉnh qua TCP.

### Giai đoạn 3: Xây dựng UDP Discovery

- Tạo UDP socket.
- Bind cổng 37020.
- Nhận `DISCOVER`.
- Parse request.
- Gửi `DEVICE` response.
- Kiểm tra Broadcast và Unicast.

Kết quả: Controller có thể tìm thấy thiết bị.

### Giai đoạn 4: Xây dựng TCP Server hoàn chỉnh

- Khởi tạo TCP Server.
- Viết accept loop.
- Xử lý client connection.
- Xử lý nhiều client.
- Thêm Thread Pool.
- Kiểm tra queue và mutex.

Kết quả: Server nhận và quản lý được nhiều connection.

### Giai đoạn 5: Authentication

- Parse `HELLO`.
- Kiểm tra Protocol Version.
- Kiểm tra App ID và password.
- Sinh token.
- Tạo session.
- Trả `AUTH_OK` hoặc `AUTH_FAIL`.

Kết quả: Controller phải xác thực trước khi gửi command.

### Giai đoạn 6: Command Dispatcher

- Parse command.
- Kiểm tra request ID.
- Kiểm tra token.
- Kiểm tra command.
- Kiểm tra device type.
- Gọi interface của Người 3.
- Trả response.

Kết quả: Controller có thể gửi command tới logic thiết bị.

### Giai đoạn 7: Đổi password

- Xây dựng `CHANGE_PASSWORD`.
- Kiểm tra password cũ.
- Kiểm tra password mới.
- Cập nhật cấu hình.
- Thu hồi session cũ.
- Yêu cầu Controller đăng nhập lại.

Kết quả: Password cũ không còn sử dụng được sau khi đổi.

### Giai đoạn 8: Kiểm thử và tích hợp

- Kiểm tra nhiều client.
- Kiểm tra frame lỗi.
- Kiểm tra password sai.
- Kiểm tra token sai.
- Kiểm tra disconnect.
- Kiểm tra command không phù hợp device type.
- Tích hợp với module logic của Người 3.
- Tích hợp với Controller của Người 2.

---

## 13. Test bắt buộc

### 13.1. TCP Socket

- [ ] Client kết nối được TCP Server.
- [ ] Server nhận được dữ liệu từ client.
- [ ] Client nhận được response từ server.
- [ ] Client disconnect không làm server crash.
- [ ] Server có thể phục vụ connection tiếp theo sau khi client trước đóng.

### 13.2. TCP Framing

- [ ] Một frame gửi thành nhiều lần `send()` vẫn được nhận đầy đủ.
- [ ] Một frame được nhận qua nhiều lần `recv()` vẫn được ghép đúng.
- [ ] Nhiều frame gửi liên tiếp được xử lý đúng thứ tự.
- [ ] Payload length bằng 0 bị từ chối.
- [ ] Payload length vượt 4096 bytes bị từ chối.
- [ ] Payload không vừa buffer bị từ chối an toàn.
- [ ] Server xử lý đúng khi client đóng kết nối giữa frame.
- [ ] Client dừng giữa frame quá 5 giây thì bị đóng kết nối.
- [ ] Kết nối không gửi HELLO trong 5 giây bị đóng.
- [ ] Session không có request trong 60 giây bị thu hồi, Client khác kết nối được.

### 13.3. UDP Discovery

- [ ] UDP socket bind đúng cổng 37020.
- [ ] Nhận được UDP Broadcast từ Controller.
- [ ] Parse được `DISCOVER`.
- [ ] Trả response đúng địa chỉ IP và cổng nguồn.
- [ ] Response có Device ID, Device Type, TCP Port và Device Name.
- [ ] Không gửi password/token qua UDP.

### 13.4. Authentication

- [ ] Password đúng được cấp token.
- [ ] Password sai không được cấp token.
- [ ] HELLO sai format bị từ chối.
- [ ] Protocol Version không hỗ trợ bị từ chối.
- [ ] Connection chưa xác thực không thể gửi command.
- [ ] Token sai không thể điều khiển thiết bị.
- [ ] Token của connection khác không thể sử dụng.
- [ ] Client disconnect thì token bị thu hồi.
- [ ] Thiết bị từ chối session thứ hai khi đang bận.

### 13.5. Command Dispatcher

- [ ] `GET_INFO` trả thông tin đúng loại thiết bị.
- [ ] `CONTROL` gọi đúng API logic.
- [ ] `SET_PARAM` gọi đúng API logic.
- [ ] `MANUAL` gọi đúng API logic.
- [ ] `CHANGE_PASSWORD` hoạt động đúng.
- [ ] Command không tồn tại trả `UNKNOWN_COMMAND`.
- [ ] Command không được thiết bị hỗ trợ trả `UNSUPPORTED_COMMAND`.
- [ ] Request thiếu trường trả `BAD_FORMAT`.
- [ ] Request ID trong response khớp request ID trong request.

### 13.6. Đa luồng

- [ ] Nhiều client kết nối và ngắt kết nối liên tục không gây crash.
- [ ] Worker Pool không deadlock.
- [ ] Queue đầy được xử lý an toàn.
- [ ] Không xảy ra race condition khi truy cập session.
- [ ] Server shutdown không để worker thread chạy treo.
- [ ] Không đóng cùng một client socket từ nhiều nơi mà không có quy ước ownership rõ ràng.

---

## 14. Quy tắc xử lý lỗi

Server phải có khả năng phục hồi trước các lỗi thông thường.

| Tình huống | Xử lý |
|---|---|
| `socket()` thất bại | Báo lỗi và dừng khởi tạo |
| `bind()` thất bại | Báo cổng đang được sử dụng hoặc lỗi hệ thống |
| `listen()` thất bại | Đóng socket và dừng khởi tạo |
| `accept()` bị `EINTR` | Thử lại |
| Client disconnect | Thu hồi session và đóng socket |
| Hết thời gian chờ | Thu hồi session nếu có và đóng socket (mục 4.4) |
| Frame sai định dạng | Trả lỗi nếu có thể, sau đó xử lý theo chính sách protocol |
| Payload vượt giới hạn | Từ chối frame và đóng connection |
| Token không hợp lệ | Trả `UNAUTHORIZED` |
| Queue đầy | Từ chối connection mới an toàn |
| Worker gặp lỗi | Giải phóng tài nguyên connection |
| Server shutdown | Dừng accept, đánh thức worker, thu hồi session và giải phóng tài nguyên |

Không để một client gửi dữ liệu lỗi làm dừng toàn bộ Device Server.

---

## 15. Logging

Người 1 phụ trách tích hợp cơ chế log phía networking.

Các sự kiện nên ghi nhận:

- Server khởi động.
- Server dừng.
- Client kết nối.
- Client disconnect.
- Authentication thành công.
- Authentication thất bại.
- Token bị thu hồi.
- Command được nhận.
- Command thành công.
- Command thất bại.
- Lỗi socket.
- Lỗi protocol.

Ví dụ:

```text
[2026-12-08 10:00:00] [DEV-S01] SERVER_STARTED port=41001

[2026-12-08 10:00:10] [DEV-S01] CLIENT_CONNECTED ip=192.168.1.10

[2026-12-08 10:00:11] [DEV-S01] AUTH_SUCCESS app_id=APP-123456

[2026-12-08 10:00:15] [DEV-S01] COMMAND command=GET_INFO request_id=2 result=SUCCESS

[2026-12-08 10:00:20] [DEV-S01] CLIENT_DISCONNECTED app_id=APP-123456
```

Không ghi:

- Password.
- Token.
- Nội dung chứa thông tin xác thực.
- Dữ liệu nhạy cảm không cần thiết.

Nếu nhiều thread cùng ghi log vào một file, cần có mutex hoặc cơ chế logger an toàn đa luồng.

---

## 16. Phối hợp với các thành viên

### 16.1. Với Người 2 - Controller Client

Người 1 cần cung cấp:

- `protocol.h`.
- Tài liệu protocol.
- TCP port của từng thiết bị.
- UDP Discovery format.
- TCP framing format.
- Authentication format.
- Token format.
- Danh sách command và response.
- Error code.
- Hướng dẫn build và chạy server.

Người 2 cần bảo đảm:

- Gửi đúng `DISCOVER`.
- Parse đúng `DEVICE`.
- Kết nối đúng TCP port.
- Gửi `HELLO` trước command.
- Lưu token sau `AUTH_OK`.
- Gửi token trong các command tiếp theo.
- Duy trì request ID.
- Xử lý đúng response và error code.

### 16.2. Với Người 3 - Device Logic

Người 1 cần thống nhất:

- Header `device_logic.h`.
- Các hàm xử lý nghiệp vụ.
- Quy ước mã trả về.
- Cách lấy thông tin thiết bị.
- Cách cập nhật tham số.
- Cách bật/tắt thiết bị.
- Cách điều khiển thủ công.
- Cách tiếp nhận dữ liệu cảm biến chuyển tiếp.

Người 3 cần bảo đảm các API có thể được gọi an toàn từ worker thread.

Nếu API truy cập dữ liệu dùng chung, Người 3 chịu trách nhiệm đồng bộ trạng thái nội bộ của module logic.

### 16.3. Các file phải thống nhất trước khi code song song

| File | Người phụ trách chính | Người cần phối hợp |
|---|---|---|
| `protocol.h` | Người 1 | Người 2, Người 3 |
| `framing.h` | Người 1 | Người 2 |
| `auth.h` | Người 1 | Người 2 |
| `device_server.h` | Người 1 | Người 3 |
| `device_logic.h` | Người 3 | Người 1 |
| `tcp_client.h` | Người 2 | Người 1 |
| `README.md` | Cả nhóm | Cả nhóm |

Không nên đợi đến khi hoàn thành toàn bộ code mới tích hợp. Cần thống nhất header và API trước, sau đó tích hợp từng giai đoạn.

---

## 17. Tiêu chí hoàn thành

Người 1 được xem là hoàn thành khi đáp ứng các điều kiện:

- [ ] TCP Server khởi động và lắng nghe đúng port.
- [ ] UDP Discovery hoạt động.
- [ ] Controller tìm thấy được thiết bị.
- [ ] TCP framing hoạt động đúng.
- [ ] Server xử lý được nhiều connection.
- [ ] Thread Pool hoạt động ổn định.
- [ ] Authentication hoạt động.
- [ ] Token được sinh và kiểm tra đúng.
- [ ] Token bị thu hồi khi disconnect.
- [ ] Command Dispatcher hoạt động.
- [ ] Các command được chuyển đúng tới module logic.
- [ ] Đổi password hoạt động.
- [ ] Error handling đầy đủ.
- [ ] Logging hoạt động.
- [ ] Server shutdown an toàn.
- [ ] Tích hợp thành công với Controller của Người 2.
- [ ] Tích hợp thành công với Device Logic của Người 3.

## 18. Sản phẩm bàn giao

Người 1 cần bàn giao:

1. Source code module Device Server.
2. Source code UDP Discovery Responder.
3. Source code TCP Framing.
4. Source code Parser.
5. Source code Authentication và Session Management.
6. Source code Thread Pool.
7. Source code Command Dispatcher.
8. `protocol.h` và các header liên quan.
9. Tài liệu protocol cuối cùng.
10. Hướng dẫn build và run.
11. Log kiểm thử.
12. Ảnh chụp terminal chứng minh các test.
13. Một thiết bị mẫu chạy được end-to-end với Controller.

---

## 19. Những phần không nên làm sớm

Để tránh làm dự án phức tạp vượt quá yêu cầu, Người 1 không nên ưu tiên các phần sau:

- TLS/SSL hoàn chỉnh.
- Hệ thống quản lý nhiều tài khoản phức tạp.
- Nhiều Controller cùng điều khiển một thiết bị.
- Token refresh.
- Hệ thống phân quyền nhiều cấp.
- Database cho authentication.
- `epoll` kết hợp Thread Pool.
- Giao thức nhị phân phức tạp.
- Mã hóa riêng cho từng command.

Các phần trên chỉ nên cân nhắc nếu những chức năng cốt lõi đã hoàn thành.

=======
# NHIỆM VỤ NGƯỜI 1

# Device Server, Networking, Authentication và Protocol

## 1. Mục tiêu

Phụ trách toàn bộ phần lõi mạng phía thiết bị mô phỏng trong dự án **Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động**.

Xây dựng chương trình Device Server bằng C/POSIX Socket trên Linux, có khả năng:

- Nhận kết nối TCP từ Controller.
- Phát hiện và phản hồi yêu cầu tìm kiếm thiết bị thông qua UDP Broadcast.
- Xác thực Controller bằng ID và password.
- Sinh, quản lý và kiểm tra token xác thực.
- Tiếp nhận, phân tích và xử lý các command từ Controller.
- Chuyển command hợp lệ tới module xử lý logic thiết bị của Người 3.
- Quản lý nhiều kết nối và xử lý đồng thời.
- Xử lý lỗi mạng, lỗi giao thức và các trường hợp client ngắt kết nối.

Người 1 **không phụ trách**:

- Thuật toán tưới nước tự động.
- Thuật toán bón phân tự động.
- Thuật toán điều khiển đèn.
- Thuật toán lấy mẫu cảm biến.
- Giao diện và quản lý vườn phía Controller.

Người 1 chịu trách nhiệm bảo đảm giao tiếp giữa Controller và Device Server hoạt động ổn định, thống nhất và an toàn trong phạm vi mô phỏng.

---

## 2. Kiến trúc và trách nhiệm

### 2.1. Vị trí của Device Server

Mỗi thiết bị mô phỏng là một process độc lập, chạy chương trình `device_simulator`.

Ví dụ:

```text
Device Simulator - Sensor
    UDP Discovery: 37020
    TCP Server:    41001

Device Simulator - Irrigation
    UDP Discovery: 37020
    TCP Server:    41002

Device Simulator - Fertilizer
    UDP Discovery: 37020
    TCP Server:    41003

Device Simulator - Light
    UDP Discovery: 37020
    TCP Server:    41004
```

Mỗi process có một Device Server riêng.

Device Server cung cấp hai dịch vụ mạng:

1. UDP Discovery Responder: nhận yêu cầu tìm kiếm thiết bị và trả về thông tin thiết bị.
2. TCP Server: nhận kết nối, xác thực Controller và xử lý command.

### 2.2. Luồng xử lý tổng thể

```text
                    CONTROLLER
                         |
             UDP Broadcast Discovery
                         |
                         v
                 DEVICE DISCOVERY
                         |
                 DEVICE Information
                         |
                         v
                 TCP Connection
                         |
                         v
                  DEVICE SERVER
                         |
                  HELLO + Password
                         |
                         v
                  AUTHENTICATION
                         |
                    Create Token
                         |
                         v
                   TCP SESSION
                         |
                    Receive Frame
                         |
                         v
                    PARSER
                         |
                  Validate Token
                         |
                         v
                 COMMAND DISPATCHER
                         |
                         v
                  DEVICE LOGIC API
                         |
                         v
                 DEVICE LOGIC (NGƯỜI 3)
                         |
                         v
                  RESPONSE TO CLIENT
```

Người 1 phụ trách các thành phần từ Discovery đến Command Dispatcher.

Người 3 cung cấp các hàm xử lý nghiệp vụ được gọi từ Command Dispatcher.

Người 2 xây dựng Controller Client để gửi request và nhận response.

---

## 3. Giao thức mạng chung

Đây là phần quan trọng nhất cần thống nhất giữa ba thành viên.

Người 1 chịu trách nhiệm điều phối và duy trì tài liệu giao thức chung. Các module không được tự ý định nghĩa format request/response riêng.

### 3.1. Các thông số chung

| Thành phần | Giá trị |
|---|---|
| Transport Discovery | UDP |
| Transport Control | TCP |
| UDP Discovery Port | 37020 |
| TCP Sensor Port | 41001 |
| TCP Irrigation Port | 41002 |
| TCP Fertilizer Port | 41003 |
| TCP Light Port | 41004 |
| Protocol Version | 1 |
| Maximum Payload | 4096 bytes |
| TCP Frame Header | 4 bytes |
| Encoding | ASCII |
| Field Separator | `\|` |

Device ID mẫu:

```text
DEV-S01
DEV-I01
DEV-F01
DEV-L01
```

App ID là ID duy nhất của một lần chạy Controller, ví dụ:

```text
APP-123456
```

### 3.2. Quy tắc Protocol Version và Request ID

Cần phân biệt hai khái niệm:

**Protocol Version**

Xác định phiên bản quy tắc giao tiếp giữa hai chương trình.

Trong dự án này, sử dụng:

```text
VERSION = 1
```

**Request ID**

Xác định một request cụ thể do Controller gửi tới Device Server.

Ví dụ:

```text
GET_INFO|2|TOKEN_ABC
SET_PARAM|3|TOKEN_ABC|HMIN|30
CONTROL|4|TOKEN_ABC|POWER|ON
```

Request ID tăng dần trong một TCP session.

Response phải chứa đúng Request ID tương ứng để Controller biết response thuộc request nào.

Trong phiên bản đầu tiên, Controller chỉ gửi một request và chờ response trước khi gửi request tiếp theo. Không hỗ trợ nhiều request đồng thời trên cùng một connection.

### 3.3. TCP framing

TCP là byte stream, không bảo đảm mỗi lần `send()` tương ứng với một lần `recv()`.

Do đó, không được sử dụng trực tiếp `recv()` với giả định sẽ nhận đầy đủ một message.

Dự án sử dụng cơ chế Length-Prefix Framing.

Cấu trúc một frame:

```text
+----------------------+-------------------------+
| Payload Length       | Payload                 |
| 4 bytes              | N bytes                 |
+----------------------+-------------------------+
```

Trong đó:

- Header gồm 4 byte unsigned integer.
- Length được lưu theo Network Byte Order.
- Payload là chuỗi ASCII.
- Payload tối đa 4096 bytes.

Ví dụ payload:

```text
GET_INFO|2|TOKEN_ABC
```

Nếu payload có độ dài 20 bytes thì frame được gửi như sau:

```text
[4-byte length = 20][20-byte payload]
```

Các hàm cần triển khai:

```c
int send_all(int fd, const void *buf, size_t len);

int recv_all(int fd, void *buf, size_t len);

int send_frame(int fd, const char *payload);

int recv_frame(int fd, char *buffer, size_t capacity);
```

Yêu cầu:

- Xử lý trường hợp `send()` chỉ gửi được một phần dữ liệu.
- Xử lý trường hợp `recv()` chỉ nhận được một phần dữ liệu.
- Xử lý `EINTR`.
- Xử lý client đóng kết nối.
- Kiểm tra payload length trước khi cấp phát hoặc đọc payload.
- Từ chối frame có length bằng 0 hoặc vượt quá giới hạn.
- Không đọc vượt quá kích thước buffer.
- Không sử dụng `strlen()` trên buffer nhận dữ liệu nếu chưa bảo đảm có ký tự kết thúc chuỗi `'\0'`.

Quy ước giá trị trả về:

```text
 0  : Thành công
-1  : Lỗi
-2  : Peer đã đóng kết nối
-3  : Hết thời gian chờ (timeout)
```

Nhóm có thể điều chỉnh quy ước nhưng phải thống nhất trong `framing.h`.

### 3.4. UDP Discovery Protocol

Controller gửi UDP Broadcast:

```text
DISCOVER|1|<app_id>
```

Ví dụ:

```text
DISCOVER|1|APP-123456
```

Device Server nhận request và trả lời Unicast về đúng địa chỉ IP và cổng UDP nguồn:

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

Các loại thiết bị:

```c
typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;
```

Yêu cầu:

- UDP socket bind cổng 37020.
- Cho phép nhận Broadcast.
- Response phải gửi về địa chỉ và cổng nguồn của request.
- IP của thiết bị được Controller lấy từ địa chỉ nguồn của UDP packet.
- Không gửi password hoặc token qua UDP.
- Không thực hiện điều khiển thiết bị qua UDP.
- Kiểm tra format request trước khi phản hồi.

Người 1 cung cấp hàm khởi tạo Discovery để chương trình `device_simulator` có thể gọi.

---

## 4. TCP Server

### 4.1. Khởi tạo server

Sử dụng POSIX Socket API:

```c
socket();
setsockopt();
bind();
listen();
accept();
send();
recv();
shutdown();
close();
```

Trình tự khởi tạo:

```text
1. socket(AF_INET, SOCK_STREAM, 0)
2. setsockopt(SO_REUSEADDR)
3. bind()
4. listen()
5. accept()
6. Xử lý client
```

TCP Server phải:

- Bind đúng TCP port của thiết bị.
- Cho phép tái sử dụng địa chỉ khi restart server.
- Xử lý lỗi socket.
- Không bị dừng khi một client gửi dữ liệu không hợp lệ.
- Quản lý các client connection.
- Đóng socket đúng cách khi client disconnect.

### 4.2. Quản lý nhiều kết nối

Đề xuất sử dụng pthread Thread Pool.

Kiến trúc:

```text
                  MAIN THREAD
                       |
                       v
                     accept()
                       |
                       v
                 CLIENT SOCKET
                       |
                       v
                  TASK QUEUE
                 /     |     \
                /      |      \
               v       v       v
          WORKER 1 WORKER 2 WORKER 3
               \       |       /
                \      |      /
                 PROCESS CLIENT
```

Các thành phần:

- Main thread: nhận kết nối bằng `accept()`.
- Task Queue: lưu các client socket đang chờ xử lý.
- Worker threads: lấy socket từ queue và xử lý connection.
- Mutex: bảo vệ queue.
- Condition Variable: thông báo cho worker khi có công việc mới.

Cấu trúc queue định hướng:

```c
typedef struct {
    int *client_fds;

    int capacity;
    int front;
    int rear;
    int size;

    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} ClientQueue;
```

Cần xác định:

- Số worker cố định, ví dụ 4.
- Số connection tối đa đang chờ trong queue.
- Xử lý khi queue đầy.
- Xử lý khi worker gặp lỗi.
- Cơ chế dừng worker khi server shutdown.

Nếu queue đầy, server có thể trả lỗi phù hợp nếu giao thức cho phép hoặc đóng connection mới nhận được. Không được để socket bị bỏ quên mà không đóng.

**Lưu ý:** Thread Pool là lựa chọn chính cho phiên bản hoàn chỉnh. Có thể dùng thread-per-connection trong giai đoạn thử nghiệm ban đầu, nhưng không cần triển khai đồng thời cả hai mô hình.

Không cần kết hợp thêm `epoll` trong phiên bản đầu tiên.

### 4.3. Vòng đời của một connection

Mỗi worker xử lý một connection theo trình tự:

```text
ACCEPT CONNECTION
       |
       v
WAIT FOR HELLO
       |
       v
AUTHENTICATE
       |
       +------ FAIL ------> AUTH_FAIL -> CLOSE
       |
       v
CREATE SESSION + TOKEN
       |
       v
SEND AUTH_OK
       |
       v
RECEIVE REQUEST
       |
       v
PARSE REQUEST
       |
       v
VALIDATE TOKEN
       |
       v
DISPATCH COMMAND
       |
       v
SEND RESPONSE
       |
       v
WAIT FOR NEXT REQUEST
       |
       v
CLIENT DISCONNECT
       |
       v
REVOKE SESSION
       |
       v
CLOSE SOCKET
```

Quy tắc:

- `HELLO` phải là message đầu tiên sau khi TCP connection được thiết lập.
- Chưa xác thực thì không được gọi command dispatcher.
- Sau khi xác thực, mọi command yêu cầu quyền truy cập đều phải có token.
- Khi client disconnect, phải thu hồi session và token tương ứng.
- Khi connection kết thúc, worker phải giải phóng tài nguyên.

Trong phiên bản đầu tiên, mỗi thiết bị chỉ cho phép một controller session tại một thời điểm. Nếu đã có session hoạt động, connection mới bị từ chối hoặc đóng theo chính sách `DEVICE_BUSY` đã thống nhất.

### 4.4. Timeout phía Server

Giá trị lấy theo mục 3.9 của file `00_Ke_hoach_va_phan_cong.md`.

| Giai đoạn | Giới hạn | Cách thực hiện gợi ý | Khi hết hạn |
|---|---:|---|---|
| Chờ HELLO | `HELLO_TIMEOUT_SEC` = 5 giây | `poll()` trước `recv_frame()` | Đóng kết nối |
| Chờ request tiếp theo | `SESSION_IDLE_TIMEOUT_SEC` = 60 giây | `poll()` trước `recv_frame()` | Thu hồi token, đóng kết nối |
| Đang nhận hoặc gửi frame | `IO_TIMEOUT_SEC` = 5 giây | `SO_RCVTIMEO`, `SO_SNDTIMEO` | `recv_frame()`/`send_frame()` trả `-3`, thu hồi session, đóng kết nối |

Lưu ý:

- `recv()` hết hạn với `SO_RCVTIMEO` trả `EAGAIN`/`EWOULDBLOCK`; framing chuyển thành `-3`, không thử lại như `EINTR`.
- Không gửi thêm response khi đóng kết nối do timeout.
- Ghi log sự kiện timeout, không kèm token.

---

## 5. Authentication và Session Management

### 5.1. Luồng xác thực

Sau khi TCP connection được thiết lập, Controller gửi:

```text
HELLO|1|<app_id>|<password>
```

Ví dụ:

```text
HELLO|1|APP-123456|mypassword
```

Device Server kiểm tra:

1. Message có đúng format không?
2. Protocol Version có được hỗ trợ không?
3. App ID có hợp lệ không?
4. Password có chính xác không?
5. Thiết bị có đang phục vụ session khác không?

Nếu xác thực thành công:

```text
AUTH_OK|1|<device_id>|<token>|<device_type>|<device_name>
```

Ví dụ:

```text
AUTH_OK|1|DEV-S01|A8F3D912|SENSOR|Soil Sensor
```

Nếu password sai:

```text
AUTH_FAIL|1|INVALID_CREDENTIALS
```

Nếu phiên bản protocol không được hỗ trợ:

```text
ERROR|0|UNSUPPORTED_VERSION|Protocol version not supported
```

Nếu thiết bị đang có session khác:

```text
ERROR|0|DEVICE_BUSY|Device already has an active session
```

### 5.2. Sinh token

Token được sinh sau khi password được xác thực thành công.

Yêu cầu:

- Token phải có tính ngẫu nhiên đủ mạnh.
- Không sử dụng `rand()` hoặc `srand()` để sinh token.
- Có thể đọc dữ liệu từ `/dev/urandom`.
- Token nên có độ dài cố định, ví dụ 32 bytes trước khi chuyển thành chuỗi hexadecimal.
- Token gắn với App ID và TCP connection hiện tại.

Ví dụ cấu trúc:

```c
typedef struct {
    int active;

    char app_id[64];
    char token[65];

    int client_fd;

    time_t created_at;
} DeviceSession;
```

Trong đó token 32 bytes biểu diễn bằng hexadecimal sẽ cần 64 ký tự, cộng thêm `'\0'`.

### 5.3. Kiểm tra token

Sau khi xác thực, Controller gửi command có chứa token.

Ví dụ:

```text
GET_INFO|2|A8F3D912
CONTROL|3|A8F3D912|POWER|ON
SET_PARAM|4|A8F3D912|HMIN|30
```

Server phải kiểm tra:

- Session còn hoạt động.
- Token đúng với session hiện tại.
- Connection gửi request chính là connection đã xác thực.
- Request có đúng format.

Không chỉ kiểm tra token mà bỏ qua connection. Token phải gắn với session và socket đã được xác thực.

Nếu token sai hoặc session không hợp lệ:

```text
ERROR|2|UNAUTHORIZED|Invalid or expired token
```

### 5.4. Thu hồi token

Token bị thu hồi trong các trường hợp:

- Client disconnect.
- Server đóng connection.
- Session hết thời gian chờ (mục 4.4).
- Password thay đổi.
- Session bị kết thúc bởi server.
- Server shutdown.

Khi token bị thu hồi, không được tiếp tục sử dụng token cũ để điều khiển thiết bị.

### 5.5. Lưu trữ password

Trong phiên bản mô phỏng:

- Có thể lưu password trong file cấu hình riêng của từng thiết bị.
- Không commit password thật lên Git.
- Hạn chế quyền đọc file cấu hình.
- Không ghi password vào log.
- Không gửi password trong response.

Nếu có thời gian, có thể mở rộng sang lưu password dạng hash có salt.

**Giới hạn bảo mật:** Giao thức hiện tại truyền password qua TCP dưới dạng plaintext. Cách này chỉ phù hợp với mô hình demo trong mạng LAN kiểm soát được. Không nên xem đây là cơ chế xác thực an toàn khi triển khai qua Internet hoặc mạng không tin cậy. Muốn triển khai thực tế cần bổ sung TLS và cơ chế lưu trữ thông tin xác thực phù hợp.

---

## 6. Command Protocol

### 6.1. Cấu trúc request

Sau khi xác thực thành công, Controller có thể gửi các command sau:

```text
COMMAND|<request_id>|<token>|<arguments>
```

Một số command không có arguments bổ sung.

### 6.2. Danh sách command

| Command | Chức năng |
|---|---|
| `GET_INFO` | Lấy thông tin thiết bị |
| `CONTROL` | Bật/tắt thiết bị |
| `SET_PARAM` | Cập nhật tham số |
| `MANUAL` | Điều khiển thủ công |
| `CHANGE_PASSWORD` | Đổi password |

### 6.3. GET_INFO

Request:

```text
GET_INFO|2|TOKEN_ABC
```

Response:

```text
INFO|2|DEV-S01|SENSOR|HUMIDITY=45;N=30;P=20;K=25;SAMPLE_INTERVAL_MIN=5
```

Ví dụ với thiết bị tưới:

```text
INFO|3|DEV-I01|IRRIGATION|POWER=ON;HMIN=30;HMAX=70;AUTO_ENABLED=ON
```

Ví dụ với thiết bị bón phân:

```text
INFO|4|DEV-F01|FERTILIZER|POWER=ON;NMIN=20;PMIN=15;KMIN=25;AUTO_ENABLED=ON
```

Ví dụ với thiết bị đèn:

```text
INFO|5|DEV-L01|LIGHT|POWER=ON;POWER_WATT=20;SCHEDULE_ENABLED=ON
```

Yêu cầu:

- Request ID trong response phải khớp với request.
- Thông tin trả về phải phù hợp loại thiết bị.
- Người 1 chịu trách nhiệm đóng gói response.
- Người 3 cung cấp dữ liệu trạng thái thông qua interface logic.

### 6.4. CONTROL

Dùng để bật/tắt thiết bị.

Request:

```text
CONTROL|3|TOKEN_ABC|POWER|ON
```

Hoặc:

```text
CONTROL|4|TOKEN_ABC|POWER|OFF
```

Response thành công:

```text
OK|3|POWER_CHANGED
```

Nếu thiết bị không hỗ trợ command:

```text
ERROR|3|UNSUPPORTED_COMMAND|Power control not supported
```

Người 1 kiểm tra format và quyền truy cập, sau đó gọi hàm xử lý từ Người 3.

### 6.5. SET_PARAM

Dùng để cập nhật tham số cấu hình.

Ví dụ thiết bị tưới:

```text
SET_PARAM|5|TOKEN_ABC|HMIN|30
SET_PARAM|6|TOKEN_ABC|HMAX|70
SET_PARAM|7|TOKEN_ABC|WATER_DURATION_SEC|10
SET_PARAM|8|TOKEN_ABC|AUTO_ENABLED|ON
```

Ví dụ thiết bị bón phân:

```text
SET_PARAM|9|TOKEN_ABC|NMIN|20
SET_PARAM|10|TOKEN_ABC|PMIN|15
SET_PARAM|11|TOKEN_ABC|KMIN|25
SET_PARAM|12|TOKEN_ABC|CONCENTRATION_G_PER_L|2
SET_PARAM|13|TOKEN_ABC|VOLUME_L|1
```

Ví dụ thiết bị đèn:

```text
SET_PARAM|14|TOKEN_ABC|POWER_WATT|20
SET_PARAM|15|TOKEN_ABC|SCHEDULE|06:00-18:00
```

Response:

```text
OK|5|PARAMETER_UPDATED
```

Nếu tham số không hợp lệ:

```text
ERROR|5|INVALID_ARGUMENT|Invalid parameter value
```

Người 1 kiểm tra cấu trúc và kiểu dữ liệu cơ bản. Người 3 kiểm tra các ràng buộc nghiệp vụ.

Ví dụ:

```text
0 <= HMIN < HMAX <= 100
```

Không nên để Người 1 tự triển khai các quy tắc nghiệp vụ của tưới/bón phân/đèn.

### 6.6. Dữ liệu cảm biến chuyển tiếp

Trong kiến trúc phiên bản đầu, Controller lấy dữ liệu mới nhất từ Sensor rồi chuyển cho Irrigation và Fertilizer.

Các command nội bộ được sử dụng:

```text
SET_PARAM|16|TOKEN_I|SENSOR_HUMIDITY|45
SET_PARAM|17|TOKEN_F|SENSOR_N|30
SET_PARAM|18|TOKEN_F|SENSOR_P|20
SET_PARAM|19|TOKEN_F|SENSOR_K|25
```

Các key `SENSOR_HUMIDITY`, `SENSOR_N`, `SENSOR_P`, `SENSOR_K` là dữ liệu đầu vào phục vụ logic tự động, không phải tham số cấu hình thông thường của người dùng.

Người 1 cần chuyển các key này đến đúng interface của Người 3.

Người 3 chịu trách nhiệm lưu snapshot và đánh giá điều kiện tự động.

Nếu nhóm muốn phân biệt rõ command nội bộ và command người dùng, có thể bổ sung command riêng ở phiên bản sau. Trong phiên bản đầu, cần thống nhất danh sách key và quy tắc sử dụng giữa ba thành viên.

### 6.7. MANUAL

Dùng để điều khiển thủ công.

Ví dụ:

```text
MANUAL|20|TOKEN_I|PUMP_ON|-
MANUAL|21|TOKEN_I|PUMP_OFF|-
```

Với thiết bị bón phân:

```text
MANUAL|22|TOKEN_F|FERTILIZE|-
```

Với thiết bị đèn:

```text
MANUAL|23|TOKEN_L|LIGHT_ON|-
```

Response:

```text
OK|20|MANUAL_ACTION_COMPLETED
```

Người 1 không tự điều khiển relay, máy bơm hoặc đèn. Người 1 chỉ chuyển yêu cầu tới module logic.

### 6.8. CHANGE_PASSWORD

Request:

```text
CHANGE_PASSWORD|24|TOKEN_ABC|old_password|new_password
```

Quy trình:

1. Kiểm tra request format.
2. Kiểm tra token và session.
3. Kiểm tra password hiện tại.
4. Kiểm tra độ dài password mới.
5. Cập nhật password.
6. Thu hồi session/token cũ.
7. Trả kết quả cho Controller.

Response thành công:

```text
OK|24|PASSWORD_CHANGED
```

Sau khi đổi password thành công, connection hiện tại phải kết thúc và token cũ bị thu hồi.

Controller cần đăng nhập lại bằng password mới.

Không được gửi password cũ hoặc mới trong response hay log.

### 6.9. Response và mã lỗi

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

Các mã lỗi thống nhất:

| Error Code | Ý nghĩa |
|---|---|
| `BAD_FORMAT` | Sai cấu trúc message |
| `UNKNOWN_COMMAND` | Command không tồn tại |
| `UNAUTHORIZED` | Token không hợp lệ |
| `INVALID_ARGUMENT` | Tham số không hợp lệ |
| `UNSUPPORTED_COMMAND` | Thiết bị không hỗ trợ command |
| `UNSUPPORTED_VERSION` | Protocol Version không được hỗ trợ |
| `DEVICE_BUSY` | Thiết bị đang có session khác |
| `INTERNAL_ERROR` | Lỗi xử lý nội bộ |

---

## 7. Command Dispatcher

### 7.1. Trách nhiệm

Command Dispatcher là thành phần trung gian giữa Device Server và Device Logic.

Nhiệm vụ:

1. Nhận payload đã được đọc từ TCP frame.
2. Parse thành các trường dữ liệu.
3. Kiểm tra request ID.
4. Kiểm tra token và session.
5. Kiểm tra command có hợp lệ không.
6. Kiểm tra command có phù hợp với loại thiết bị không.
7. Gọi API của Người 3.
8. Đóng gói response.
9. Gửi response về Controller.

Dispatcher không thực hiện thuật toán nghiệp vụ.

### 7.2. Luồng xử lý

```text
TCP FRAME
    |
    v
RECV_FRAME()
    |
    v
PARSE MESSAGE
    |
    v
CHECK REQUEST FORMAT
    |
    v
CHECK REQUEST ID
    |
    v
VALIDATE TOKEN
    |
    v
CHECK DEVICE TYPE
    |
    v
CALL DEVICE LOGIC API
    |
    v
BUILD RESPONSE
    |
    v
SEND_FRAME()
```

### 7.3. Interface với Người 3

Đề xuất sử dụng `device_logic.h`:

```c
#ifndef DEVICE_LOGIC_H
#define DEVICE_LOGIC_H

#include <stddef.h>

int device_get_info(char *out, size_t capacity);

int device_set_parameter(
    const char *name,
    const char *value
);

int device_set_power(int enabled);

int device_manual_action(
    const char *action,
    const char *args
);

#endif
```

Đây là interface định hướng. Nhóm có thể điều chỉnh chữ ký hoặc chuyển sang struct request/response.

Tuy nhiên, phải thống nhất trước khi hai bên triển khai song song.

### 7.4. Quy ước kết quả API

Người 3 cần cung cấp quy ước kết quả thống nhất, ví dụ:

```text
 0 : Thành công
-1 : Tham số không hợp lệ
-2 : Thiết bị không hỗ trợ thao tác
-3 : Lỗi nội bộ
```

Dispatcher chuyển các kết quả này thành response protocol tương ứng.

Ví dụ:

```text
device_set_parameter("HMIN", "30")
```

Nếu thành công:

```text
OK|5|PARAMETER_UPDATED
```

Nếu giá trị không hợp lệ:

```text
ERROR|5|INVALID_ARGUMENT|Invalid HMIN
```

---

## 8. Parser và kiểm tra dữ liệu

### 8.1. Parser

Người 1 phụ trách xây dựng parser để chuyển payload thành các trường.

Ví dụ:

```text
SET_PARAM|5|TOKEN_ABC|HMIN|30
```

Sau khi parse:

```text
command   = SET_PARAM
request_id = 5
token     = TOKEN_ABC
parameter = HMIN
value     = 30
```

Có thể sử dụng `strtok_r()` hoặc tự viết parser.

Nếu dùng `strtok_r()`, cần lưu ý:

- Không sử dụng lại buffer gốc nếu còn cần dữ liệu.
- Kiểm tra số lượng trường.
- Kiểm tra trường rỗng.
- Kiểm tra giới hạn độ dài.
- Không để dữ liệu vượt kích thước mảng.

### 8.2. Kiểm tra dữ liệu

Các trường phải được kiểm tra trước khi gọi logic:

- Command không được rỗng.
- Request ID phải hợp lệ.
- Token không được rỗng.
- Tên tham số phải nằm trong giới hạn.
- Giá trị tham số phải nằm trong giới hạn buffer.
- Không chấp nhận message thiếu trường.
- Không chấp nhận message có số trường vượt quy định.

Không sử dụng trực tiếp dữ liệu từ client làm chuỗi format của `printf()` hoặc các hàm tương tự.

---

## 9. Đa luồng và đồng bộ dữ liệu

### 9.1. Các thread chính

Trong một `device_simulator`, dự kiến có:

```text
MAIN
 |
 +---- UDP Discovery Thread
 |
 +---- TCP Accept Thread
 |          |
 |          +---- Client Task Queue
 |                    |
 |                    +---- Worker 1
 |                    +---- Worker 2
 |                    +---- Worker 3
 |                    +---- Worker 4
 |
 +---- Device Logic / Scheduler Threads
```

Người 1 chịu trách nhiệm các thread liên quan tới mạng và worker pool.

Người 3 chịu trách nhiệm các thread lấy mẫu cảm biến và scheduler nghiệp vụ.

### 9.2. Đồng bộ

Các dữ liệu cần bảo vệ:

- Client Task Queue.
- Device Session.
- Token và trạng thái authentication.
- Password nếu có thể được cập nhật đồng thời.
- Các trạng thái dùng chung giữa networking và device logic.

Sử dụng:

```c
pthread_mutex_t
pthread_cond_t
```

Không giữ mutex trong lúc thực hiện thao tác socket có thể block lâu.

Ví dụ không nên:

```text
LOCK MUTEX
    recv() chờ dữ liệu từ client
UNLOCK MUTEX
```

Vì một client không gửi dữ liệu có thể khiến các thread khác bị chặn theo.

Thay vào đó, chỉ khóa khi đọc hoặc cập nhật dữ liệu dùng chung.

### 9.3. Phối hợp với module logic

Người 1 không tự quản lý trạng thái nghiệp vụ.

Ví dụ, khi Controller gửi:

```text
CONTROL|3|TOKEN_ABC|POWER|ON
```

Dispatcher gọi:

```c
device_set_power(1);
```

Người 3 chịu trách nhiệm:

- Cập nhật trạng thái thiết bị.
- Đồng bộ với scheduler.
- Ngăn xung đột giữa điều khiển thủ công và tự động.
- Ghi nhận trạng thái thực tế.

---

## 10. Cấu trúc file phụ trách

```text
include/
    protocol.h
    framing.h
    auth.h
    worker_pool.h
    device_server.h

src/
    common/
        framing.c
        parser.c

    device_server/
        device_server.c
        discovery.c
        auth.c
        worker_pool.c
        dispatcher.c
```

### 10.1. `protocol.h`

Định nghĩa:

- Protocol Version.
- Discovery Port.
- Device Type.
- Command Type.
- Response Type.
- Error Code.
- Maximum Payload.
- Các hằng số chung của protocol.

Ví dụ:

```c
#ifndef PROTOCOL_H
#define PROTOCOL_H

#define PROTOCOL_VERSION 1

#define DISCOVERY_PORT 37020

#define MAX_PAYLOAD_SIZE 4096

/* Thời gian (giây), theo mục 3.9 của file 00 */
#define DISCOVERY_TIMEOUT_SEC     3
#define CONNECT_TIMEOUT_SEC       3
#define HELLO_TIMEOUT_SEC         5
#define IO_TIMEOUT_SEC            5
#define SESSION_IDLE_TIMEOUT_SEC 60
#define KEEPALIVE_INTERVAL_SEC   20
#define SENSOR_POLL_INTERVAL_SEC  5
#define SENSOR_FRESH_SEC        660
#define SCHEDULER_TICK_SEC        1
#define MANUAL_OVERRIDE_SEC      60
#define FERTILIZE_DURATION_SEC    5
#define FERTILIZER_COOLDOWN_SEC  60

#define MAX_TOKEN_LENGTH 64
#define MAX_APP_ID_LENGTH 63

#define MAX_DEVICE_ID_LENGTH 31
#define MAX_DEVICE_NAME_LENGTH 63

typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;

typedef enum {
    CMD_GET_INFO,
    CMD_CONTROL,
    CMD_SET_PARAM,
    CMD_MANUAL,
    CMD_CHANGE_PASSWORD
} CommandType;

#endif
```

Các thành viên khác phải sử dụng định nghĩa trong file này thay vì tự tạo enum hoặc hằng số trùng lặp.

### 10.2. `framing.h`

```c
#ifndef FRAMING_H
#define FRAMING_H

#include <stddef.h>

int send_all(int fd, const void *buf, size_t len);

int recv_all(int fd, void *buf, size_t len);

int send_frame(int fd, const char *payload);

int recv_frame(int fd, char *buffer, size_t capacity);

#endif
```

### 10.3. `auth.h`

```c
#ifndef AUTH_H
#define AUTH_H

#include <stddef.h>

int authenticate_app(
    const char *app_id,
    const char *password,
    char *token_out,
    size_t token_capacity
);

int validate_token(
    const char *app_id,
    const char *token
);

void revoke_session(const char *app_id);

#endif
```

Các hàm thực tế có thể cần thêm `client_fd` để gắn token với connection hiện tại.

### 10.4. `device_server.h`

```c
#ifndef DEVICE_SERVER_H
#define DEVICE_SERVER_H

int device_server_start(int tcp_port);

void device_server_stop(void);

#endif
```

### 10.5. `worker_pool.h`

```c
#ifndef WORKER_POOL_H
#define WORKER_POOL_H

int worker_pool_init(int worker_count, int queue_capacity);

int worker_pool_submit(int client_fd);

void worker_pool_shutdown(void);

#endif
```

### 10.6. `discovery.h`

```c
#ifndef DISCOVERY_H
#define DISCOVERY_H

int discovery_server_start(int udp_port);

void discovery_server_stop(void);

#endif
```

---

## 11. API cần bàn giao

Người 1 phải công bố các API để Người 2 và Người 3 có thể tích hợp.

| API | Chức năng |
|---|---|
| `device_server_start()` | Khởi động TCP Server |
| `device_server_stop()` | Dừng TCP Server |
| `discovery_server_start()` | Khởi động UDP Discovery |
| `discovery_server_stop()` | Dừng UDP Discovery |
| `send_all()` | Gửi đủ dữ liệu |
| `recv_all()` | Nhận đủ dữ liệu |
| `send_frame()` | Gửi một TCP frame |
| `recv_frame()` | Nhận một TCP frame |
| `authenticate_app()` | Xác thực Controller |
| `validate_token()` | Kiểm tra token |
| `revoke_session()` | Thu hồi session |
| `dispatch_command()` | Điều phối command |

Các chữ ký trong tài liệu là interface định hướng. Nếu thay đổi, cần cập nhật header và thông báo cho cả nhóm.

---

## 12. Các bước triển khai

Nên triển khai theo thứ tự để dễ kiểm tra và tránh phải debug nhiều thành phần cùng lúc.

### Giai đoạn 1: Làm quen TCP Socket

- Viết TCP Echo Server.
- Viết TCP Echo Client.
- Kiểm tra kết nối giữa hai process.
- Thử gửi và nhận chuỗi.
- Kiểm tra lỗi khi client disconnect.

Kết quả: Hai chương trình có thể giao tiếp qua TCP.

### Giai đoạn 2: Xây dựng TCP Framing

- Viết `send_all()`.
- Viết `recv_all()`.
- Viết `send_frame()`.
- Viết `recv_frame()`.
- Kiểm tra frame có payload lớn.
- Kiểm tra frame bị chia nhỏ thành nhiều lần gửi.

Kết quả: Có thể gửi và nhận message hoàn chỉnh qua TCP.

### Giai đoạn 3: Xây dựng UDP Discovery

- Tạo UDP socket.
- Bind cổng 37020.
- Nhận `DISCOVER`.
- Parse request.
- Gửi `DEVICE` response.
- Kiểm tra Broadcast và Unicast.

Kết quả: Controller có thể tìm thấy thiết bị.

### Giai đoạn 4: Xây dựng TCP Server hoàn chỉnh

- Khởi tạo TCP Server.
- Viết accept loop.
- Xử lý client connection.
- Xử lý nhiều client.
- Thêm Thread Pool.
- Kiểm tra queue và mutex.

Kết quả: Server nhận và quản lý được nhiều connection.

### Giai đoạn 5: Authentication

- Parse `HELLO`.
- Kiểm tra Protocol Version.
- Kiểm tra App ID và password.
- Sinh token.
- Tạo session.
- Trả `AUTH_OK` hoặc `AUTH_FAIL`.

Kết quả: Controller phải xác thực trước khi gửi command.

### Giai đoạn 6: Command Dispatcher

- Parse command.
- Kiểm tra request ID.
- Kiểm tra token.
- Kiểm tra command.
- Kiểm tra device type.
- Gọi interface của Người 3.
- Trả response.

Kết quả: Controller có thể gửi command tới logic thiết bị.

### Giai đoạn 7: Đổi password

- Xây dựng `CHANGE_PASSWORD`.
- Kiểm tra password cũ.
- Kiểm tra password mới.
- Cập nhật cấu hình.
- Thu hồi session cũ.
- Yêu cầu Controller đăng nhập lại.

Kết quả: Password cũ không còn sử dụng được sau khi đổi.

### Giai đoạn 8: Kiểm thử và tích hợp

- Kiểm tra nhiều client.
- Kiểm tra frame lỗi.
- Kiểm tra password sai.
- Kiểm tra token sai.
- Kiểm tra disconnect.
- Kiểm tra command không phù hợp device type.
- Tích hợp với module logic của Người 3.
- Tích hợp với Controller của Người 2.

---

## 13. Test bắt buộc

### 13.1. TCP Socket

- [ ] Client kết nối được TCP Server.
- [ ] Server nhận được dữ liệu từ client.
- [ ] Client nhận được response từ server.
- [ ] Client disconnect không làm server crash.
- [ ] Server có thể phục vụ connection tiếp theo sau khi client trước đóng.

### 13.2. TCP Framing

- [ ] Một frame gửi thành nhiều lần `send()` vẫn được nhận đầy đủ.
- [ ] Một frame được nhận qua nhiều lần `recv()` vẫn được ghép đúng.
- [ ] Nhiều frame gửi liên tiếp được xử lý đúng thứ tự.
- [ ] Payload length bằng 0 bị từ chối.
- [ ] Payload length vượt 4096 bytes bị từ chối.
- [ ] Payload không vừa buffer bị từ chối an toàn.
- [ ] Server xử lý đúng khi client đóng kết nối giữa frame.
- [ ] Client dừng giữa frame quá 5 giây thì bị đóng kết nối.
- [ ] Kết nối không gửi HELLO trong 5 giây bị đóng.
- [ ] Session không có request trong 60 giây bị thu hồi, Client khác kết nối được.

### 13.3. UDP Discovery

- [ ] UDP socket bind đúng cổng 37020.
- [ ] Nhận được UDP Broadcast từ Controller.
- [ ] Parse được `DISCOVER`.
- [ ] Trả response đúng địa chỉ IP và cổng nguồn.
- [ ] Response có Device ID, Device Type, TCP Port và Device Name.
- [ ] Không gửi password/token qua UDP.

### 13.4. Authentication

- [ ] Password đúng được cấp token.
- [ ] Password sai không được cấp token.
- [ ] HELLO sai format bị từ chối.
- [ ] Protocol Version không hỗ trợ bị từ chối.
- [ ] Connection chưa xác thực không thể gửi command.
- [ ] Token sai không thể điều khiển thiết bị.
- [ ] Token của connection khác không thể sử dụng.
- [ ] Client disconnect thì token bị thu hồi.
- [ ] Thiết bị từ chối session thứ hai khi đang bận.

### 13.5. Command Dispatcher

- [ ] `GET_INFO` trả thông tin đúng loại thiết bị.
- [ ] `CONTROL` gọi đúng API logic.
- [ ] `SET_PARAM` gọi đúng API logic.
- [ ] `MANUAL` gọi đúng API logic.
- [ ] `CHANGE_PASSWORD` hoạt động đúng.
- [ ] Command không tồn tại trả `UNKNOWN_COMMAND`.
- [ ] Command không được thiết bị hỗ trợ trả `UNSUPPORTED_COMMAND`.
- [ ] Request thiếu trường trả `BAD_FORMAT`.
- [ ] Request ID trong response khớp request ID trong request.

### 13.6. Đa luồng

- [ ] Nhiều client kết nối và ngắt kết nối liên tục không gây crash.
- [ ] Worker Pool không deadlock.
- [ ] Queue đầy được xử lý an toàn.
- [ ] Không xảy ra race condition khi truy cập session.
- [ ] Server shutdown không để worker thread chạy treo.
- [ ] Không đóng cùng một client socket từ nhiều nơi mà không có quy ước ownership rõ ràng.

---

## 14. Quy tắc xử lý lỗi

Server phải có khả năng phục hồi trước các lỗi thông thường.

| Tình huống | Xử lý |
|---|---|
| `socket()` thất bại | Báo lỗi và dừng khởi tạo |
| `bind()` thất bại | Báo cổng đang được sử dụng hoặc lỗi hệ thống |
| `listen()` thất bại | Đóng socket và dừng khởi tạo |
| `accept()` bị `EINTR` | Thử lại |
| Client disconnect | Thu hồi session và đóng socket |
| Hết thời gian chờ | Thu hồi session nếu có và đóng socket (mục 4.4) |
| Frame sai định dạng | Trả lỗi nếu có thể, sau đó xử lý theo chính sách protocol |
| Payload vượt giới hạn | Từ chối frame và đóng connection |
| Token không hợp lệ | Trả `UNAUTHORIZED` |
| Queue đầy | Từ chối connection mới an toàn |
| Worker gặp lỗi | Giải phóng tài nguyên connection |
| Server shutdown | Dừng accept, đánh thức worker, thu hồi session và giải phóng tài nguyên |

Không để một client gửi dữ liệu lỗi làm dừng toàn bộ Device Server.

---

## 15. Logging

Người 1 phụ trách tích hợp cơ chế log phía networking.

Các sự kiện nên ghi nhận:

- Server khởi động.
- Server dừng.
- Client kết nối.
- Client disconnect.
- Authentication thành công.
- Authentication thất bại.
- Token bị thu hồi.
- Command được nhận.
- Command thành công.
- Command thất bại.
- Lỗi socket.
- Lỗi protocol.

Ví dụ:

```text
[2026-12-08 10:00:00] [DEV-S01] SERVER_STARTED port=41001

[2026-12-08 10:00:10] [DEV-S01] CLIENT_CONNECTED ip=192.168.1.10

[2026-12-08 10:00:11] [DEV-S01] AUTH_SUCCESS app_id=APP-123456

[2026-12-08 10:00:15] [DEV-S01] COMMAND command=GET_INFO request_id=2 result=SUCCESS

[2026-12-08 10:00:20] [DEV-S01] CLIENT_DISCONNECTED app_id=APP-123456
```

Không ghi:

- Password.
- Token.
- Nội dung chứa thông tin xác thực.
- Dữ liệu nhạy cảm không cần thiết.

Nếu nhiều thread cùng ghi log vào một file, cần có mutex hoặc cơ chế logger an toàn đa luồng.

---

## 16. Phối hợp với các thành viên

### 16.1. Với Người 2 - Controller Client

Người 1 cần cung cấp:

- `protocol.h`.
- Tài liệu protocol.
- TCP port của từng thiết bị.
- UDP Discovery format.
- TCP framing format.
- Authentication format.
- Token format.
- Danh sách command và response.
- Error code.
- Hướng dẫn build và chạy server.

Người 2 cần bảo đảm:

- Gửi đúng `DISCOVER`.
- Parse đúng `DEVICE`.
- Kết nối đúng TCP port.
- Gửi `HELLO` trước command.
- Lưu token sau `AUTH_OK`.
- Gửi token trong các command tiếp theo.
- Duy trì request ID.
- Xử lý đúng response và error code.

### 16.2. Với Người 3 - Device Logic

Người 1 cần thống nhất:

- Header `device_logic.h`.
- Các hàm xử lý nghiệp vụ.
- Quy ước mã trả về.
- Cách lấy thông tin thiết bị.
- Cách cập nhật tham số.
- Cách bật/tắt thiết bị.
- Cách điều khiển thủ công.
- Cách tiếp nhận dữ liệu cảm biến chuyển tiếp.

Người 3 cần bảo đảm các API có thể được gọi an toàn từ worker thread.

Nếu API truy cập dữ liệu dùng chung, Người 3 chịu trách nhiệm đồng bộ trạng thái nội bộ của module logic.

### 16.3. Các file phải thống nhất trước khi code song song

| File | Người phụ trách chính | Người cần phối hợp |
|---|---|---|
| `protocol.h` | Người 1 | Người 2, Người 3 |
| `framing.h` | Người 1 | Người 2 |
| `auth.h` | Người 1 | Người 2 |
| `device_server.h` | Người 1 | Người 3 |
| `device_logic.h` | Người 3 | Người 1 |
| `client.h` | Người 2 | Người 1 |
| `README.md` | Cả nhóm | Cả nhóm |

Không nên đợi đến khi hoàn thành toàn bộ code mới tích hợp. Cần thống nhất header và API trước, sau đó tích hợp từng giai đoạn.

---

## 17. Tiêu chí hoàn thành

Người 1 được xem là hoàn thành khi đáp ứng các điều kiện:

- [ ] TCP Server khởi động và lắng nghe đúng port.
- [ ] UDP Discovery hoạt động.
- [ ] Controller tìm thấy được thiết bị.
- [ ] TCP framing hoạt động đúng.
- [ ] Server xử lý được nhiều connection.
- [ ] Thread Pool hoạt động ổn định.
- [ ] Authentication hoạt động.
- [ ] Token được sinh và kiểm tra đúng.
- [ ] Token bị thu hồi khi disconnect.
- [ ] Command Dispatcher hoạt động.
- [ ] Các command được chuyển đúng tới module logic.
- [ ] Đổi password hoạt động.
- [ ] Error handling đầy đủ.
- [ ] Logging hoạt động.
- [ ] Server shutdown an toàn.
- [ ] Tích hợp thành công với Controller của Người 2.
- [ ] Tích hợp thành công với Device Logic của Người 3.

## 18. Sản phẩm bàn giao

Người 1 cần bàn giao:

1. Source code module Device Server.
2. Source code UDP Discovery Responder.
3. Source code TCP Framing.
4. Source code Parser.
5. Source code Authentication và Session Management.
6. Source code Thread Pool.
7. Source code Command Dispatcher.
8. `protocol.h` và các header liên quan.
9. Tài liệu protocol cuối cùng.
10. Hướng dẫn build và run.
11. Log kiểm thử.
12. Ảnh chụp terminal chứng minh các test.
13. Một thiết bị mẫu chạy được end-to-end với Controller.

---

## 19. Những phần không nên làm sớm

Để tránh làm dự án phức tạp vượt quá yêu cầu, Người 1 không nên ưu tiên các phần sau:

- TLS/SSL hoàn chỉnh.
- Hệ thống quản lý nhiều tài khoản phức tạp.
- Nhiều Controller cùng điều khiển một thiết bị.
- Token refresh.
- Hệ thống phân quyền nhiều cấp.
- Database cho authentication.
- `epoll` kết hợp Thread Pool.
- Giao thức nhị phân phức tạp.
- Mã hóa riêng cho từng command.

Các phần trên chỉ nên cân nhắc nếu những chức năng cốt lõi đã hoàn thành.

>>>>>>> origin/Hoang1
**Mục tiêu cuối cùng:** Xây dựng được một Device Server có thể được Controller tìm thấy qua UDP, kết nối qua TCP, xác thực bằng password, nhận token, xử lý command và chuyển yêu cầu chính xác tới module logic thiết bị.