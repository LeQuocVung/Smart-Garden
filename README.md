# Smart Garden

Smart Garden mô phỏng vườn gồm cảm biến, thiết bị tưới, thiết bị bón phân và đèn. `device_simulator` chạy một thiết bị mỗi tiến trình. `garden_client` quản lý vườn, tìm thiết bị qua UDP và điều khiển qua TCP.

[Báo cáo và giao thức](docs/00_Bao_cao_Smart_Garden.md) · [Người 1 — Server](docs/01_Nguoi_1_Server.md) · [Người 2 — Controller](docs/02_Nguoi_2_Controller.md) · [Người 3 — Thiết bị](docs/03_Nguoi_3_Thiet_bi.md)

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

**Bộ test Device Logic xóa `data/` và `test_runtime/` trong thư mục làm việc.** Lệnh `make test` chạy trực tiếp bộ test này. Để giữ dữ liệu vườn, hãy build tại thư mục gốc và chạy bản sao trong thư mục tạm.

```sh
make test_logic &&
work_dir=$(mktemp -d) &&
cp -R test_logic config "$work_dir/" &&
(cd "$work_dir" && ./test_logic)
```

Để chạy bộ test Controller trên Linux, dừng demo đang dùng cổng UDP 37020. Bộ test dùng các thiết bị giả lập riêng và chạy khoảng 3 phút.

```sh
make test_client
```
