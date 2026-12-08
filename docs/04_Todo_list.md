# KẾ HOẠCH 2 TUẦN

**Thời gian:** 09/12 – 22/12/2026, 12 ngày làm việc (nghỉ Chủ nhật 13/12 và 20/12).

**Người 1:** Server, mạng, bảo mật. **Người 2:** Controller, quản lý vườn. **Người 3:** Logic thiết bị, tự động hóa.

Giao thức và timeout theo file `00_Ke_hoach_va_phan_cong.md` (mục 3 và 3.9).

## Tuần 1: Chạy được từ Client đến thiết bị

| Ngày | Người 1 | Người 2 | Người 3 | Đạt cuối ngày |
|---|---|---|---|---|
| T4 09/12 | `protocol.h`, `framing.h`, repo, Makefile | `client.h`, `garden.h`, khung CLI | `device.h`, `device_logic.h`, snapshot | Chốt header và các điểm bên dưới |
| T5 10/12 | Framing, TCP server | App ID, UDP scan | Stub API, logger, đọc cấu hình | Build được; framing dùng được |
| T6 11/12 | UDP responder, parser | TCP connect, hiển thị thiết bị | Khởi tạo 4 thiết bị, Sensor | **Quét và kết nối được** |
| T7 12/12 | HELLO, password, token, session | Đăng nhập, nhập password ẩn | Irrigation, Fertilizer | **Xác thực chạy** |
| T2 14/12 | Thread pool, timeout, dispatcher `GET_INFO` | Quản lý và lưu vườn | Light, kiểm tra tham số | `GET_INFO` chạy end-to-end |
| T3 15/12 | `CONTROL`, `SET_PARAM`, `MANUAL` | Gửi lệnh, hiển thị `INFO` | Manual, override, bật/tắt nguồn | Điều khiển được 4 thiết bị |

## Tuần 2: Tự động hóa, kiểm thử, bàn giao

| Ngày | Người 1 | Người 2 | Người 3 | Đạt cuối ngày |
|---|---|---|---|---|
| T4 16/12 | `CHANGE_PASSWORD`, log mạng | Menu cấu hình, đổi password | Lưu cấu hình, mutex, scheduler | Cấu hình và đổi password chạy |
| T5 17/12 | Xử lý lỗi, shutdown | Keepalive, Sensor Relay | Tưới/bón tự động, đèn theo lịch | Tự động hóa chạy |
| T6 18/12 | Ghép và sửa lỗi mạng | Chủ trì tích hợp | Ghép và sửa lỗi logic | **Toàn hệ thống chạy; ngừng thêm chức năng** |
| T7 19/12 | Test framing, token, timeout | Test kịch bản demo (mục 11 file 00) | Test logic, log, file cấu hình lỗi | Có danh sách lỗi và kết quả test |
| T2 21/12 | Sửa lỗi, tài liệu server | Sửa lỗi, README, hướng dẫn CLI | Sửa lỗi, hướng dẫn cấu hình | Build sạch từ bản clone mới |
| T3 22/12 | Tổng duyệt | Tổng duyệt, đóng gói | Tổng duyệt | **Bàn giao** |

## Chốt trong ngày đầu (đề xuất)

- `device_logic.h`: dùng bộ hàm `device_logic_*` ở file 03.
- `SensorSnapshot`: dùng bản `double`, `timestamp`, `valid` ở file 02 và 03.
- App ID: tạo một lần rồi lưu lại (file 02).
- Chạy thiết bị: `./device_simulator <file cấu hình>`.
- Người 1 viết `main` thiết bị và Makefile; Người 3 viết `logger.c` trong `src/common/`.
- `config/` chứa thông tin khởi tạo, `data/` chứa tham số đã đổi. Người 1 quản lý password.
- Danh sách file mã nguồn: theo từng file nhiệm vụ.

## Quy tắc để kịp hạn

- Cuối ngày commit lên nhánh riêng; chỉ merge vào `main` khi build được.
- Trễ quá 1 ngày thì cả nhóm chia lại việc ngay.
- Không làm các phần ngoài phạm vi (mục 15 file 00).
- Nếu thread pool chưa ổn sau ngày 15/12, cân nhắc thread-per-connection (mục 9.4 file 00).
- Khi demo đặt `SAMPLE_INTERVAL_MIN=1`.