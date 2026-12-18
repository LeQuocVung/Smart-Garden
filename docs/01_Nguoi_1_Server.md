# Người 1 | Server, giao thức và xác thực

**Nhiệm vụ** của Người 1 là giúp Controller tìm đúng thiết bị, mở phiên điều khiển và nhận đúng phản hồi. Phần này nằm trong `device_simulator` và thư viện truyền tin dùng chung.

## Các phần phụ trách

| Mã nguồn | Công việc |
|---|---|
| [device_simulator_main.c](../src/device_simulator_main.c) và [device_server.c](../src/device_server/device_server.c) | Đọc ID, loại, cổng và mật khẩu. Khởi tạo thiết bị, mở TCP, chạy luồng tìm kiếm và luồng cập nhật mỗi giây. |
| [discovery.c](../src/device_server/discovery.c) | Lắng nghe UDP 37020, kiểm tra `DISCOVER` và gửi `DEVICE` về đúng IP và cổng nguồn. |
| [protocol.h](../include/protocol.h), [framing.c](../src/common/framing.c), [parser.c](../src/common/parser.c) | Thống nhất tên lệnh và mã lỗi. Gửi, nhận đủ số byte của từng frame rồi tách và kiểm tra các trường. |
| [worker_pool.c](../src/device_server/worker_pool.c) | Phân kết nối TCP cho 4 luồng xử lý. Hàng đợi chứa tối đa 16 kết nối. Khi hàng đợi đầy, server đóng kết nối mới. |
| [auth.c](../src/device_server/auth.c) và [password_store.c](../src/device_server/password_store.c) | Kiểm tra mật khẩu, tạo token từ 32 byte ngẫu nhiên, gắn token với socket và lưu mật khẩu khi đổi. |
| [dispatcher.c](../src/device_server/dispatcher.c) | Kiểm tra token, chọn hàm nghiệp vụ, chuyển kết quả thành `INFO`, `OK` hoặc `ERROR` kèm mã yêu cầu. |
| [Makefile](../Makefile) | Ghép các module thành hai chương trình và cung cấp các lệnh build, test. |

## Một kết nối được xử lý thế nào?

1. Sau `accept`, một luồng nhận socket và chờ `HELLO`. Hạn chờ I/O lúc đăng nhập là 5 giây. Mỗi thiết bị cho phép một phiên đã xác thực. Một Controller khác đăng nhập cùng lúc sẽ nhận `DEVICE_BUSY`.
2. Sau khi đăng nhập, server chờ bản tin tiếp theo tối đa 60 giây cho mỗi thao tác nhận. Nếu nhận thiếu dữ liệu, `recv_all` đọc tiếp đến khi đủ độ dài yêu cầu hoặc gặp lỗi.
3. Với `SET_PARAM` mang khóa `SENSOR_SAMPLE`, parser kiểm tra số trường theo loại đích. Dispatcher gọi `device_logic_apply_snapshot` và trả `SAMPLE_ACCEPTED` khi xử lý thành công.
4. Khi đổi mật khẩu, server lưu vào `data/devices/<id>/password.conf` trước khi thu hồi phiên. Nếu ghi thất bại, mật khẩu cũ và phiên hiện tại vẫn có hiệu lực. Nếu thành công, server trả `PASSWORD_CHANGED` rồi đóng kết nối.

## Phối hợp và kiểm tra

- **Với Người 2**, đối chiếu từng bản tin với [giao thức chung](00_Bao_cao_Smart_Garden.md). Kiểm tra đăng nhập sai, đăng nhập đồng thời và đăng nhập lại bằng mật khẩu mới sau khi khởi động lại thiết bị.
- **Với Người 3**, gọi các hàm trong [device_logic.h](../include/device_logic.h). Phân biệt `INVALID_ARGUMENT` khi giá trị sai với `INVALID_STATE` khi trạng thái hiện tại cản trở thao tác, ví dụ bón phân lúc máy đang nghỉ.
- **Kiểm thử truyền tin** bằng các file `test_framing.c`, `test_parser.c`, `test_discovery.c`, `test_worker_pool.c`, `test_auth.c` và `test_dispatcher.c` trong [test/](../test/). [Kịch bản 4](demo/demo.md) dùng `make bad_frames` để thử gửi lệnh trước khi đăng nhập, sai phiên bản và frame quá dài.
