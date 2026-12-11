# Người 1 — Server, mạng và xác thực

Phụ trách phần mạng của `device_simulator`, từ lúc thiết bị xuất hiện khi quét đến lúc trả kết quả điều khiển cho Client.

| File phụ trách | Phần cần viết |
|---|---|
| `include/protocol.h` | Khai báo các kiểu, mã lệnh, mã lỗi và hằng số mạng dùng chung. |
| `src/common/framing.c`, `include/framing.h` | Gửi và nhận trọn một thông điệp TCP cho cả hai chương trình. |
| `src/common/parser.c` | Tách trường và phát hiện lệnh sai cú pháp. |
| `src/device_server/device_server.c`, `include/device_server.h` | Khởi động tiến trình từ cấu hình, nhận kết nối và dừng Server. |
| `src/device_server/discovery.c`, `include/discovery.h` | Trả thông tin nhận diện khi Controller quét thiết bị. |
| `src/device_server/auth.c`, `include/auth.h` | Xác thực, quản lý phiên và lưu mật khẩu mới của thiết bị. |
| `src/device_server/worker_pool.c`, `include/worker_pool.h` | Phân kết nối cho worker và thu hồi tài nguyên khi dừng. |
| `src/device_server/dispatcher.c` | Chuyển lệnh đã xác thực sang Device Logic rồi gửi kết quả về Client. |
| `Makefile` | Build cả hai chương trình. Hai bạn còn lại báo khi thêm file cần biên dịch. |

**Bàn giao.** Gửi `protocol.h` và `framing.h` cho Người 2 dùng từ đầu. Ghép dispatcher qua `device_logic.h` của Người 3 để quy tắc tưới, bón và chiếu sáng chỉ có một nơi xử lý.
