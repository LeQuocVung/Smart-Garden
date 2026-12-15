<<<<<<< HEAD
# Người 3 — Logic thiết bị và tự động hóa

Phụ trách trạng thái và hành vi của bốn loại thiết bị. Các file `.c` dưới đây nằm trong `src/device_logic/`, trừ logger ở `src/common/`. Các header nằm trong `include/`.

| File phụ trách | Phần cần viết |
|---|---|
| `device_logic.c`, `device_logic.h` | Cung cấp một giao diện để Server khởi tạo thiết bị, đọc thông tin và thực hiện lệnh. |
| `device_state.c`, `device_state.h` | Giữ trạng thái nguồn và đồng bộ các thay đổi giữa lệnh người dùng và tác vụ tự động. |
| `sensor.c`, `sensor.h` | Sinh mẫu độ ẩm và N/P/K theo chu kỳ, cung cấp mẫu mới nhất. |
| `sensor_snapshot.c`, `sensor_snapshot.h` | Định nghĩa mẫu dùng chung, kiểm tra nguồn, tuổi và mẫu trùng tại thiết bị nhận. |
| `irrigation.c`, `irrigation.h` | Điều khiển bơm theo độ ẩm, giờ tưới hoặc lệnh tay. Hai điều kiện tưới trùng nhau chỉ mở một chu kỳ. |
| `fertilizer.c`, `fertilizer.h` | Xét ngưỡng N/P/K, tính lượng phân và quản lý chu kỳ bón. |
| `light.c`, `light.h` | Quản lý công suất, lịch chiếu sáng và trạng thái đèn. |
| `automatic_controller.c` | Theo dõi thời gian và gọi đúng module khi đến kỳ lấy mẫu hoặc chạy tự động. |
| `manual_controller.c` | Áp dụng lệnh tay và xử lý khoảng thời gian lệnh tay được ưu tiên. |
| `device_config.c`, `device_config.h` | Nạp, kiểm tra và lưu tham số vận hành theo loại thiết bị. |
| `src/common/logger.c` | Ghi sự kiện vào log riêng của từng thiết bị. |
| `config/sensor.conf`, `config/irrigation.conf`, `config/fertilizer.conf`, `config/light.conf` | Chuẩn bị bốn cấu hình khởi động để cả nhóm chạy cùng bộ thiết bị. |

**Bàn giao.** Gửi `device_logic.h` cho Người 1 và `sensor_snapshot.h` cho cả Server lẫn Controller. Thống nhất các trường khởi động với Người 1 vì Server và Device Logic cùng đọc một cấu hình.
=======
# Người 3 — Logic thiết bị và tự động hóa

Phụ trách trạng thái và hành vi của bốn loại thiết bị. Các file `.c` dưới đây nằm trong `src/device_logic/`, trừ logger ở `src/common/`. Các header nằm trong `include/`.

| File phụ trách | Phần cần viết |
|---|---|
| `device_logic.c`, `device_logic.h` | Cung cấp một giao diện để Server khởi tạo thiết bị, đọc thông tin và thực hiện lệnh. |
| `device_state.c`, `device_state.h` | Giữ trạng thái nguồn và đồng bộ các thay đổi giữa lệnh người dùng và tác vụ tự động. |
| `sensor.c`, `sensor.h` | Sinh mẫu độ ẩm và N/P/K theo chu kỳ, cung cấp mẫu mới nhất. |
| `sensor_snapshot.c`, `sensor_snapshot.h` | Lưu giá trị và thời điểm thiết bị nhận mẫu. Mẫu hết hạn sau `SENSOR_FRESH_SEC` kể từ lúc nhận. |
| `irrigation.c`, `irrigation.h` | Điều khiển bơm theo độ ẩm, giờ tưới hoặc lệnh tay. Hai điều kiện tưới trùng nhau chỉ mở một chu kỳ. |
| `fertilizer.c`, `fertilizer.h` | Nhận lần lượt `SENSOR_N`, `SENSOR_P`, `SENSOR_K` trong vòng `IO_TIMEOUT_SEC` kể từ N. Chỉ xét ngưỡng và tính lượng phân khi nhận đủ bộ. |
| `light.c`, `light.h` | Quản lý công suất, lịch chiếu sáng và trạng thái đèn. |
| `automatic_controller.c` | Theo dõi thời gian và gọi đúng module khi đến kỳ lấy mẫu hoặc chạy tự động. |
| `manual_controller.c` | Áp dụng lệnh tay và xử lý khoảng thời gian lệnh tay được ưu tiên. |
| `device_config.c`, `device_config.h` | Nạp, kiểm tra và lưu tham số vận hành theo loại thiết bị. |
| `src/common/logger.c` | Ghi sự kiện vào log riêng của từng thiết bị. |
| `config/sensor.conf`, `config/irrigation.conf`, `config/fertilizer.conf`, `config/light.conf` | Chuẩn bị bốn cấu hình khởi động để cả nhóm chạy cùng bộ thiết bị. |

**Bàn giao.** Gửi `device_logic.h` cho Người 1 và `sensor_snapshot.h` cho cả Server lẫn Controller. Thống nhất các trường khởi động với Người 1 vì Server và Device Logic cùng đọc một cấu hình.
>>>>>>> origin/Hoang1
