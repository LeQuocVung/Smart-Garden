# Người 3 | Mô phỏng thiết bị và tự động hóa

**Nhiệm vụ** của Người 3 là xây dựng hành vi của từng thiết bị. Ví dụ, khi nhận mẫu có độ ẩm 25%, máy tưới kiểm tra nguồn, chế độ tự động và ngưỡng độ ẩm trước khi quyết định bật bơm.

## Các phần phụ trách

| Mã nguồn trong [src/device_logic/](../src/device_logic/) | Công việc |
|---|---|
| `device_logic.c`, `device_state.c` | Cung cấp API cho server. Quản lý nguồn, mã lần chạy `RUN_ID` và thời gian ưu tiên lệnh tay. |
| `device_config.c`, `param_parse.c`, `settings_store.c` | Đọc cấu hình, kiểm tra giá trị và lưu tham số vào `data/devices/<id>/settings.conf`. Tham số đã lưu được nạp sau cấu hình khởi động. |
| `sensor.c`, `sensor_snapshot.c` | Lấy mẫu, tính tác động của nước và phân lên đất, kiểm tra nguồn, tuổi và ID mẫu tại thiết bị nhận. |
| `irrigation.c`, `fertilizer.c`, `light.c` | Áp dụng quy tắc riêng của máy tưới, máy bón và đèn. Trả trạng thái cho `GET_INFO`. |
| `automatic_controller.c`, `manual_controller.c`, `logic_clock.c` | Xử lý lịch, bộ đếm thời gian và ưu tiên điều khiển tay. Dùng giờ địa phương cho lịch và đồng hồ đơn điệu để đo khoảng thời gian. |

Người 3 còn chuẩn bị [cấu hình mẫu](../config/) và dùng [logger.c](../src/common/logger.c) để ghi sự kiện theo thiết bị vào `logs/<id>.log`.

## Quy tắc vận hành

Thiết bị khởi động ở trạng thái tắt nguồn. Server gọi `device_logic_update` mỗi giây để kiểm tra lịch và thời lượng. Máy tưới và máy bón chỉ xét ngưỡng khi nhận **mẫu mới**.

| Thiết bị | Điều kiện và hành động |
|---|---|
| Cảm biến | Bật nguồn thì đo ngay. Chu kỳ tiếp theo từ 1 đến 10 phút. Khi tắt nguồn, `SENSOR_DATA_VALID=NO` và các giá trị đo hiện `-`. |
| Máy tưới | Mẫu mới có độ ẩm dưới `HMIN` thì bật bơm, từ `HMAX` trở lên thì dừng. Đến giờ tưới, chỉ bật khi có mẫu còn hạn và độ ẩm **≤ HMAX**. Bơm tự dừng sau `WATER_DURATION_SEC`. |
| Máy bón | Chỉ cần một trong N, P, K dưới ngưỡng tương ứng. Một chu kỳ kéo dài 5 giây, sau đó máy nghỉ 60 giây. |
| Đèn | Nếu `SCHEDULE_ENABLED=ON`, bật từ giờ bắt đầu đến trước giờ kết thúc. Hỗ trợ lịch qua nửa đêm như `22:00-06:00`. |

Khi nguồn bật, một lệnh `MANUAL` thành công được ưu tiên trong 60 giây. Bộ đếm thời lượng bơm và chu kỳ bón vẫn chạy trong khoảng này.

## Ví dụ tính tác động lên đất

Với [sensor_demo.conf](../config/sensor_demo.conf), độ ẩm ban đầu là 25%, N/P/K là 15/10/20 mg/kg. Controller chuyển tổng thời gian tưới và tổng lượng phân đã bón về cảm biến. Trong cùng lần chạy của thiết bị, cảm biến chỉ cộng phần tăng thêm.

- **Nước.** Bơm chạy 10 giây, mỗi giây tăng 5 điểm phần trăm. Độ ẩm đạt `25 + 10 × 5 = 75%`.
- **Phân.** Nồng độ 2,5 g/L nhân với 5 L cho 12,5 g. Theo mô hình, mỗi chất tăng `12,5 × 20% × 1.000 / 100 = 25 mg/kg`. N/P/K đạt 40/35/45 mg/kg.
- **Mẫu tiếp theo.** Mô phỏng thêm dao động tối đa 2 điểm phần trăm độ ẩm và 1 mg/kg cho mỗi chất. Khi tổng thời gian tưới vẫn là 10 giây, phần tăng thêm bằng 0.

## Phối hợp và kiểm tra

- **Với Người 1**, thống nhất [device_logic.h](../include/device_logic.h) và mã trả về. Nếu lưu tham số thất bại, kiểm tra giá trị cũ được khôi phục.
- **Với Người 2**, dùng [sensor_snapshot.h](../include/sensor_snapshot.h) kiểm tra đúng nguồn và tuổi dưới 660 giây. Mẫu lặp vẫn được xác nhận nhưng chỉ mẫu mới có thể kích hoạt thêm một chu kỳ.
- Dùng [bộ test Device Logic](../test/test_device_logic.c) với đồng hồ giả để kiểm tra các ngưỡng, lịch, mẫu hết hạn và lệnh tay. **Chạy trong thư mục tạm** theo [hướng dẫn kiểm thử](../README.md#kiểm-thử) vì chương trình test dọn cả `data/` trong thư mục làm việc.

[Báo cáo và giao thức chung](00_Bao_cao_Smart_Garden.md) · [Kịch bản demo](demo/demo.md)
