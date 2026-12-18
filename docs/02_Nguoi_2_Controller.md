# Người 2 | Controller và quản lý vườn

**Nhiệm vụ** của Người 2 là xây dựng `garden_client`. Người dùng chọn vườn, thêm thiết bị và điều khiển qua menu. Trong lúc đó, Controller duy trì các phiên đã đăng nhập và chuyển dữ liệu giữa các thiết bị cùng vườn.

## Các phần phụ trách

| Mã nguồn trong [src/client/](../src/client/) | Công việc |
|---|---|
| `main.c`, `cli.c`, `app_identity.c` | Khởi động ứng dụng, tạo hoặc đọc `data/app_id.conf`, hiển thị menu và xử lý lựa chọn. |
| `garden.c`, `storage.c` | Tạo, chọn, đổi tên, xóa vườn và quản lý danh sách thiết bị. Lưu vào `data/gardens.dat`. |
| `discovery_client.c` | Quét UDP, lọc ID trùng và lấy IP của bên gửi. Khi quét lại, cập nhật địa chỉ thiết bị đang ngoại tuyến nếu ID và loại khớp. |
| `device_manager.c`, `tcp_client.c` | Quản lý phiên theo ID thiết bị, đăng nhập, kiểm tra mã phản hồi, duy trì kết nối và xử lý mất phiên. |
| `device_menu.c`, `command_handler.c` | Hiển thị lệnh theo loại thiết bị, kiểm tra giá trị nhập, gửi yêu cầu và giải thích phản hồi. |
| `sensor_relay.c` | Chuyển mẫu đo tới máy tưới và máy bón, rồi chuyển kết quả hoạt động của hai máy về cảm biến. |

## Quản lý vườn và phiên

- Controller hỗ trợ tối đa **50 vườn**, mỗi vườn tối đa **100 thiết bị**. Khi thêm thiết bị, kiểm tra trùng ID trong toàn bộ danh sách và giới hạn một cảm biến mỗi vườn.
- Khi lưu, Controller khóa file, kiểm tra xem tiến trình khác đã cập nhật dữ liệu chưa, ghi bản mới vào file tạm rồi đổi tên. Nếu bản trên đĩa đã thay đổi, ứng dụng yêu cầu người dùng thử lại.
- Mỗi thiết bị có một phiên TCP riêng. Chọn `0. Back` trong menu thiết bị hoặc chuyển vườn vẫn giữ phiên. Chọn `1. Disconnect`, đổi mật khẩu thành công hoặc mất kết nối sẽ kết thúc phiên.
- Menu và luồng nền dùng chung khóa của từng phiên để gửi lần lượt từng yêu cầu. Sau khoảng 20 giây không có yêu cầu, Controller gửi `GET_INFO` để duy trì kết nối.

## Chuyển dữ liệu hai chiều

Khoảng 5 giây một lần, Controller duyệt **mọi vườn** có cảm biến đang kết nối. Trong mỗi lượt, Controller chuyển kết quả hoạt động về cảm biến trước khi đọc mẫu để gửi cho hai máy.

| Đích nhận | Khóa trong `SET_PARAM` | Ví dụ giá trị và ý nghĩa |
|---|---|---|
| Cảm biến | `WATER_APPLIED` | `DEV-I01,fa01,10` — máy tưới đã chạy tổng cộng 10 giây trong lần chạy `fa01`. |
| Cảm biến | `FERTILIZER_APPLIED` | `DEV-F01,bc02,12.5` — máy đã bón tổng cộng 12,5 g trong lần chạy `bc02`. |
| Máy tưới | `SENSOR_SAMPLE` | `DEV-S01,ab12.1,5,25` — mẫu `ab12.1` có tuổi 5 giây và độ ẩm 25%. |
| Máy bón | `SENSOR_SAMPLE` | `DEV-S01,ab12.1,5,15,10,20` — cùng mẫu, N/P/K là 15/10/20 mg/kg. |

Controller kiểm tra `SENSOR_DATA_VALID=YES`, ID mẫu, tuổi và miền giá trị. Trước khi gửi, Controller cộng thời gian chờ vào tuổi mẫu và bỏ qua mẫu từ 660 giây trở lên.

Mỗi máy xác nhận riêng bằng `SAMPLE_ACCEPTED`. Nếu máy tưới đã xác nhận còn máy bón mất kết nối, khi đăng nhập lại máy bón, Controller có thể gửi lại mẫu hiện tại còn hạn cho riêng máy bón.

## Phối hợp và kiểm tra

1. **Với Người 1**, thử quét, đăng nhập, đổi mật khẩu và đọc `INFO` theo [giao thức chung](00_Bao_cao_Smart_Garden.md). Kiểm tra ID và loại thiết bị trả về trong `AUTH_OK`.
2. **Với Người 3**, khớp `SENSOR_SOURCE_ID` với ID cảm biến, bật hai máy trước cảm biến rồi theo dõi cả hai chiều trong [kịch bản 5](demo/demo.md).
3. Trên Linux, dừng các thiết bị demo đang dùng UDP 37020 rồi chạy `make test_client`. [Bộ test Controller](../test/test_controller.c) kiểm tra 29 tình huống, gồm nhiều vườn, mất xác nhận, đổi địa chỉ và hai Controller cùng sửa danh sách.
