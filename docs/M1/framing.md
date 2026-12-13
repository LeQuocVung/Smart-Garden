# framing.md

Giải thích module framing: `include/framing.h` và `src/common/framing.c`. Module này đóng gói và đọc từng message trên TCP, dùng chung cho Server (Người 1) và Client (Người 2). Mã trả về là `FrameStatus` trong `protocol.h` (xem `protocol.md`, mục 7).

Người phụ trách: Người 1. Không tự viết hàm gửi/nhận khác; mọi message TCP đều phải đi qua `send_frame()` và `recv_frame()`.

---

## 1. Vì sao cần framing

TCP là luồng byte. Một lần `send()` không tương ứng một lần `recv()`: message có thể bị cắt nhỏ hoặc hai message có thể dính nhau. Vì vậy mỗi message được gửi kèm độ dài:

```text
+--------------------------------+-----------------------+
| 4 byte: độ dài N               | N byte payload        |
| unsigned, network byte order   | ASCII                 |
+--------------------------------+-----------------------+
```

- Độ dài chỉ tính payload, không tính 4 byte header (`TCP_FRAME_HEADER_SIZE`).
- Payload từ 1 đến `MAX_PAYLOAD_SIZE` (4096) byte.
- Payload không chứa byte NUL, `\n` hoặc `\r`.

Ví dụ: `GET_INFO|2|TOKEN` dài 16 byte, gửi đi là `00 00 00 10` rồi 16 byte chữ.

---

## 2. Các hàm

| Hàm | Chức năng |
|---|---|
| `send_all(fd, buffer, length)` | Gửi đủ `length` byte, lặp lại khi `send()` chỉ gửi một phần |
| `recv_all(fd, buffer, length)` | Nhận đủ `length` byte, lặp lại khi `recv()` chỉ nhận một phần |
| `send_frame(fd, payload)` | Gửi một frame; `payload` là chuỗi kết thúc bằng `'\0'` |
| `recv_frame(fd, buffer, buffer_size)` | Nhận một frame, ghi payload vào `buffer` và thêm `'\0'` |
| `framing_set_io_timeout(fd, timeout_sec)` | Đặt timeout gửi và nhận cho socket |

`send_all` và `recv_all` là hàm nền. Code ứng dụng chỉ nên gọi ba hàm còn lại.

### Mã trả về

Tất cả hàm trả `FRAME_OK` (0) khi thành công. Mọi giá trị khác đều âm.

| Mã | Giá trị | Hàm có thể trả | Khi nào |
|---|---:|---|---|
| `FRAME_OK` | 0 | tất cả | Thành công |
| `FRAME_EOF` | -1 | gửi, nhận | Bên kia đã đóng kết nối (kể cả đóng giữa chừng); khi gửi còn gồm `EPIPE`, `ECONNRESET` |
| `FRAME_ERR_TIMEOUT` | -2 | gửi, nhận | Hết thời gian chờ của socket (`EAGAIN`/`EWOULDBLOCK`) |
| `FRAME_ERR_TOO_LARGE` | -3 | `send_frame`, `recv_frame` | Payload rỗng hoặc dài quá 4096; hoặc payload nhận về không vừa buffer |
| `FRAME_ERR_INVALID` | -4 | tất cả | Tham số sai (fd âm, con trỏ NULL, buffer nhỏ hơn 2), hoặc payload chứa NUL, `\n`, `\r` |
| `FRAME_ERR_IO` | -5 | gửi, nhận, đặt timeout | Lỗi socket khác (khi nhận gồm cả `ECONNRESET`) |

`EINTR` được xử lý bên trong (thử lại), không bao giờ trả ra ngoài.

---

## 3. Cách hoạt động

### `send_frame`

1. Kiểm tra `fd` và `payload`; tính `len = strlen(payload)`.
2. Từ chối nếu `len` bằng 0 hoặc lớn hơn 4096 (`FRAME_ERR_TOO_LARGE`).
3. Từ chối nếu payload có `\n` hoặc `\r` (`FRAME_ERR_INVALID`).
4. Đổi `len` sang network byte order bằng `htonl()`, gửi 4 byte header, rồi gửi payload.

Cờ `MSG_NOSIGNAL` giúp ghi vào socket đã đóng trả lỗi thay vì làm chương trình chết vì `SIGPIPE`.

### `recv_frame`

1. Kiểm tra tham số; `buffer_size` phải ít nhất 2.
2. Đọc đủ 4 byte header, đổi bằng `ntohl()`.
3. Kiểm tra **trước khi đọc payload**: `len` bằng 0, lớn hơn 4096, hoặc `len + 1 > buffer_size` thì trả `FRAME_ERR_TOO_LARGE`.
4. Đọc đủ `len` byte, thêm `'\0'` ở cuối, rồi kiểm tra payload không có NUL, `\n`, `\r`.

Vì kiểm tra độ dài trước, hàm không bao giờ ghi vượt buffer.

### `framing_set_io_timeout`

Gọi `setsockopt()` đặt `SO_RCVTIMEO` và `SO_SNDTIMEO` bằng `timeout_sec` giây (phải lớn hơn 0). Sau đó `recv()`/`send()` bị chặn quá thời gian này sẽ trả `FRAME_ERR_TIMEOUT`.

---

## 4. Cách dùng

Buffer nhận phải có chỗ cho `'\0'`:

```c
char buf[MAX_PAYLOAD_SIZE + 1];

int rc = recv_frame(fd, buf, sizeof buf);
if (rc != FRAME_OK) {
    /* mọi lỗi đều dẫn đến đóng kết nối */
    close(fd);
    return;
}
/* buf là chuỗi hợp lệ, có thể parse */

rc = send_frame(fd, "OK|2|POWER_CHANGED");
if (rc != FRAME_OK) { /* đóng kết nối */ }
```

Đặt timeout ngay sau khi có socket:

```c
framing_set_io_timeout(fd, IO_TIMEOUT_SEC);
```

---

## 5. Quy tắc bắt buộc

1. **Mọi lỗi frame đều phải đóng kết nối.** Khi gặp `FRAME_ERR_TOO_LARGE` hoặc `FRAME_ERR_TIMEOUT`, dữ liệu còn lại trên socket không còn khớp ranh giới frame (ví dụ payload quá dài chưa được đọc hết). Không gọi `recv_frame` tiếp trên socket đó.
2. **Chỉ dùng buffer khi trả `FRAME_OK`.** Nếu lỗi, nội dung buffer không xác định và có thể không có `'\0'`.
3. **Mỗi socket chỉ một thread gửi tại một thời điểm.** `send_frame` gửi header và payload bằng hai lần gọi riêng; hai thread cùng gửi trên một socket có thể xen kẽ làm hỏng frame. Client dùng mutex của session (xem mục 6.7 file 02).
4. **Payload phải là chuỗi kết thúc bằng `'\0'`** khi truyền vào `send_frame`.
5. **Không đưa ký tự `|` vào nội dung trường**; framing không kiểm tra điều này.

---

## 6. Timeout

Timeout là **mỗi lần gọi `recv()`/`send()`**, không phải tổng thời gian của cả frame. Bên gửi chậm (ví dụ 1 byte mỗi 4 giây) vẫn có thể giữ một frame mở lâu hơn 5 giây. Nếu cần giới hạn tổng thời gian, phải đo bên ngoài.

Giá trị theo `protocol.h`:

| Giai đoạn | Hằng số | Cách làm |
|---|---|---|
| Server chờ `HELLO` | `HELLO_TIMEOUT_SEC` (5) | `framing_set_io_timeout(fd, HELLO_TIMEOUT_SEC)` rồi `recv_frame` |
| Server chờ request tiếp theo | `SESSION_IDLE_TIMEOUT_SEC` (60) | Dùng `poll()` với 60 giây để chờ dữ liệu, sau đó `recv_frame` với timeout 5 giây |
| Đang truyền frame, và Client chờ response | `IO_TIMEOUT_SEC` (5) | `framing_set_io_timeout(fd, IO_TIMEOUT_SEC)` |

Không nên gọi `framing_set_io_timeout(fd, 60)` để chờ request nhàn rỗi. Khi đó timeout 60 giây cũng áp dụng cho phần còn lại của frame, nên một Client bị treo giữa frame sẽ giữ worker 60 giây thay vì 5 giây.

**Socket non-blocking:** nếu Client dùng non-blocking `connect()` (mục 6.7 file 02), phải đặt lại chế độ blocking sau khi kết nối xong. Với socket non-blocking, `recv()` trả `EAGAIN` ngay lập tức và `recv_frame` sẽ báo `FRAME_ERR_TIMEOUT` mà không chờ gì.

---

## 7. Các trường hợp đã kiểm tra

Tôi đã biên dịch module với `-Wall -Wextra -pedantic` (không cảnh báo) và chạy thử trên socket thật:

| Tình huống | Kết quả |
|---|---|
| Frame bình thường | `FRAME_OK`, đúng nội dung |
| Header và payload bị chia thành nhiều lần ghi (2+2 byte, rồi 2, rồi 3 byte) | `FRAME_OK`, ghép đúng |
| Hai frame gửi liên tiếp | Đọc ra đúng thứ tự |
| Header báo độ dài 0 | `FRAME_ERR_TOO_LARGE` |
| Header báo 4097 byte | `FRAME_ERR_TOO_LARGE` |
| Độ dài lớn hơn buffer nhận | `FRAME_ERR_TOO_LARGE` |
| Payload có `\n` hoặc `\r` | `FRAME_ERR_INVALID` |
| Bên kia đóng giữa frame | `FRAME_EOF` |
| Bên kia đóng đúng ranh giới frame | `FRAME_EOF` |
| Chờ quá timeout 1 giây | `FRAME_ERR_TIMEOUT` sau đúng 1 giây |
| Gửi vào socket đã đóng | `FRAME_EOF` (không bị `SIGPIPE`) |
| Gửi payload 4096 byte | `FRAME_OK` |
| Gửi payload 4999 byte, chuỗi rỗng | `FRAME_ERR_TOO_LARGE` |
| Gửi `NULL` hoặc payload có `\n` | `FRAME_ERR_INVALID` |
| Buffer nhận 2 byte, payload 1 byte | `FRAME_OK`; payload 2 byte thì `FRAME_ERR_TOO_LARGE` |

---

## 8. Giới hạn hiện tại

- **Không kiểm tra ASCII.** Byte lớn hơn 127 vẫn được chấp nhận, dù protocol quy định ASCII. Parser phía trên cần chịu được dữ liệu này.
- **Không phân biệt hai kiểu đóng kết nối.** Đóng đúng ranh giới frame và đóng giữa chừng đều trả `FRAME_EOF`. Với dự án này không ảnh hưởng, vì cả hai đều dẫn đến đóng socket.
- **`ECONNRESET` xử lý khác nhau:** khi gửi trả `FRAME_EOF`, khi nhận trả `FRAME_ERR_IO`. Cả hai đều phải đóng kết nối, nhưng log có thể ghi khác nhau.
- **Header và payload là hai lần `send()`.** Với frame ngắn trên mạng thật, thuật toán Nagle kết hợp delayed ACK có thể làm chậm khoảng 40 ms mỗi message. Nếu thấy lag khi demo, đặt `TCP_NODELAY` hoặc gộp header và payload vào một buffer rồi gửi một lần.
- **`framing.c` dùng `struct timeval` nhưng chưa `#include <sys/time.h>`.** Biên dịch được trên glibc, nhưng nên thêm để không phụ thuộc vào header khác.
- **Header báo độ dài 0 trả `FRAME_ERR_TOO_LARGE`**, trong khi `protocol.md` mục 7 ghi `FRAME_ERR_INVALID`. Cần chọn một bên và sửa cho khớp.