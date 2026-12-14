# discovery.md

Giải thích module tìm kiếm thiết bị qua mạng LAN: `include/discovery.h` và `src/server/discovery.c`. Module này chạy một luồng nền lắng nghe các gói tin UDP broadcast hoặc unicast trên cổng `DISCOVERY_PORT` (`37020`), xác thực bản tin `DISCOVER` và phản hồi thông tin định danh của thiết bị (`DEVICE`) để Client biết địa chỉ IP và cổng TCP kết nối. Các hằng số giao thức sử dụng từ `protocol.h` (xem `protocol.md`).

---

## 1. Luồng giao tiếp UDP Discovery

Khác với kênh điều khiển chính dùng TCP có framing 4 byte độ dài, dịch vụ Discovery truyền trực tiếp từng bản tin ASCII trên một gói UDP datagram duy nhất (không kèm header độ dài):

```text
  Client (App)                                     Server (Thiết bị)
       │                                                  │
       │  UDP Broadcast/Unicast -> Port 37020             │
       │  "DISCOVER|1|<app_id>"                           │
       │ ───────────────────────────────────────────────> │
       │                                                  │ (Kiểm tra cú pháp)
       │  UDP Unicast -> IP:Port nguồn của Client         │
       │  "DEVICE|1|<dev_id>|<type>|<tcp_port>|<name>"    │
       │ <─────────────────────────────────────────────── │
```

- **Kích thước gói tối đa:** `DISCOVERY_BUF_SIZE` (512 byte). Các gói có độ dài `>= 512` byte sẽ bị bỏ qua để đảm bảo luôn có chỗ cho ký tự kết thúc `'\0'`.
- **Ánh xạ cổng TCP mặc định theo loại thiết bị:**
  - `DEVICE_SENSOR` (`SENSOR`) $\rightarrow$ `DEFAULT_PORT_SENSOR` (`41001`)
  - `DEVICE_IRRIGATION` (`IRRIGATION`) $\rightarrow$ `DEFAULT_PORT_IRRIGATION` (`41002`)
  - `DEVICE_FERTILIZER` (`FERTILIZER`) $\rightarrow$ `DEFAULT_PORT_FERTILIZER` (`41003`)
  - `DEVICE_LIGHT` (`LIGHT`) $\rightarrow$ `DEFAULT_PORT_LIGHT` (`41004`)
- **Im lặng trước gói tin lỗi:** Mọi gói tin sai định dạng, sai phiên bản, không phải lệnh `DISCOVER` hoặc chứa byte NUL ở giữa đều bị bỏ qua âm thầm (không gửi phản hồi lỗi) để tránh khuếch đại lưu lượng UDP (UDP amplification) và không làm nhiễu quá trình quét của các ứng dụng khác trong LAN.

---

## 2. Các hàm

| Hàm | Chức năng |
|---|---|
| `discovery_start(cfg)` | Khởi tạo socket UDP trên cổng `37020` và chạy luồng nền lắng nghe `DISCOVER` |
| `discovery_stop(srv)` | Dừng luồng lắng nghe, đóng socket UDP và giải phóng tài nguyên của `DiscoveryServer` |

Các hàm `dev_to_str`, `tcp_port_for_type`, `handle_discovery_datagram` và `discovery_thread_main` là hàm nội bộ (`static`), không gọi trực tiếp từ bên ngoài.

### Mã trả về

| Hàm | Giá trị trả về | Ý nghĩa |
|---|---|---|
| `discovery_start` | Con trỏ `DiscoveryServer*` | Khởi tạo socket, bind cổng `37020` và tạo luồng nền thành công |
| | `NULL` | `cfg` là `NULL`, `device_id`/`device_name` rỗng, `type` không hợp lệ (`DEVICE_UNKNOWN`), hoặc lỗi hệ thống (`socket`, `bind`, `pthread_create`) |
| `discovery_stop` | *(void)* | Bỏ qua an toàn nếu `srv == NULL`; ngược lại dừng luồng nền, ghi log và giải phóng bộ nhớ |

---

## 3. Cách hoạt động

### `discovery_start`

1. **Kiểm tra cấu hình:** Từ chối ngay (`NULL`) nếu `config == NULL`, `device_id` rỗng, `device_name` rỗng, hoặc `config->type` không ánh xạ được sang chuỗi loại thiết bị và cổng TCP hợp lệ.
2. **Sao chép cấu hình & tạo socket:** Sao chép toàn bộ `DeviceConfig` vào struct nội bộ, tạo socket UDP (`AF_INET, SOCK_DGRAM, IPPROTO_UDP`).
3. **Thiết lập tùy chọn socket:**
   - `SO_BROADCAST = 1`: cho phép nhận/gửi gói tin quảng bá.
   - `SO_REUSEADDR = 1`: cho phép khởi động lại nhanh dịch vụ mà không bị kẹt địa chỉ và hỗ trợ chạy nhiều tiến trình thiết bị trên cùng máy.
   - `SO_RCVTIMEO = 200ms`: đặt timeout nhận để vòng lặp `recvfrom()` định kỳ kiểm tra cờ `running` khi tắt server, tránh bị treo vĩnh viễn nếu `close(fd)` chưa đánh thức ngay luồng đang chờ.
4. **Bind và tạo luồng:** Gắn socket vào `0.0.0.0:37020` (`DISCOVERY_PORT`), khởi chạy `discovery_thread_main` và ghi sự kiện `STARTED` qua `logger`. Nếu bất kỳ bước nào thất bại, hàm tự động đóng socket, hủy mutex và giải phóng vùng nhớ đã cấp phát.

### `discovery_thread_main` & `handle_discovery_datagram`

1. Luồng nền đọc cờ `running` và `sock_fd` dưới sự bảo vệ của `lock`, sau đó gọi `recvfrom()` nhận tối đa `DISCOVERY_BUF_SIZE - 1` byte.
2. Khi `recvfrom()` trả lỗi tạm thời (`EINTR`, `EAGAIN`, `EWOULDBLOCK` do timeout 200ms), luồng tiếp tục vòng lặp để kiểm tra lại điều kiện dừng `running`.
3. Khi nhận được datagram hợp lệ (`0 < pkt_len < DISCOVERY_BUF_SIZE`):
   - Sao chép vào buffer cục bộ, thêm `'\0'` ở cuối và kiểm tra `strlen(buf) == pkt_len` để loại bỏ các gói chứa byte NUL ẩn bên trong.
   - Tách chuỗi bằng `parser_split()` và kiểm tra cú pháp `DISCOVER|1|<app_id>` bằng `parser_parse_discover()`.
   - Định dạng bản tin phản hồi `DEVICE|1|<device_id>|<type>|<tcp_port>|<device_name>` bằng `snprintf()` và gửi unicast ngược lại địa chỉ nguồn (`addr`) qua `sendto()`.

### `discovery_stop`

1. Khóa mutex, đặt `running = 0`, lấy `sock_fd` ra biến cục bộ và gán `server->sock_fd = -1`.
2. Gọi `close(fd)` để ngắt lời gọi `recvfrom()` đang chờ (nếu có), sau đó gọi `pthread_join()` chờ luồng nền kết thúc hoàn toàn (tối đa 200ms trong trường hợp xấu nhất).
3. Ghi log `STOPPED`, hủy mutex và giải phóng `DiscoveryServer`.

---

## 4. Cách dùng

Quy trình khởi động và tắt dịch vụ Discovery song song với TCP Server chính của thiết bị:

```c
DeviceConfig cfg;
/* Nạp cấu hình thiết bị từ file trước đó */

/* 1. Khởi chạy dịch vụ UDP Discovery trên cổng 37020 */
DiscoveryServer *disc_srv = discovery_start(&cfg);
if (!disc_srv) {
    /* Xử lý lỗi không thể mở cổng 37020 */
    return -1;
}

/* 2. Chạy vòng lặp TCP Server chính để nhận kết nối điều khiển ... */

/* 3. Khi tắt thiết bị: dừng dịch vụ Discovery trước khi thoát */
discovery_stop(disc_srv);
```

---

## 5. Quy tắc bắt buộc

1. **Phải khởi tạo module `logger` trước khi gọi `discovery_start()`.** Tất cả các sự kiện vòng đời (`STARTED`, `STOPPED`) và lỗi socket (`SOCKET_FAILED`, `BIND_FAILED`, `RECV_FAILED`, `SEND_FAILED`) đều được ghi thông qua `log_event()`.
2. **Đảm bảo `DeviceConfig` có đầy đủ `device_id`, `device_name` và `type` hợp lệ (`DEVICE_SENSOR`, `DEVICE_IRRIGATION`, `DEVICE_FERTILIZER` hoặc `DEVICE_LIGHT`).** Cấu hình thiếu một trong các trường này hoặc có `type == DEVICE_UNKNOWN` sẽ khiến `discovery_start()` trả về `NULL`.
3. **Không cần giữ vùng nhớ `DeviceConfig` gốc sau khi `discovery_start()` trả về.** Module đã sao chép toàn bộ nội dung `config` vào vùng nhớ riêng bên trong `DiscoveryServer`.
4. **Chỉ gọi `discovery_stop()` một lần duy nhất cho mỗi con trỏ `DiscoveryServer*`.** Sau khi `discovery_stop()` hoàn tất, con trỏ đã bị giải phóng; cần gán biến của caller về `NULL` nếu cần tái sử dụng biến.
5. **Mở cổng UDP `37020` trên tường lửa (firewall) nếu chạy trên mạng thật.** Client cần gửi được gói UDP broadcast (tới địa chỉ broadcast của subnet hoặc `255.255.255.255`) và nhận được gói UDP unicast phản hồi từ cổng nguồn `37020` của thiết bị.

---

## 6. Các trường hợp đã kiểm tra

Module đã được kiểm thử đơn vị và tích hợp mạng thực tế trên socket UDP:

| Tình huống | Kết quả |
|---|---|
| Khởi chạy lần lượt cho cả 4 loại thiết bị (`SENSOR`, `IRRIGATION`, `FERTILIZER`, `LIGHT`) và gửi `DISCOVER\|1\|APP-001` | Trả về đúng bản tin `DEVICE\|1\|...` kèm các cổng TCP tương ứng `41001`, `41002`, `41003`, `41004` |
| Gọi `discovery_start` với `NULL`, `device_id` rỗng, `device_name` rỗng hoặc `DEVICE_UNKNOWN` | Trả về `NULL`, không rò rỉ tài nguyên |
| Gọi `discovery_stop(NULL)` | Thoát an toàn, không crash |
| Gửi các gói tin sai cú pháp (`DISCOVER`, `DISCOVER\|1`, dư trường, sai version `2`, sai lệnh `HELLO`, `app_id` rỗng) | Bị bỏ qua hoàn toàn (client timeout, không nhận phản hồi) |
| Gửi `DISCOVER\|1\|<app_id>` với độ dài `app_id` đúng bằng biên tối đa (`MAX_APP_ID_LEN - 1`) | Chấp nhận và trả về đúng bản tin `DEVICE` |
| Gửi datagram chứa byte NUL ẩn ở giữa (`"DISCOVER\|1\|APP\0EXTRA"`) | Phát hiện sai lệch `strlen` và bỏ qua gói tin |
| Gửi datagram vượt quá kích thước buffer (`DISCOVERY_BUF_SIZE + 64` byte) | Bỏ qua gói tin, không tràn bộ đệm |
| Khởi chạy đồng thời 3 `DiscoveryServer` trên cùng máy và quét qua cả broadcast lẫn unicast (`127.0.0.1:37020`) | Cả 3 server cùng lắng nghe trên cổng `37020` (nhờ `SO_REUSEADDR`) và phản hồi chính xác |
| Gửi dồn dập 20 gói `DISCOVER` liên tiếp tới `127.0.0.1:37020` | Nhận đủ 20/20 phản hồi `DEVICE` hợp lệ |

---

## 7. Giới hạn hiện tại

- **Cổng TCP trong gói phản hồi luôn lấy theo ánh xạ mặc định của `DeviceType` (`41001`–`41004`).** Module sử dụng hàm nội bộ `tcp_port_for_type(config->type)` thay vì đọc trường cổng tùy chỉnh từ `DeviceConfig`; nếu đổi cổng lắng nghe TCP trong file cấu hình thì bản tin `DEVICE` vẫn quảng bá cổng mặc định.
- **Trên Linux, khi nhiều tiến trình cùng bind `0.0.0.0:37020` với `SO_REUSEADDR`, gói tin UDP unicast có thể chỉ được nhân hệ điều hành giao cho một tiến trình duy nhất**, trong khi gói tin broadcast được giao cho tất cả các tiến trình đang lắng nghe. Vì vậy trong môi trường chạy nhiều thiết bị giả lập trên cùng một máy, Client nên gửi gói quét tới địa chỉ broadcast của giao diện mạng thay vì chỉ gửi unicast tới `127.0.0.1`.
- **Chưa giới hạn tần suất phản hồi (rate limiting).** Nếu một thiết bị trong mạng gửi broadcast `DISCOVER` liên tục với tần suất cực cao, luồng discovery sẽ phản hồi lại toàn bộ các gói hợp lệ mà không có cơ chế tiết lưu.