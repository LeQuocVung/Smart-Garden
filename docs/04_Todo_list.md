# KẾ HOẠCH 2 TUẦN

**Thời gian:** 09/12 – 22/12/2026, 12 ngày làm việc (nghỉ Chủ nhật 13/12 và 20/12).

**Người 1:** Server, mạng, bảo mật. **Người 2:** Controller, quản lý vườn. **Người 3:** Logic thiết bị, tự động hóa.

Giao thức và timeout theo file `00_Ke_hoach_va_phan_cong.md` (mục 3 và 3.9).

## Tuần 1: Chạy được từ Client đến thiết bị

| Ngày | Người 1 | Người 2 | Người 3 | Đạt cuối ngày |
|---|---|---|---|---|
| T4 09/12 | `protocol.h`, `framing.h`, repo, Makefile | `tcp_client.h`, `garden.h`, khung CLI | `device_state.h`, `device_logic.h`, `sensor_snapshot.h` | Chốt header và các điểm bên dưới |
| T5 10/12 | Framing, TCP server | App ID, UDP scan | Stub API, mutex, logger, đọc cấu hình | Build được; framing dùng được |
| T6 11/12 | UDP responder, parser | TCP connect, session mutex, hiển thị thiết bị | Khởi tạo 4 thiết bị, Sensor | **Quét và kết nối được** |
| T7 12/12 | HELLO, password, token, session | Đăng nhập, nhập password ẩn | Irrigation, Fertilizer | **Xác thực chạy** |
| T2 14/12 | Thread pool, timeout, dispatcher `GET_INFO` | Quản lý và lưu vườn | Light, kiểm tra tham số | `GET_INFO` chạy end-to-end |
| T3 15/12 | `CONTROL`, `SET_PARAM`, `MANUAL` | Gửi lệnh, hiển thị `INFO` | Manual, override, bật/tắt nguồn | Bật/tắt được 4 loại; MANUAL chạy trên tưới, bón và đèn |

## Tuần 2: Tự động hóa, kiểm thử, bàn giao

| Ngày | Người 1 | Người 2 | Người 3 | Đạt cuối ngày |
|---|---|---|---|---|
| T4 16/12 | `CHANGE_PASSWORD`, log mạng | Menu cấu hình, đổi password | Lưu cấu hình nguyên tử, scheduler | Cấu hình và đổi password chạy |
| T5 17/12 | Xử lý lỗi, shutdown | Keepalive, Sensor Relay | Tưới/bón tự động, đèn theo lịch | Tự động hóa chạy |
| T6 18/12 | Ghép và sửa lỗi mạng | Chủ trì tích hợp | Ghép và sửa lỗi logic | **Toàn hệ thống chạy; ngừng thêm chức năng** |
| T7 19/12 | Test framing, token, timeout, lặp mẫu | Test kịch bản demo (mục 11 file 00) | Test logic, log, file cấu hình lỗi | Có danh sách lỗi và kết quả test |
| T2 21/12 | Sửa lỗi, tài liệu server | Sửa lỗi, README, hướng dẫn CLI | Sửa lỗi, hướng dẫn cấu hình | Build sạch từ bản clone mới |
| T3 22/12 | Tổng duyệt | Tổng duyệt, đóng gói | Tổng duyệt | **Bàn giao** |

## Chốt trong ngày đầu (đề xuất)

Chốt header và định dạng theo đặc tả file 00, mục 3 và 7, trước khi chia nhánh triển khai.

- Người 1 sở hữu `protocol.h`, `framing.h`, `auth.h`, `main` của thiết bị và Makefile.
- Người 2 sở hữu `tcp_client.h`, session mutex, `garden.h`, quản lý danh tính và lưu danh sách vườn.
- Người 3 sở hữu `device_state.h`, `device_logic.h`, `sensor_snapshot.h`, mutex nghiệp vụ và `src/common/logger.c`.
- Chốt `SENSOR_SAMPLE` nguyên khối, ACK theo ID mẫu và một Sensor mỗi vườn theo file 00, mục 3.8.
- Chạy `./device_simulator <file cấu hình>`. Thứ tự tải cấu hình và quyền sở hữu file ở file 00, mục 4.6.

## Quy tắc để kịp hạn

- Cuối ngày commit lên nhánh riêng. Trước khi merge, build sạch, chạy các test liên quan và smoke test giao diện chung theo file 00, mục 16.2.
- Trễ quá 1 ngày thì cả nhóm chia lại việc ngay.
- Không làm các phần ngoài phạm vi (mục 15 file 00).
- Nếu thread pool chưa ổn sau ngày 15/12, cân nhắc thread-per-connection (mục 9.4 file 00).
- Demo tự động hóa trước MANUAL hoặc sau khi hết override. Dùng fixture và `SAMPLE_INTERVAL_MIN=1` theo file 03, mục 4.5.
