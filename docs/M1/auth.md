# auth.md

Giải thích module xác thực và quản lý phiên: `include/auth.h` và `src/server/auth.c`. Module này quản lý mật khẩu thiết bị, xử lý quy trình bắt tay (`HELLO`), cấp phát/kiểm tra token và theo dõi thời gian nhàn rỗi của phiên kết nối trên Server. Các hằng số giao thức sử dụng từ `protocol.h` (xem `protocol.md`).

---

## 1. Mô hình phiên và cơ chế bảo mật

Mỗi tiến trình thiết bị chỉ duy trì **tối đa một phiên hoạt động (`DeviceSession`)** tại một thời điểm:

```text
+-------------------------------------------------------------------+
| AuthManager (Thread-safe qua pthread_mutex_t)                     |
|  - password: mật khẩu hiện tại của thiết bị                       |
|  - deviceSession:                                                 |
|      * active (0 hoặc 1)                                          |
|      * client_fd (gắn chặt token với socket hiện tại)             |
|      * app_id, token (64 ký tự hex ngẫu nhiên)                    |
|      * created_at, last_active (CLOCK_MONOTONIC)                  |
+-------------------------------------------------------------------+
```

- **Token:** Sinh từ 32 byte ngẫu nhiên lấy từ `/dev/urandom`, mã hóa thành chuỗi 64 ký tự thập lục phân chữ thường (`a-f`, `0-9`) kết thúc bằng `'\0'` (`MAX_TOKEN_LEN = 65`).
- **Ràng buộc kết nối:** Một token chỉ hợp lệ khi đi kèm đúng `client_fd` đã thực hiện `HELLO` thành công.
- **Đo thời gian:** Sử dụng `CLOCK_MONOTONIC` để tính thời gian nhàn rỗi (`idle_timeout_sec`), tránh sai lệch khi đồng hồ hệ thống (NTP) thay đổi.

---

## 2. Các hàm

| Hàm | Chức năng |
|---|---|
| `auth_manager_create(initial_password)` | Khởi tạo `AuthManager` với mật khẩu ban đầu |
| `auth_manager_destroy(manager)` | Xóa sạch mật khẩu, thông tin phiên trong RAM và giải phóng bộ nhớ |
| `auth_handle_hello(manager, client_fd, ..., response, response_size)` | Xác thực `HELLO`, tạo phiên mới và định dạng chuỗi phản hồi (`AUTH_OK` / `AUTH_FAIL` / `ERROR`) |
| `auth_validate_token(manager, client_fd, token)` | Kiểm tra tính hợp lệ của `token` ứng với `client_fd` và làm mới `last_active` |
| `auth_touch_session(manager, client_fd)` | Cập nhật mốc thời gian hoạt động cuối cùng (`last_active`) |
| `auth_revoke_by_fd(manager, client_fd)` | Thu hồi phiên nếu khớp `client_fd` |
| `auth_revoke_all(manager)` | Thu hồi toàn bộ phiên đang hoạt động |
| `auth_change_password(manager, client_fd, token, old_password, new_password)` | Xác thực phiên + mật khẩu cũ, cập nhật mật khẩu mới và thu hồi phiên hiện tại |
| `auth_is_session_expired(manager, client_fd, idle_timeout_sec)` | Kiểm tra phiên của `client_fd` đã vượt quá ngưỡng nhàn rỗi chưa |

Các hàm `monotonic_now` và `generate_hex_token` là hàm nội bộ (`static`), không gọi trực tiếp từ bên ngoài.

### Mã trả về

| Hàm | Giá trị trả về | Ý nghĩa |
|---|---|---|
| `auth_manager_create` | Con trỏ `AuthManager*` / `NULL` | Thành công / Lỗi tham số (`NULL`, rỗng, dài `>= MAX_PASSWORD_LEN`) hoặc lỗi cấp phát |
| `auth_handle_hello` | `0` | Xác thực thành công; `response` chứa `AUTH_OK\|1\|<dev_id>\|<token>\|<type>\|<name>` |
| | `-1` | Tham số sai/rỗng, sai mật khẩu (`AUTH_FAIL`), hoặc lỗi đọc `/dev/urandom` (`ERROR`) |
| | `-2` | Thiết bị đã có một `client_fd` khác đang giữ phiên (`ERROR\|0\|DEVICE_BUSY\|...`) |
| `auth_validate_token` | `0` / `-1` | Token khớp phiên đang hoạt động trên `client_fd` / Không hợp lệ hoặc chưa đăng nhập |
| `auth_change_password` | `0` | Đổi mật khẩu thành công và đã thu hồi phiên hiện tại |
| | `-1` | Tham số sai/rỗng, mật khẩu mới dài `>= MAX_PASSWORD_LEN`, hoặc sai `old_password` |
| | `-2` | Phiên không tồn tại, sai `client_fd` hoặc sai `token` |
| | `-3` | Lưu mật khẩu mới thất bại; giữ nguyên mật khẩu và phiên cũ |
| `auth_is_session_expired` | `1` / `0` | Đã quá hạn nhàn rỗi (`elapsed >= idle_timeout_sec`) / Chưa quá hạn (hoặc tham số sai, không có phiên) |

---

## 3. Cách hoạt động

### `auth_handle_hello`

1. Kiểm tra tham số đầu vào; từ chối ngay nếu con trỏ `NULL`, `client_fd < 0` hoặc `response_size == 0` (trả `-1`, không ghi `response`).
2. Kiểm tra các chuỗi `app_id`, `password`, `device_id`, `device_type_str`, `device_name` không rỗng và `strlen(app_id) < MAX_APP_ID_LEN`; nếu vi phạm, ghi `AUTH_FAIL|1|INVALID_CREDENTIALS` vào `response` và trả `-1`.
3. Khóa mutex, kiểm tra trạng thái phiên:
   - Nếu `deviceSession.active == 1` và `deviceSession.client_fd != client_fd`: mở khóa, ghi `ERROR|0|DEVICE_BUSY|Device already has an active session!` và trả `-2`.
   - Nếu `strcmp(password, manager->password) != 0`: mở khóa, ghi `AUTH_FAIL|1|INVALID_CREDENTIALS` và trả `-1`.
4. Sinh token 64 ký tự hex từ `/dev/urandom`. Nếu lỗi hệ thống, ghi `ERROR|0|INTERNAL_ERROR|Fail to generate token` và trả `-1`.
5. Xóa trắng `deviceSession` cũ, lưu `active = 1`, `app_id`, `token`, `client_fd`, gán `created_at = last_active = now`, mở khóa và định dạng chuỗi `AUTH_OK` vào `response`.

### `auth_validate_token` & `auth_is_session_expired`

- **`auth_validate_token`:** Khi kiểm tra khớp `active`, `client_fd` và `token`, hàm tự động cập nhật `last_active = now` ngay trong vùng khóa mutex trước khi trả về `0`.
- **`auth_is_session_expired`:** Tính khoảng trôi `elapsed = now.tv_sec - last_active.tv_sec` (trừ đi `1` giây nếu `now.tv_nsec < last_active.tv_nsec` để làm tròn xuống chính xác). Nếu `elapsed >= idle_timeout_sec`, trả về `1`.

### `auth_change_password`

1. Kiểm tra định dạng cơ bản (`old_password`, `new_password` không rỗng và `strlen(new_password) < MAX_PASSWORD_LEN`).
2. Khóa mutex và xác thực phiên + `token` trước (`-2` nếu sai), sau đó mới kiểm tra `old_password` (`-1` nếu sai).
3. Nếu đã đặt hàm lưu bằng `auth_set_password_saver()`, gọi hàm đó trước; lưu thất bại thì trả `-3`, không đổi gì.
4. Ghi đè `manager->password` bằng `new_password`, **xóa trắng toàn bộ `deviceSession`** (`active = 0`, `client_fd = -1`), buộc client phải xác thực lại từ đầu nếu muốn tiếp tục thao tác.

---

## 4. Cách dùng

Quy trình xử lý trong worker thread của Server:

```c
char resp[MAX_PAYLOAD_SIZE + 1];

/* 1. Xử lý bản tin HELLO */
int rc = auth_handle_hello(auth_mgr, client_fd, app_id, password,
                           dev_id, dev_type, dev_name, resp, sizeof(resp));
send_frame(client_fd, resp);
if (rc != 0) {
    close(client_fd);
    return;
}

/* 2. Trong vòng lặp phục vụ request: kiểm tra timeout nhàn rỗi */
if (auth_is_session_expired(auth_mgr, client_fd, SESSION_IDLE_TIMEOUT_SEC)) {
    auth_revoke_by_fd(auth_mgr, client_fd);
    close(client_fd);
    return;
}

/* 3. Xác thực token cho các lệnh nghiệp vụ (GET_INFO, SET_PARAM, ...) */
if (auth_validate_token(auth_mgr, client_fd, req_token) != 0) {
    send_frame(client_fd, "ERROR|2|UNAUTHORIZED|Invalid session or token");
    return;
}

/* 4. Khi client ngắt kết nối */
auth_revoke_by_fd(auth_mgr, client_fd);
close(client_fd);
```

---

## 5. Quy tắc bắt buộc

1. **Luôn gọi `auth_revoke_by_fd(manager, client_fd)` trước khi `close(fd)`.** Hệ điều hành có thể tái sử dụng số `fd` cho kết nối mới ngay sau khi đóng; nếu không thu hồi phiên cũ, thiết bị sẽ bị kẹt ở trạng thái `DEVICE_BUSY` hoặc bị nhầm lẫn phiên.
2. **Mật khẩu và `app_id` phải nhỏ hơn kích thước buffer tối đa ít nhất 1 byte** (`strlen < MAX_PASSWORD_LEN` và `strlen < MAX_APP_ID_LEN`) để chừa chỗ cho ký tự kết thúc `'\0'`.
3. **Sau khi `auth_change_password()` trả về `0`, token cũ lập tức hết hiệu lực.** Server cần gửi phản hồi `OK` cho client rồi yêu cầu client đăng nhập lại bằng `HELLO` với mật khẩu mới (hoặc đóng kết nối).
4. **Hàm `auth_is_session_expired()` chỉ kiểm tra chứ không tự động thu hồi phiên.** Khi hàm trả về `1`, caller bắt buộc phải gọi `auth_revoke_by_fd()` để giải phóng trạng thái `active` cho kết nối khác.
5. **Chỉ gọi `auth_manager_destroy()` khi tất cả worker thread đã dừng.** Hủy mutex trong lúc luồng khác đang chờ khóa hoặc giữ khóa sẽ gây lỗi undefined behavior.
6. **Không truyền chuỗi `response` làm đầu vào khi `auth_handle_hello()` thất bại do lỗi tham số cơ bản (`NULL`, `client_fd < 0`, `response_size == 0`)**, vì lúc đó buffer `response` không được ghi dữ liệu.

---

## 6. Các trường hợp đã kiểm tra

Module đã được kiểm thử đơn vị (unit test) với các tình huống biên và đa luồng:

| Tình huống | Kết quả |
|---|---|
| Khởi tạo với mật khẩu `NULL`, rỗng `""`, hoặc dài bằng `MAX_PASSWORD_LEN` | Trả về `NULL` |
| Khởi tạo với mật khẩu đúng độ dài biên (`MAX_PASSWORD_LEN - 1`) và hủy với `NULL` | Khởi tạo thành công, hủy an toàn không crash |
| `HELLO` có tham số `NULL`, `client_fd < 0` hoặc `response_size == 0` | Trả về `-1` |
| `HELLO` có bất kỳ trường chuỗi nào rỗng hoặc `app_id` dài `>= MAX_APP_ID_LEN` | Trả về `-1`, `response` bắt đầu bằng `AUTH_FAIL` |
| `HELLO` sai mật khẩu | Trả về `-1`, `response` bắt đầu bằng `AUTH_FAIL` |
| `HELLO` hợp lệ với `app_id` độ dài biên (`MAX_APP_ID_LEN - 1`) | Trả về `0`, `response` chứa `AUTH_OK` và token 64 ký tự hex |
| Kết nối thứ hai (`fd = 11`) gọi `HELLO` khi `fd = 10` đang giữ phiên | Trả về `-2`, `response` chứa `DEVICE_BUSY` |
| Kiểm tra token đúng `fd` vs sai `fd`, token sai, rỗng, `NULL` | Trả về `0` khi khớp cả `fd` và `token`; ngược lại trả `-1` |
| Đổi mật khẩu với `token` sai hoặc rỗng | Trả về `-2` |
| Đổi mật khẩu với `old_password` sai/rỗng hoặc `new_password` rỗng/quá dài | Trả về `-1`, phiên hiện tại vẫn giữ nguyên hiệu lực |
| Đổi mật khẩu thành công với `new_password` dài `MAX_PASSWORD_LEN - 1` | Trả về `0`, token cũ bị thu hồi (`-1`), mật khẩu cũ không đăng nhập lại được |
| Kiểm tra hết hạn với ngưỡng `<= 0`, `NULL`, sai `fd` hoặc chưa quá hạn | Trả về `0` (chưa hết hạn) |
| Gọi `auth_touch_session()` làm mới mốc thời gian, sau đó chờ vượt ngưỡng | Chưa hết hạn ngay sau khi touch (`0`), hết hạn sau khi vượt ngưỡng (`1`) |
| Thu hồi phiên bằng `auth_revoke_by_fd()` và tái sử dụng lại đúng `client_fd` đó | Phiên cũ bị hủy (`-1`), kết nối mới trên cùng `fd` tạo phiên và token mới thành công |
| 4 thread gọi đồng thời `validate`, `touch` và `is_session_expired` (500 vòng lặp/thread) | An toàn luồng, không race condition hay deadlock |

---

## 7. Giới hạn hiện tại

- **Chỉ hỗ trợ một phiên duy nhất trên toàn bộ `AuthManager`.** Thiết kế này phù hợp với kiến trúc mỗi tiến trình thiết bị chỉ cho phép một App điều khiển tại một thời điểm; nếu mở rộng sang quản lý nhiều thiết bị trong một tiến trình sẽ cần chuyển `deviceSession` thành mảng hoặc bảng băm.
- **`AuthManager` không tự ghi file.** `device_server` đặt hàm lưu qua `auth_set_password_saver()` để ghi mật khẩu mới vào `data/devices/<device_id>/password.conf` (quyền `0600`, dạng văn bản thường) và ưu tiên đọc file này khi khởi động. Không đặt hàm lưu thì mật khẩu chỉ nằm trong bộ nhớ.
- **Không kiểm tra độ dài tối đa của `device_id`, `device_type_str`, `device_name` trong `auth_handle_hello`.** Nếu các chuỗi này quá dài kết hợp với `response_size` nhỏ, `snprintf` sẽ tự động cắt cụt chuỗi `AUTH_OK` đầu ra.