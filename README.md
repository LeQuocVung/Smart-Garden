# Smart Garden

Smart Garden mô phỏng vườn gồm cảm biến, thiết bị tưới, thiết bị bón phân và đèn. `device_simulator` chạy một thiết bị mỗi tiến trình. `garden_client` quản lý vườn, tìm thiết bị qua UDP và điều khiển qua TCP.

## Build trên Linux

Cần GCC và Make. Chạy `make` ở thư mục gốc để build cả hai chương trình.

```sh
make
```

## Chạy thử

Ở terminal thứ nhất, khởi động một cảm biến mẫu.

```sh
./device_simulator SENSOR DEV-S01 41001 Soil-Sensor 123456
```

Ở terminal thứ hai, chạy Controller. Tạo hoặc chọn vườn, quét thiết bị, thêm `DEV-S01` vào vườn rồi đăng nhập bằng mật khẩu mẫu `123456`.

```sh
./garden_client
```

Tham số mẫu của các loại thiết bị nằm trong [`config/`](config/). Để thử chế độ tự động, chạy thiết bị bằng file cấu hình, ví dụ `./device_simulator config/irrigation.conf`. `SENSOR_SOURCE_ID` của máy tưới và máy bón phân phải là ID cảm biến cùng vườn (file mẫu dùng `DEV-S01`). Xem [kịch bản demo](docs/demo/demo.md) để thử các luồng điều khiển và cấu hình.

## Kiểm thử

```sh
make test
make test_client
```

`make test` chạy bộ test Device Logic. `make test_client` chạy bộ test Controller (`test/test_controller.c`, khoảng 3 phút), dùng `garden_client` đã build và các thiết bị giả lập riêng, nên hãy dừng demo đang dùng cổng UDP 37020 trước khi chạy.
