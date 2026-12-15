<<<<<<< HEAD
# Phân công Smart Garden

**09/12–22/12/2026.** Người 1 phụ trách Server và giao thức. Người 2 phụ trách Controller và quản lý vườn. Người 3 phụ trách logic thiết bị và tự động hóa.

## 1. Các điểm phải chốt ngày 09/12

| Ưu tiên | Chốt chung | Người phụ trách |
|---|---|---|
| P0 | Một bộ API Server–Logic; thống nhất dữ liệu khởi tạo và ai đọc từng file. | Người 1 + 3 |
| P0 | Một định nghĩa cho `DeviceType`, `SensorSnapshot` và các trường INFO của bốn loại thiết bị. | Người 1 + 3 công bố, Người 2 dùng chung |
| P0 | Token gắn với phiên TCP; Controller quản lý một luồng request trên mỗi phiên và đối chiếu thiết bị khi xác thực. | Người 1 + 2 |
| P0 | Relay gửi nguyên mẫu, chống xử lý lặp khi mất ACK, xác định Sensor theo vườn. | Cả ba |

Chốt cuối ngày bằng một commit chung có header, mẫu INFO và stub tối thiểu để ba người bắt đầu làm riêng.

## 2. Các lỗi và khoảng trống còn lại

Đặc tả đã thống nhất API, định dạng INFO, tuổi mẫu, quy tắc phiên và thứ tự lưu cấu hình. Khi có mã chạy, nhóm còn phải xác nhận:

- **Người 1:** Quét ra bốn thiết bị cùng máy; framing đúng ở biên 4096 byte; từ chối token sai và xử lý đúng timeout.
- **Người 2:** Đăng nhập đúng thiết bị; CLI và relay dùng cùng phiên mà không chen request; relay không gửi nhầm vườn.
- **Người 3:** Mẫu lặp không kích hoạt lại; cập nhật HMIN/HMAX đồng thời; nguồn, timer và override đúng.
- **Cả nhóm:** Đổi mật khẩu, khởi động lại và chạy demo từ bản clone sạch.

## 3. Bộ hàm và tham số em đề xuất chốt

| Ranh giới | Giao diện thống nhất |
|---|---|
| Server → Logic | `device_logic_init(const DeviceConfig*)`, `get_info`, `set_power`, `set_param`, `manual`, `apply_snapshot`, `update`, `cleanup`. Chữ ký đầy đủ ở file 03, mục 3.3. |
| Controller → Server | `client_send_request(DeviceSession*, const ClientCommand*, …)`. Giao thức, timeout và mã phản hồi theo file 00, mục 3. |
| Sensor → thiết bị tưới/bón | `GET_INFO` trả `LAST_UPDATE`, `SAMPLE_ID` và tuổi mẫu. Relay gửi `SENSOR_SAMPLE`, đích xác nhận `SAMPLE_ACCEPTED`. |
| Logic → cấu hình | `HUMIDITY_RANGE` đổi cặp HMIN/HMAX; N/P/K dùng mg/kg; cấu hình runtime và mật khẩu lưu riêng. |

## 4. Lịch đã sắp lại để ba người làm song song

| Mốc | Người 1 — Server | Người 2 — Controller | Người 3 — Logic | Ghép và kiểm tra |
|---|---|---|---|---|
| 09/12 | Header protocol, framing, mẫu phản hồi | Parser INFO với Server giả | Header logic, kiểu mẫu và stub | Cùng commit, dispatcher gọi được stub và Client đọc được INFO mẫu. |
| 10–11/12 | UDP discovery và TCP framing | Quét, kết nối, quản lý danh sách thiết bị | Đọc cấu hình, khởi tạo bốn loại thiết bị | 11/12 quét đủ bốn ID. |
| 12/12 | Xác thực và trả INFO | Đăng nhập, hiển thị INFO | Cung cấp INFO thật | Scan → đăng nhập → GET_INFO. |
| 14–15/12 | Dispatcher và ACK relay | Điều khiển, ghép relay theo vườn | Điều khiển thiết bị, nhận mẫu và chống lặp | 15/12 thử lại sau mất ACK không kích hoạt lần hai. |
| 16–17/12 | Đổi mật khẩu, timeout và shutdown | Keepalive, lưu vườn, xử lý mất phiên | Tự động hóa, timer và lưu cấu hình | Kiểm tra restart và demo tự động. |
| 18–19/12 | Sửa lỗi mạng | Chủ trì ghép và chạy demo | Sửa lỗi logic và fixture | 18/12 chốt chức năng, 19/12 rà lỗi. |
| 21–22/12 | Hoàn thiện Server | Hoàn thiện hướng dẫn chạy | Hoàn thiện cấu hình mẫu | 22/12 chạy demo từ clone sạch và bàn giao. |

Mỗi người sở hữu phần việc đã ghi. Nếu thay header chung hoặc format wire, thống nhất với người dùng giao diện đó trước khi merge.
=======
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
>>>>>>> origin/Hoang1
