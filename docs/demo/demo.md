# KỊCH BẢN DEMO TOÀN DIỆN HỆ THỐNG SMART GARDEN

Tài liệu hướng dẫn chi tiết các bước demo trực tiếp hệ thống **Smart Garden** (`device_simulator` và `garden_client`), bao phủ trọn vẹn **15 tiêu chí chấm điểm (tổng 20 điểm)** cùng 4 kịch bản từ cơ bản, đa thiết bị, trùng thiết bị cho tới kiểm thử lỗi nhập sai.

---

## Phần 0: Bảng đối chiếu 15 Tiêu chí Chấm điểm & Cơ chế Xác thực

### 0.1. Bảng đối chiếu 15 tiêu chí nghiệm thu (20 điểm)

| STT | Tiêu chí chấm điểm | Điểm | Vị trí thực hiện trong Demo |
|---:|---|---:|---|
| 1 | Xử lý truyền dòng (TCP framing, không dính/cắt gói) | 1 | Xuyên suốt Kịch bản 1–4 & kiểm thử frame lỗi Kịch bản 4 |
| 2 | Cài đặt cơ chế vào/ra socket trên server (UDP + TCP thread pool) | 2 | Xuyên suốt Kịch bản 1–4 (đa tiến trình & đa client) |
| 3 | Xác thực truy cập điều khiển (`HELLO`, `AUTH_OK`/`AUTH_FAIL`, token) | 1 | Kịch bản 1 – Bước 3 (thử mật khẩu sai & đúng) |
| 4 | Khởi tạo các thông số cho thiết bị | 1 | Kịch bản 1 – Bước 4 & Kịch bản 2 – Bước 3 (`GET_INFO` ban đầu) |
| 5 | Quét thiết bị (UDP Broadcast `DISCOVER` & lọc trùng ID) | 2 | Kịch bản 1 (1 thiết bị), Kịch bản 2 (4 loại), Kịch bản 3 (5 cảm biến có trùng ID) |
| 6 | Kết nối thiết bị (TCP connect & quản lý phiên) | 2 | Kịch bản 1–4 (`Log in`, `online`/`offline`, `DEVICE_BUSY`) |
| 7 | Đổi mật khẩu (`CHANGE_PASSWORD` & thu hồi phiên cũ) | 1 | Kịch bản 1 – Bước 3 (mục 7–8) |
| 8 | Điều khiển bật tắt (`CONTROL` `POWER` `ON`/`OFF`) | 1 | Kịch bản 1 – Bước 3 (mục 5) & Kịch bản 2 – Bước 3 |
| 9 | Thiết lập thông số cho bộ phận tưới nước (`IRRIGATION`) | 1 | Kịch bản 2 – Bước 3 (mục 2: `HMIN`, `HMAX`, `WATER_DURATION_SEC`, `SCHEDULE`) |
| 10 | Thiết lập thông số cho bộ phận bón phân (`FERTILIZER`) | 2 | Kịch bản 2 – Bước 3 (mục 3: `NMIN`, `PMIN`, `KMIN`, `CONCENTRATION_G_PER_L`, `VOLUME_L`) |
| 11 | Thiết lập thông số cho đèn quang hợp (`LIGHT`) | 1 | Kịch bản 2 – Bước 3 (mục 4: `POWER_WATT`, `SCHEDULE`, `SCHEDULE_ENABLED`) |
| 12 | Điều khiển trực tiếp bên cạnh lập lịch (`MANUAL`: bơm, bón phân, đèn) | 1 | Kịch bản 2 – Bước 3 (`PUMP_ON`/`PUMP_OFF`, `FERTILIZE`, `LIGHT_ON`/`LIGHT_OFF`) |
| 13 | Lấy thông tin, thông số mỗi loại thiết bị (4 loại) | 2 | Kịch bản 2 – Bước 3 (`GET_INFO` trên đủ 4 thiết bị) |
| 14 | Ghi log hoạt động trên mỗi thiết bị (`logs/<device_id>.log`) | 1 | Kịch bản 1 – Bước 3 (mục 9) & Kịch bản 2 – Bước 4 |
| 15 | Quản lý thông tin vườn cây (`Create`, `Select`, `Rename`, `Add`, `Remove`, `Delete`) | 1 | Kịch bản 1 – Bước 2 & Kịch bản 3 – Bước 2 |

---

### 0.2. Cách nhập mật khẩu và xác thực (`HELLO` & `CHANGE_PASSWORD`)

1. **Mật khẩu mặc định:** Mỗi tiến trình `device_simulator` khởi tạo với mật khẩu mặc định **`123456`** (trừ khi truyền mật khẩu riêng qua tham số khởi động hoặc file `.conf`).
2. **Thao tác đăng nhập (`Log in`):**
   * Tại menu chính của `garden_client`, chọn `5. Manage garden device` $\rightarrow$ chọn số thứ tự thiết bị (trạng thái ban đầu là `offline`).
   * Chọn **`1. Log in`** và nhập mật khẩu tại dòng nhắc `Password:`.
   * **Mật khẩu đúng:** Server trả `AUTH_OK`, cấp `token` gắn với kết nối TCP hiện tại, trạng thái thiết bị chuyển sang `online` và mở menu điều khiển.
   * **Mật khẩu sai:** Server trả `AUTH_FAIL` (`INVALID_CREDENTIALS`), đóng socket TCP và thiết bị giữ trạng thái `offline`.
3. **Thao tác đổi mật khẩu (`CHANGE_PASSWORD`):**
   * Khi thiết bị đang `online`, chọn chức năng đổi mật khẩu, nhập **mật khẩu cũ** và **mật khẩu mới**.
   * Server kiểm tra mật khẩu cũ, cập nhật mật khẩu mới, **thu hồi ngay token hiện tại** và đóng phiên TCP (client đưa thiết bị về `offline`). Lần kết nối tiếp theo bắt buộc phải đăng nhập bằng **mật khẩu mới**.

---

### 0.3. Dọn dẹp trạng thái cũ trước khi bắt đầu Demo

1. Dừng mọi tiến trình thiết bị cũ nếu còn chạy và đảm bảo thư mục `logs/` tồn tại:
   ```bash
   pkill -f device_simulator || true
   mkdir -p logs
   ```
2. Mở `./garden_client`: nếu vẫn còn các khu vườn lưu từ lần chạy trước, chọn `2. Select garden` $\rightarrow$ `8. Delete garden` để xóa sạch trước khi chạy Kịch bản 1 (tránh gặp thông báo `Garden update: File exists` khi thêm lại thiết bị).

---

## Kịch bản 1: Demo 1 cảm biến (`DEV-S01`) — Xác thực, Cấu hình & Đổi mật khẩu

**Mục tiêu:** Kiểm tra toàn bộ vòng đời kết nối 1 thiết bị: quét UDP, tạo/đổi tên vườn, thêm thiết bị, xác thực mật khẩu sai/đúng, xem thông tin khởi tạo, bật/tắt nguồn, cập nhật tham số, đổi mật khẩu và kiểm tra file log.

### Bước 1: Khởi chạy 1 cảm biến (Terminal 1)
```bash
./device_simulator SENSOR DEV-S01 41001 Soil-Sensor-1 123456
```

### Bước 2: Quét thiết bị và quản lý vườn (Terminal 2)
1. Khởi chạy client:
   ```bash
   ./garden_client
   ```
2. Nhập `3` (**Scan devices**) $\rightarrow$ xác nhận hiển thị:
   ```text
   1 device(s) found.
   DEV-S01  <IP>:41001
   ```
3. Nhập `9` (**Inspect discovered device**) $\rightarrow$ nhập `1` để xem loại `SENSOR`, tên `Soil-Sensor-1`, cổng `41001`, sau đó nhập `0` quay lại.
4. Nhập `1` (**Create garden**) $\rightarrow$ đặt tên `vuon-1` $\rightarrow$ thấy `Garden saved.`.
5. Nhập `6` (**Rename garden**) $\rightarrow$ đổi tên thành `vuon-chinh` để kiểm tra cập nhật thông tin vườn.
6. Nhập `4` (**Add discovered device**) $\rightarrow$ nhập `1` (`DEV-S01`) $\rightarrow$ thấy `Garden saved.`.

### Bước 3: Thử mật khẩu sai, đăng nhập đúng, thao tác & đổi mật khẩu
1. Nhập `5` (**Manage garden device**) $\rightarrow$ nhập `1` (`DEV-S01`).
2. Nhập `1` (**Log in**) $\rightarrow$ nhập mật khẩu sai `000000`:
   * **Kết quả mong đợi:** Server từ chối (`AUTH_FAIL`), client thông báo lỗi xác thực và giữ trạng thái `offline`.
3. Nhập `1` (**Log in**) $\rightarrow$ nhập mật khẩu đúng `123456`:
   * **Kết quả mong đợi:** Xác thực thành công (`AUTH_OK`), trạng thái chuyển sang `online`.
4. Chọn **Get info (`GET_INFO`)**:
   * **Kết quả mong đợi:** Hiển thị các thông số khởi tạo mặc định của cảm biến (`POWER`, `HUMIDITY`, `N`, `P`, `K`, `SAMPLE_INTERVAL_MIN`, `SENSOR_DATA_VALID`).
5. Chọn **Control (`CONTROL`)** $\rightarrow$ `POWER` $\rightarrow$ `ON` (sau đó thử tắt `OFF` rồi bật lại `ON`) và gọi **Get info**:
   * **Kết quả mong đợi:** Trạng thái `POWER` thay đổi tương ứng (`ON`/`OFF`).
6. Chọn **Set parameter (`SET_PARAM`)** $\rightarrow$ `SAMPLE_INTERVAL_MIN` $\rightarrow$ nhập `2`, sau đó gọi **Get info**:
   * **Kết quả mong đợi:** Xác nhận `SAMPLE_INTERVAL_MIN=2`.
7. Chọn **Change password (`CHANGE_PASSWORD`)** $\rightarrow$ nhập mật khẩu cũ `123456` $\rightarrow$ nhập mật khẩu mới `654321`:
   * **Kết quả mong đợi:** Server trả `PASSWORD_CHANGED` và ngắt phiên cũ; thiết bị chuyển về `offline`.
8. Thử `1. Log in` lại bằng mật khẩu cũ `123456` (**bị từ chối**), sau đó `1. Log in` bằng mật khẩu mới `654321` (**đăng nhập thành công**).
9. Thoát về menu chính (`0`), thoát client (`0`), kiểm tra file log tại Terminal 1:
   ```bash
   cat logs/DEV-S01.log
   ```
   * **Kết quả mong đợi:** Ghi đầy đủ sự kiện khởi động, xác thực thất bại/thành công, đổi tham số, đổi mật khẩu (không lưu mật khẩu thô hay token). Dừng Terminal 1 (`Ctrl+C`).

---

## Kịch bản 2: Demo đủ 4 loại thiết bị (Sensor, Irrigation, Fertilizer, Light)

**Mục tiêu:** Demo đầy đủ 4 loại thiết bị hoạt động đồng thời: lấy thông tin (`GET_INFO`), thiết lập thông số đặc thù (`SET_PARAM`) cho tưới nước, bón phân, đèn quang hợp và điều khiển trực tiếp (`MANUAL`) bên cạnh cơ chế lập lịch.

### Bước 1: Mở 4 terminal chạy đồng thời 4 loại thiết bị
* **Terminal 1 (Sensor — cổng `41001`):**
  ```bash
  ./device_simulator SENSOR DEV-S01 41001 Soil-Sensor 123456
  ```
* **Terminal 2 (Irrigation — cổng `41002`):**
  ```bash
  ./device_simulator IRRIGATION DEV-I01 41002 Water-Pump 123456
  ```
* **Terminal 3 (Fertilizer — cổng `41003`):**
  ```bash
  ./device_simulator FERTILIZER DEV-F01 41003 NPK-Feeder 123456
  ```
* **Terminal 4 (Light — cổng `41004`):**
  ```bash
  ./device_simulator LIGHT DEV-L01 41004 Grow-Light 123456
  ```

### Bước 2: Quét và thêm đủ 4 thiết bị vào cùng 1 vườn (Terminal 5)
1. Mở `./garden_client` (xóa vườn cũ nếu còn), nhập `3` (**Scan devices**) $\rightarrow$ phát hiện đủ **4 thiết bị** (`DEV-S01`, `DEV-I01`, `DEV-F01`, `DEV-L01`).
2. Nhập `1` (**Create garden**) $\rightarrow$ đặt tên `vuon-tu-dong`.
3. Lần lượt dùng `4` (**Add discovered device**) để thêm cả 4 thiết bị vào `vuon-tu-dong`.
4. Nhập `5` (**Manage garden device**) $\rightarrow$ kiểm tra danh sách hiển thị đủ 4 thiết bị.

### Bước 3: Lấy thông tin, Cấu hình tham số & Điều khiển trực tiếp (`MANUAL`) từng thiết bị
*(Mật khẩu đăng nhập cho cả 4 thiết bị là `123456`; bật `POWER=ON` trước khi gửi lệnh `MANUAL`)*

1. **Trên Sensor (`DEV-S01`):**
   * `Log in` (`123456`) $\rightarrow$ bật `CONTROL` `POWER=ON` $\rightarrow$ gọi `GET_INFO` kiểm tra các chỉ số độ ẩm đất `HUMIDITY` và dinh dưỡng `N`, `P`, `K`.
2. **Trên Irrigation (`DEV-I01`):**
   * `Log in` (`123456`) $\rightarrow$ `GET_INFO` xem thông số khởi tạo.
   * **Thiết lập thông số tưới nước (`SET_PARAM`):**
     * `HMIN` = `35`
     * `HMAX` = `75`
     * `WATER_DURATION_SEC` = `15`
     * `SCHEDULE` = `06:30,18:00`
   * **Điều khiển trực tiếp (`MANUAL`):**
     * Bật nguồn `CONTROL` `POWER=ON`.
     * Gửi `MANUAL` $\rightarrow$ `PUMP_ON` $\rightarrow$ gọi `GET_INFO` thấy bơm đang bật (`ON`).
     * Gửi `MANUAL` $\rightarrow$ `PUMP_OFF` $\rightarrow$ gọi `GET_INFO` thấy bơm đã tắt (`OFF`).
3. **Trên Fertilizer (`DEV-F01`):**
   * `Log in` (`123456`) $\rightarrow$ `GET_INFO` xem thông số khởi tạo.
   * **Thiết lập thông số bón phân (`SET_PARAM`):**
     * `NMIN` = `25`
     * `PMIN` = `20`
     * `KMIN` = `30`
     * `CONCENTRATION_G_PER_L` = `3.0`
     * `VOLUME_L` = `4.0`
   * **Điều khiển trực tiếp (`MANUAL`):**
     * Bật nguồn `CONTROL` `POWER=ON`.
     * Gửi `MANUAL` $\rightarrow$ `FERTILIZE` $\rightarrow$ gọi `GET_INFO` kiểm tra trạng thái chu kỳ bón phân đang hoạt động.
4. **Trên Light (`DEV-L01`):**
   * `Log in` (`123456`) $\rightarrow$ `GET_INFO` xem thông số khởi tạo.
   * **Thiết lập thông số đèn quang hợp (`SET_PARAM`):**
     * `POWER_WATT` = `120`
     * `SCHEDULE` = `18:00-22:30`
     * `SCHEDULE_ENABLED` = `ON`
   * **Điều khiển trực tiếp (`MANUAL`):**
     * Bật nguồn `CONTROL` `POWER=ON`.
     * Gửi `MANUAL` $\rightarrow$ `LIGHT_ON` $\rightarrow$ gọi `GET_INFO` thấy đèn sáng (`ON`, ghi đè lịch trong 60 giây).
     * Gửi `MANUAL` $\rightarrow$ `LIGHT_OFF` $\rightarrow$ gọi `GET_INFO` thấy đèn tắt (`OFF`).

### Bước 4: Kiểm tra log hoạt động của từng thiết bị
```bash
ls -la logs/
cat logs/DEV-I01.log logs/DEV-F01.log logs/DEV-L01.log
```
* **Kết quả mong đợi:** Mỗi thiết bị có file log riêng ghi nhận đầy đủ các thao tác `SET_PARAM`, `CONTROL`, `MANUAL`. Dừng cả 4 tiến trình (`Ctrl+C`).

---

## Kịch bản 3: Demo 5 cảm biến có trùng `DEVICE_ID` (truyền ID & Port cá nhân)

**Mục tiêu:** Chứng minh khả năng chạy nhiều thiết bị cùng loại (`SENSOR`) với ID và cổng TCP cá nhân, cơ chế lọc trùng `device_id` khi quét UDP và nghiệp vụ quản lý nhiều vườn cây.

### Bước 1: Mở 5 terminal chạy 5 cảm biến (4 ID riêng + 1 tiến trình trùng `DEV-S01` ở port `41008`)
* **Terminal 1:** `./device_simulator SENSOR DEV-S01 41001 Sensor-1 123456`
* **Terminal 2:** `./device_simulator SENSOR DEV-S02 41005 Sensor-2 123456`
* **Terminal 3:** `./device_simulator SENSOR DEV-S03 41006 Sensor-3 123456`
* **Terminal 4:** `./device_simulator SENSOR DEV-S04 41007 Sensor-4 123456`
* **Terminal 5 (trùng ID `DEV-S01`, cổng TCP riêng `41008`):**
  ```bash
  ./device_simulator SENSOR DEV-S01 41008 Sensor-1-Dup 123456
  ```

### Bước 2: Quét thiết bị và kiểm tra quản lý nhiều vườn
1. Mở `./garden_client`, nhập `3` (**Scan devices**):
   * **Kết quả mong đợi:** Dù có **5** tiến trình cảm biến cùng phản hồi UDP `DEVICE|1|...`, client tự động loại bỏ bản ghi trùng `device_id` và chỉ hiển thị **4** thiết bị phân biệt (`DEV-S01`, `DEV-S02`, `DEV-S03`, `DEV-S04`).
2. Tạo `vuon-A` (`1`), thêm `DEV-S01` (`4` $\rightarrow$ chọn mục `DEV-S01`) $\rightarrow$ `Garden saved.`.
3. Thử thêm tiếp `DEV-S02` vào cùng `vuon-A` (`4` $\rightarrow$ chọn mục `DEV-S02`):
   * **Kết quả mong đợi:** Client từ chối vì mỗi vườn chỉ được phép có tối đa 1 Sensor.
4. Tạo `vuon-B` (`1`), thêm `DEV-S02` (`4` $\rightarrow$ chọn mục `DEV-S02`) $\rightarrow$ `Garden saved.`.
5. Dùng `2` (**Select garden**) chuyển về `vuon-A`, dùng `7` (**Remove device**) gỡ `DEV-S01` khỏi `vuon-A`, sau đó tạo `vuon-C` (`1`) và thêm lại `DEV-S01` (`4`) thành công.
6. Dừng cả 5 tiến trình (`Ctrl+C`) và xóa các vườn test bằng `8` (**Delete garden**) nếu cần.

---

## Kịch bản 4: Kiểm thử lỗi do Client nhập/gửi sai (Server vẫn xử lý an toàn)

**Mục tiêu:** Kiểm tra khả năng phòng thủ của server và client khi người dùng nhập sai chỉ số, vi phạm ràng buộc tham số, sai trạng thái thiết bị, tranh chấp phiên điều khiển (`DEVICE_BUSY`) hoặc gửi gói tin sai chuẩn giao thức.

### Bước 1: Khởi chạy 1 thiết bị kiểm thử (Terminal 1)
```bash
./device_simulator IRRIGATION DEV-I01 41002 Irrigation-Test 123456
```

### Bước 2: Thao tác nhập sai trên `garden_client` (Terminal 2)
1. **Nhập sai số thứ tự trên menu:** Tại `4. Add discovered device` (chỉ có 1 thiết bị), nhập `99` hoặc `-1` $\rightarrow$ client từ chối nhẹ nhàng, không crash.
2. **Nhập tham số sai ràng buộc (`INVALID_ARGUMENT`):**
   * `Log in` (`123456`) vào `DEV-I01`.
   * Vào `SET_PARAM` nhập `HMIN` = `90` (lớn hơn `HMAX` = `70`), hoặc `WATER_DURATION_SEC` = `-5` $\rightarrow$ server trả `ERROR|...|INVALID_ARGUMENT|...`, giữ nguyên cấu hình hợp lệ cũ.
3. **Gửi lệnh điều khiển trực tiếp khi đang tắt nguồn (`INVALID_STATE`):**
   * Đặt `CONTROL` `POWER=OFF`, sau đó gửi `MANUAL` `PUMP_ON` $\rightarrow$ server từ chối vì trạng thái thiết bị không hợp lệ khi đang tắt nguồn.
4. **Hai Client cùng kết nối vào 1 thiết bị (`DEVICE_BUSY`):**
   * Giữ phiên đăng nhập đang mở ở **Terminal 2**.
   * Mở **Terminal 3**, chạy `./garden_client` thứ hai, quét/thêm `DEV-I01` và bấm `1. Log in` với mật khẩu đúng `123456` $\rightarrow$ server trả `ERROR|0|DEVICE_BUSY|...` và đóng socket Terminal 3; phiên ở Terminal 2 vẫn hoạt động bình thường.

### Bước 3: Gửi frame TCP sai chuẩn giao thức trực tiếp tới Server (Terminal 3)
```bash
python3 - << 'EOF'
import socket, struct

def send_raw(text):
    s = socket.create_connection(("127.0.0.1", 41002), timeout=3)
    data = text.encode("ascii")
    s.sendall(struct.pack("!I", len(data)) + data)
    hdr = s.recv(4)
    if not hdr:
        s.close()
        return "<CLOSED>"
    n = struct.unpack("!I", hdr)[0]
    out = s.recv(n).decode("ascii", errors="replace")
    s.close()
    return out

print("1. Gui lenh truoc HELLO:", send_raw("GET_INFO|2|FAKE_TOKEN"))
print("2. Sai protocol version:", send_raw("HELLO|99|APP-TEST|123456"))

s3 = socket.create_connection(("127.0.0.1", 41002), timeout=3)
s3.sendall(struct.pack("!I", 999999))
print("3. Frame vuot qua 4096 bytes:", s3.recv(16))
s3.close()
EOF
```
* **Kết quả mong đợi:** Server trả mã lỗi chuẩn (`BAD_FORMAT`, `UNSUPPORTED_VERSION`) hoặc đóng kết nối an toàn khi kích thước frame vượt ngưỡng, ghi nhận vào log và tiến trình thiết bị ở Terminal 1 vẫn chạy ổn định.