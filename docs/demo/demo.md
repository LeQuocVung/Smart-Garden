# KỊCH BẢN DEMO TOÀN DIỆN HỆ THỐNG SMART GARDEN

Tài liệu hướng dẫn chi tiết các bước demo trực tiếp hệ thống **Smart Garden** (`device_simulator` và `garden_client`), bao phủ trọn vẹn **15 tiêu chí chấm điểm (tổng 20 điểm)** cùng 5 kịch bản từ cơ bản, đa thiết bị, trùng thiết bị, kiểm thử lỗi nhập sai cho tới tưới, bón và đèn tự động.

---

## Phần 0: Bảng đối chiếu 15 Tiêu chí Chấm điểm & Cơ chế Xác thực

### 0.1. Bảng đối chiếu 15 tiêu chí nghiệm thu (20 điểm)

| STT | Tiêu chí chấm điểm | Điểm | Vị trí thực hiện trong Demo |
|---:|---|---:|---|
| 1 | Xử lý truyền dòng (TCP framing, không dính/cắt gói) | 1 | Xuyên suốt Kịch bản 1–5 & kiểm thử frame lỗi Kịch bản 4 |
| 2 | Cài đặt cơ chế vào/ra socket trên server (UDP + TCP thread pool) | 2 | Xuyên suốt Kịch bản 1–5 (đa tiến trình & đa client) |
| 3 | Xác thực truy cập điều khiển (`HELLO`, `AUTH_OK`/`AUTH_FAIL`, token) | 1 | Kịch bản 1 – Bước 3 (thử mật khẩu sai & đúng) |
| 4 | Khởi tạo các thông số cho thiết bị | 1 | Kịch bản 1 – Bước 4 & Kịch bản 2 – Bước 3 (`GET_INFO` ban đầu) |
| 5 | Quét thiết bị (UDP Broadcast `DISCOVER` & lọc trùng ID) | 2 | Kịch bản 1 (1 thiết bị), Kịch bản 2 (4 loại), Kịch bản 3 (5 cảm biến có trùng ID) |
| 6 | Kết nối thiết bị (TCP connect & quản lý phiên) | 2 | Kịch bản 1–5 (`Log in`, `connected`/`offline`, `DEVICE_BUSY`) |
| 7 | Đổi mật khẩu (`CHANGE_PASSWORD` & thu hồi phiên cũ) | 1 | Kịch bản 1 – Bước 3 (mục 7–8) |
| 8 | Điều khiển bật tắt (`CONTROL` `POWER` `ON`/`OFF`) | 1 | Kịch bản 1 – Bước 3 (mục 5) & Kịch bản 2 – Bước 3 |
| 9 | Thiết lập thông số cho bộ phận tưới nước (`IRRIGATION`) | 1 | Kịch bản 2 – Bước 3 (mục 2: `HMIN`, `HMAX`, `WATER_DURATION_SEC`, `SCHEDULE`) |
| 10 | Thiết lập thông số cho bộ phận bón phân (`FERTILIZER`) | 2 | Kịch bản 2 – Bước 3 (mục 3: `NMIN`, `PMIN`, `KMIN`, `CONCENTRATION_G_PER_L`, `VOLUME_L`) |
| 11 | Thiết lập thông số cho đèn quang hợp (`LIGHT`) | 1 | Kịch bản 2 – Bước 3 (mục 4: `POWER_WATT`, `SCHEDULE`, `SCHEDULE_ENABLED`) |
| 12 | Điều khiển trực tiếp bên cạnh lập lịch (`MANUAL`: bơm, bón phân, đèn) | 1 | Kịch bản 2 – Bước 3 (`PUMP_ON`/`PUMP_OFF`, `FERTILIZE`, `LIGHT_ON`/`LIGHT_OFF`) & Kịch bản 5 – Bước 5 (lệnh tay ghi đè lịch rồi trở lại lịch) |
| 13 | Lấy thông tin, thông số mỗi loại thiết bị (4 loại) | 2 | Kịch bản 2 – Bước 3 (`GET_INFO` trên đủ 4 thiết bị) |
| 14 | Ghi log hoạt động trên mỗi thiết bị (`logs/<device_id>.log`) | 1 | Kịch bản 1 – Bước 3 (mục 9) & Kịch bản 2 – Bước 4 |
| 15 | Quản lý thông tin vườn cây (`Create`, `Select`, `Rename`, `Add`, `Remove`, `Delete`) | 1 | Kịch bản 1 – Bước 2 & Kịch bản 3 – Bước 2 |

---

### 0.2. Phím trong menu

Mọi menu đều chọn bằng số, bắt đầu từ `1`, và `0` để quay lại. Cùng một số có ý nghĩa khác nhau ở mỗi menu, nên xem dòng ngay trên menu để biết mình đang ở đâu: `Garden: ...` là menu vườn, `DEV-...  IP:cổng  connected` là menu thiết bị.

| Phím trong menu thiết bị | Chức năng | Lệnh gửi đi |
|---|---|---|
| `1` (khi `offline`) | Log in | `HELLO` |
| `1` (khi `connected`) | Disconnect | |
| `2` | Info | `GET_INFO` |
| `3` / `4` | Power on / Power off | `CONTROL` `POWER` `ON` / `OFF` |
| `5` | Configure | `SET_PARAM` |
| `6` | Change password | `CHANGE_PASSWORD` |
| `7` | Manual control (Sensor không có) | `MANUAL` |
| `0` | Quay lại | |

---

### 0.3. Cách nhập mật khẩu và xác thực (`HELLO` & `CHANGE_PASSWORD`)

1. **Mật khẩu mặc định:** Mỗi tiến trình `device_simulator` khởi tạo với mật khẩu mặc định **`123456`** (trừ khi truyền mật khẩu riêng qua tham số khởi động hoặc file `.conf`). Nếu thiết bị đã từng đổi mật khẩu, mật khẩu lưu trong `data/devices/<device_id>/password.conf` được ưu tiên hơn cả hai cách trên.
2. **Thao tác đăng nhập (`Log in`):**
   * Tại menu chính của `garden_client`, chọn `5. Manage garden device` $\rightarrow$ chọn số thứ tự thiết bị (trạng thái ban đầu là `offline`).
   * Chọn **`1. Log in`** và nhập mật khẩu tại dòng nhắc `Password:`.
   * **Mật khẩu đúng:** Server trả `AUTH_OK`, cấp `token` gắn với kết nối TCP hiện tại, trạng thái thiết bị chuyển sang `connected` và mở menu điều khiển.
   * **Mật khẩu sai:** Server trả `AUTH_FAIL` (`INVALID_CREDENTIALS`), đóng socket TCP và thiết bị giữ trạng thái `offline`.
3. **Thao tác đổi mật khẩu (`CHANGE_PASSWORD`):**
   * Khi thiết bị đang `connected`, chọn chức năng đổi mật khẩu, nhập **mật khẩu cũ**, **mật khẩu mới** và nhập lại mật khẩu mới để xác nhận.
   * Server kiểm tra mật khẩu cũ, cập nhật mật khẩu mới, **thu hồi ngay token hiện tại** và đóng phiên TCP (client đưa thiết bị về `offline`). Lần kết nối tiếp theo bắt buộc phải đăng nhập bằng **mật khẩu mới**.
   * Mật khẩu mới được lưu vào file riêng của thiết bị nên vẫn còn hiệu lực sau khi khởi động lại. Muốn trở về mật khẩu ban đầu, dừng thiết bị rồi xóa file `password.conf` đó.

---

### 0.4. Build và dọn dẹp trạng thái cũ trước khi bắt đầu Demo

Mỗi kịch bản đều bắt đầu bằng **Bước 0: Dọn dữ liệu của kịch bản trước**. Bước này build lại chương trình bằng `make` rồi xóa vườn, mật khẩu, tham số và log của lần chạy trước. Chạy đúng bước đó trước khi khởi động thiết bị.

---

## Kịch bản 1: Demo 1 cảm biến (`DEV-S01`) — Xác thực, Cấu hình & Đổi mật khẩu

**Mục tiêu:** Kiểm tra toàn bộ vòng đời kết nối 1 thiết bị: quét UDP, tạo/đổi tên vườn, thêm thiết bị, xác thực mật khẩu sai/đúng, xem thông tin khởi tạo, bật/tắt nguồn, cập nhật tham số, đổi mật khẩu và kiểm tra file log.

### Bước 0: Dọn dữ liệu của kịch bản trước
Thoát mọi `garden_client` còn mở (nhập `0` đến khi thoát) và dừng mọi thiết bị (`Ctrl+C`) ở các terminal cũ, rồi chạy ở thư mục gốc của dự án:
```bash
make
pkill -f device_simulator || true
rm -rf data/devices data/gardens.dat logs/*.log
mkdir -p logs
```
`make` build lại `garden_client` và `device_simulator` nếu code vừa thay đổi (ví dụ sau khi `git pull`); không build lại thì vẫn chạy chương trình cũ. Các lệnh còn lại xóa vườn đã lưu (`data/gardens.dat`), tham số và mật khẩu đã đổi của thiết bị (`data/devices/`) và log cũ, nên kịch bản bắt đầu như lần chạy đầu tiên. App ID trong `data/app_id.conf` được giữ lại.

### Bước 1: Khởi chạy 1 cảm biến (Terminal 1)
```bash
./device_simulator SENSOR DEV-S01 41001 Soil-Sensor-1 123456
```

### Bước 2: Quét thiết bị và quản lý vườn (Terminal 2)
1. Khởi chạy client:
   ```bash
   ./garden_client
   ```
   Dòng đầu `Garden Controller  APP-...` là ID ngẫu nhiên của ứng dụng, sinh ở lần chạy đầu và lưu trong `data/app_id.conf` (lần chạy sau giữ nguyên ID này).
2. Nhập `3` (**Scan devices**) $\rightarrow$ xác nhận hiển thị:
   ```text
   1 device(s) found.
   DEV-S01  SENSOR  <IP>:41001
   ```
3. Nhập `9` (**Inspect discovered device**) $\rightarrow$ nhập `1` để xem loại `SENSOR`, tên `Soil-Sensor-1`, cổng `41001`, sau đó nhập `0` quay lại.
4. Nhập `1` (**Create garden**) $\rightarrow$ đặt tên `vuon-1` $\rightarrow$ thấy `Garden saved.`.
5. Nhập `6` (**Rename garden**) $\rightarrow$ đổi tên thành `vuon-chinh` để kiểm tra cập nhật thông tin vườn.
6. Nhập `4` (**Add discovered device**) $\rightarrow$ nhập `1` (`DEV-S01`) $\rightarrow$ thấy `Garden saved.`.

### Bước 3: Thử mật khẩu sai, đăng nhập đúng, thao tác & đổi mật khẩu
1. Nhập `5` (**Manage garden device**) $\rightarrow$ nhập `1` (`DEV-S01`).
2. Nhập `1` (**Log in**) $\rightarrow$ nhập mật khẩu sai `000000`:
   * **Kết quả mong đợi:** Server từ chối (`AUTH_FAIL`), client hiện `Login rejected: wrong password` và giữ trạng thái `offline`.
3. Nhập `1` (**Log in**) $\rightarrow$ nhập mật khẩu đúng `123456`:
   * **Kết quả mong đợi:** Xác thực thành công (`AUTH_OK`), trạng thái chuyển sang `connected`.
4. Nhập `2` (**Info**, lệnh `GET_INFO`):
   * **Kết quả mong đợi:** Hiển thị các thông số khởi tạo mặc định của cảm biến (`POWER`, `HUMIDITY`, `N`, `P`, `K`, `SAMPLE_INTERVAL_MIN`, `SENSOR_DATA_VALID`).
5. Nhập `3` (**Power on**), sau đó thử `4` (**Power off**) rồi bật lại `3. Power on`, mỗi lần nhập `2. Info` để xem:
   * **Kết quả mong đợi:** Trạng thái `POWER` thay đổi tương ứng (`ON`/`OFF`).
6. Nhập `5` (**Configure**, lệnh `SET_PARAM`) $\rightarrow$ chọn `SAMPLE_INTERVAL_MIN` $\rightarrow$ nhập `2`, sau đó nhập `2. Info`:
   * **Kết quả mong đợi:** Xác nhận `SAMPLE_INTERVAL_MIN=2`.
7. Nhập `6` (**Change password**, lệnh `CHANGE_PASSWORD`). Client hỏi mật khẩu hiện tại trước và **kiểm tra ngay**, đúng thì mới hỏi mật khẩu mới:
   * Thử nhập sai `111111` tại `Current password:` $\rightarrow$ client hiện ngay `Wrong current password.` và **không hỏi mật khẩu mới**, thiết bị vẫn `connected`.
   * Nhập lại `6` $\rightarrow$ `Current password:` nhập `123456` $\rightarrow$ `New password:` nhập `654321` $\rightarrow$ `Confirm:` nhập `654321`.
   * Nếu ô `Confirm:` gõ khác mật khẩu mới, client hiện `Confirmation differs from the new password.` và không đổi gì.
   * **Kết quả mong đợi:** Server trả `PASSWORD_CHANGED` và ngắt phiên cũ; thiết bị chuyển về `offline`.
8. Nhập `1. Log in` đăng nhập lại bằng mật khẩu cũ `123456` (**bị từ chối**), sau đó nhập `1. Log in` với mật khẩu mới `654321` (**đăng nhập thành công**).
9. Thoát về menu chính (`0`), thoát client (`0`), kiểm tra file log tại Terminal 1:
   ```bash
   cat logs/DEV-S01.log
   ```
   * **Kết quả mong đợi:** Ghi đầy đủ sự kiện khởi động, xác thực thất bại/thành công, đổi tham số, đổi mật khẩu (không lưu mật khẩu thô hay token). Dừng Terminal 1 (`Ctrl+C`).
10. **Mật khẩu mới còn hiệu lực sau khi khởi động lại:** **ở Terminal 1 chạy lại đúng lệnh ở Bước 1 trước**, rồi mới mở `./garden_client`, chọn vườn (`2`), vào `5` $\rightarrow$ `DEV-S01` và nhập `1. Log in`:
    * **Kết quả mong đợi:** `123456` bị từ chối (`Login rejected: wrong password`), `654321` đăng nhập thành công.
    * Nếu cả hai mật khẩu đều hiện `Cannot connect...` thì thiết bị chưa chạy lại hoặc đã đổi địa chỉ: kiểm tra Terminal 1, rồi nhập `3` (**Scan devices**) để client tự cập nhật địa chỉ.
11. Thoát client và dừng Terminal 1. Mật khẩu `654321` vẫn được lưu; Bước 0 của kịch bản sau sẽ xóa nó để các thiết bị dùng lại `123456`.

---

## Kịch bản 2: Demo đủ 4 loại thiết bị (Sensor, Irrigation, Fertilizer, Light)

**Mục tiêu:** Demo đầy đủ 4 loại thiết bị hoạt động đồng thời: lấy thông tin (`GET_INFO`), thiết lập thông số đặc thù (`SET_PARAM`) cho tưới nước, bón phân, đèn quang hợp và điều khiển trực tiếp (`MANUAL`) bên cạnh cơ chế lập lịch.

### Bước 0: Dọn dữ liệu của kịch bản trước
Thoát mọi `garden_client` còn mở (nhập `0` đến khi thoát) và dừng mọi thiết bị (`Ctrl+C`) ở các terminal cũ, rồi chạy ở thư mục gốc của dự án:
```bash
make
pkill -f device_simulator || true
rm -rf data/devices data/gardens.dat logs/*.log
mkdir -p logs
```
`make` build lại `garden_client` và `device_simulator` nếu code vừa thay đổi (ví dụ sau khi `git pull`); không build lại thì vẫn chạy chương trình cũ. Các lệnh còn lại xóa vườn đã lưu (`data/gardens.dat`), tham số và mật khẩu đã đổi của thiết bị (`data/devices/`) và log cũ, nên kịch bản bắt đầu như lần chạy đầu tiên. App ID trong `data/app_id.conf` được giữ lại.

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
1. Mở `./garden_client`, nhập `3` (**Scan devices**) $\rightarrow$ phát hiện đủ **4 thiết bị** (`DEV-S01`, `DEV-I01`, `DEV-F01`, `DEV-L01`).
2. Nhập `1` (**Create garden**) $\rightarrow$ đặt tên `vuon-tu-dong`.
3. Lần lượt dùng `4` (**Add discovered device**) để thêm cả 4 thiết bị vào `vuon-tu-dong`.
4. Nhập `5` (**Manage garden device**) $\rightarrow$ kiểm tra danh sách hiển thị đủ 4 thiết bị.

### Bước 3: Lấy thông tin, Cấu hình tham số & Điều khiển trực tiếp (`MANUAL`) từng thiết bị
*(Mật khẩu đăng nhập cho cả 4 thiết bị là `123456`; phải bật nguồn `3. Power on` trước khi dùng `7. Manual control`, nếu không server từ chối với `INVALID_STATE: Power is off, turn it on first`)*

1. **Trên Sensor (`DEV-S01`):**
   * `1. Log in` (`123456`) $\rightarrow$ `3. Power on` bật nguồn $\rightarrow$ `2. Info` kiểm tra các chỉ số độ ẩm đất `HUMIDITY` và dinh dưỡng `N`, `P`, `K`.
2. **Trên Irrigation (`DEV-I01`):**
   * `1. Log in` (`123456`) $\rightarrow$ `2. Info` xem thông số khởi tạo.
   * **Thiết lập thông số tưới nước (`5. Configure`, lệnh `SET_PARAM`):**
     * `HMIN` = `35`
     * `HMAX` = `75`
     * `WATER_DURATION_SEC` = `15`
     * `SCHEDULE` = `06:30,18:00`
   * **Điều khiển trực tiếp (`7. Manual control`, lệnh `MANUAL`):**
     * Nhập `3. Power on` bật nguồn.
     * `7. Manual control` $\rightarrow$ `1. On` (`PUMP_ON`) $\rightarrow$ `2. Info` thấy bơm đang bật (`ON`).
     * `7. Manual control` $\rightarrow$ `2. Off` (`PUMP_OFF`) $\rightarrow$ `2. Info` thấy bơm đã tắt (`OFF`).
3. **Trên Fertilizer (`DEV-F01`):**
   * `1. Log in` (`123456`) $\rightarrow$ `2. Info` xem thông số khởi tạo.
   * **Thiết lập thông số bón phân (`5. Configure`, lệnh `SET_PARAM`):**
     * `NMIN` = `25`
     * `PMIN` = `20`
     * `KMIN` = `30`
     * `CONCENTRATION_G_PER_L` = `3.0`
     * `VOLUME_L` = `4.0`
   * **Điều khiển trực tiếp (`7. Manual control`, lệnh `MANUAL`):**
     * Nhập `3. Power on` bật nguồn.
     * `7. Manual control` $\rightarrow$ `1. Fertilize now` (`FERTILIZE`) $\rightarrow$ `2. Info` thấy `FERTILIZING=YES` (nhập `2. Info` trong vòng 5 giây).
     * Bón xong 5 giây, máy **nghỉ 60 giây** trước lần bón tiếp theo. Bón lại trong lúc nghỉ thì server từ chối: `INVALID_STATE: Resting between cycles, try again in ... s`. Đây là hành vi đúng thiết kế.
4. **Trên Light (`DEV-L01`):**
   * `1. Log in` (`123456`) $\rightarrow$ `2. Info` xem thông số khởi tạo.
   * **Thiết lập thông số đèn quang hợp (`5. Configure`, lệnh `SET_PARAM`):**
     * `POWER_WATT` = `120`
     * `SCHEDULE` = `18:00-22:30`
     * `SCHEDULE_ENABLED` = `ON`
   * **Điều khiển trực tiếp (`7. Manual control`, lệnh `MANUAL`):**
     * Nhập `3. Power on` bật nguồn.
     * `7. Manual control` $\rightarrow$ `1. On` (`LIGHT_ON`) $\rightarrow$ `2. Info` thấy đèn sáng (`ON`, ghi đè lịch trong 60 giây).
     * `7. Manual control` $\rightarrow$ `2. Off` (`LIGHT_OFF`) $\rightarrow$ `2. Info` thấy đèn tắt (`OFF`).

### Bước 4: Kiểm tra log hoạt động của từng thiết bị
```bash
ls -la logs/
cat logs/DEV-I01.log logs/DEV-F01.log logs/DEV-L01.log
```
* **Kết quả mong đợi:** Mỗi thiết bị có file log riêng ghi nhận đầy đủ các thao tác `SET_PARAM`, `CONTROL` (`SET_POWER`), `MANUAL`. Thoát `garden_client` rồi dừng cả 4 tiến trình (`Ctrl+C`).
* Log của `DEV-I01`, `DEV-F01` có thêm dòng `SAMPLE_REJECTED | RELAY | NO_SENSOR_SOURCE_ID`: chạy bằng tham số dòng lệnh thì thiết bị chưa biết cảm biến nguồn nên không nhận mẫu. Phần tự động được demo bằng file cấu hình ở Kịch bản 5.

---

## Kịch bản 3: Demo 5 cảm biến có trùng `DEVICE_ID` (truyền ID & Port cá nhân)

**Mục tiêu:** Chứng minh khả năng chạy nhiều thiết bị cùng loại (`SENSOR`) với ID và cổng TCP cá nhân, cơ chế lọc trùng `device_id` khi quét UDP và nghiệp vụ quản lý nhiều vườn cây.

### Bước 0: Dọn dữ liệu của kịch bản trước
Thoát mọi `garden_client` còn mở (nhập `0` đến khi thoát) và dừng mọi thiết bị (`Ctrl+C`) ở các terminal cũ, rồi chạy ở thư mục gốc của dự án:
```bash
make
pkill -f device_simulator || true
rm -rf data/devices data/gardens.dat logs/*.log
mkdir -p logs
```
`make` build lại `garden_client` và `device_simulator` nếu code vừa thay đổi (ví dụ sau khi `git pull`); không build lại thì vẫn chạy chương trình cũ. Các lệnh còn lại xóa vườn đã lưu (`data/gardens.dat`), tham số và mật khẩu đã đổi của thiết bị (`data/devices/`) và log cũ, nên kịch bản bắt đầu như lần chạy đầu tiên. App ID trong `data/app_id.conf` được giữ lại.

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
   * **Kết quả mong đợi:** Dù có **5** tiến trình cảm biến cùng phản hồi UDP `DEVICE|1|...`, client tự động loại bỏ bản ghi trùng `device_id` và chỉ hiển thị **4** thiết bị phân biệt (`DEV-S01`, `DEV-S02`, `DEV-S03`, `DEV-S04`). `DEV-S01` có thể hiện cổng `41001` hoặc `41008`, tùy tiến trình nào trả lời trước.
2. Tạo `vuon-A` (`1`), thêm `DEV-S01` (`4` $\rightarrow$ chọn mục `DEV-S01`) $\rightarrow$ `Garden saved.`.
3. Thử thêm tiếp `DEV-S02` vào cùng `vuon-A` (`4` $\rightarrow$ chọn mục `DEV-S02`):
   * **Kết quả mong đợi:** Client từ chối vì mỗi vườn chỉ được phép có tối đa 1 Sensor: `This garden already has a sensor. Each garden can have only one.`
4. Tạo `vuon-B` (`1`), thêm `DEV-S02` (`4` $\rightarrow$ chọn mục `DEV-S02`) $\rightarrow$ `Garden saved.`.
5. Dùng `2` (**Select garden**) chuyển về `vuon-A`, dùng `7` (**Remove device**) gỡ `DEV-S01` khỏi `vuon-A`, sau đó tạo `vuon-C` (`1`) và thêm lại `DEV-S01` (`4`) thành công.
6. Thoát client (`0`) và dừng cả 5 tiến trình (`Ctrl+C`).

---

## Kịch bản 4: Kiểm thử lỗi do Client nhập/gửi sai (Server vẫn xử lý an toàn)

**Mục tiêu:** Kiểm tra khả năng phòng thủ của server và client khi người dùng nhập sai chỉ số, vi phạm ràng buộc tham số, sai trạng thái thiết bị, tranh chấp phiên điều khiển (`DEVICE_BUSY`) hoặc gửi gói tin sai chuẩn giao thức.

### Bước 0: Dọn dữ liệu của kịch bản trước
Thoát mọi `garden_client` còn mở (nhập `0` đến khi thoát) và dừng mọi thiết bị (`Ctrl+C`) ở các terminal cũ, rồi chạy ở thư mục gốc của dự án:
```bash
make
pkill -f device_simulator || true
rm -rf data/devices data/gardens.dat logs/*.log
mkdir -p logs
```
`make` build lại `garden_client` và `device_simulator` nếu code vừa thay đổi (ví dụ sau khi `git pull`); không build lại thì vẫn chạy chương trình cũ. Các lệnh còn lại xóa vườn đã lưu (`data/gardens.dat`), tham số và mật khẩu đã đổi của thiết bị (`data/devices/`) và log cũ, nên kịch bản bắt đầu như lần chạy đầu tiên. App ID trong `data/app_id.conf` được giữ lại.

### Bước 1: Khởi chạy 1 thiết bị kiểm thử (Terminal 1)
```bash
./device_simulator IRRIGATION DEV-I01 41002 Irrigation-Test 123456
```

### Bước 2: Thao tác nhập sai trên `garden_client` (Terminal 2)
Mở `./garden_client`, nhập `1` tạo vườn `vuon-test` (hoặc `2` chọn vườn có sẵn), rồi nhập `4` (**Add discovered device**): nếu chưa quét, client tự quét.

1. **Nhập sai số thứ tự trên menu:** Tại danh sách của `4` (chỉ có 1 thiết bị), nhập `99` hoặc `-1` $\rightarrow$ client báo `Invalid choice. Enter 1-1, or 0 to go back.`, không thêm gì và không crash. Nhập lại `4` $\rightarrow$ `1` $\rightarrow$ `Garden saved.`, dòng đầu menu hiện `Garden: vuon-test (1 device(s))`.
2. **Nhập tham số sai ràng buộc:**
   * Nhập `5` $\rightarrow$ `DEV-I01` $\rightarrow$ `1. Log in` (`123456`).
   * Nhập `5. Configure`, đặt `HMIN` = `90` (lớn hơn `HMAX` = `70`), hoặc `WATER_DURATION_SEC` = `-5` $\rightarrow$ client chặn trước khi gửi và báo `Invalid value or current thresholds unavailable.`; nhập `2. Info` thấy cấu hình hợp lệ cũ được giữ nguyên. Server cũng tự kiểm tra lại các ràng buộc này (`ERROR|...|INVALID_ARGUMENT|...`).
3. **Gửi lệnh điều khiển trực tiếp khi đang tắt nguồn (`INVALID_STATE`):**
   * Nhập `4. Power off` tắt nguồn, sau đó `7. Manual control` $\rightarrow$ `1. On` $\rightarrow$ server từ chối, client hiện `INVALID_STATE: Power is off, turn it on first`.
4. **Hai client cùng điều khiển 1 thiết bị (`DEVICE_BUSY`):** mỗi thiết bị chỉ cho một client đăng nhập tại một thời điểm.
   1. Ở **Terminal 2**, giữ nguyên `DEV-I01` đang `connected` (không nhập `1`, vì `1` lúc này là Disconnect). Nhập `3` (**Power on**) để bật lại nguồn sau mục 3.
   2. Mở **Terminal 3** ở cùng thư mục dự án và chạy client thứ hai:
      ```bash
      ./garden_client
      ```
   3. Nhập `2` (**Select garden**) $\rightarrow$ `1` (`vuon-test`). Client in thiết bị của vườn:
      ```text
      1. DEV-I01  IRRIGATION  Irrigation-Test  <IP>:41002
      ```
      và dòng đầu menu là `Garden: vuon-test (1 device(s))`, vì hai client dùng chung danh sách vườn trong `data/gardens.dat`.
   4. Nhập `5` (**Manage garden device**) $\rightarrow$ `1` (`DEV-I01`) $\rightarrow$ `1` (**Log in**) $\rightarrow$ mật khẩu đúng `123456`.
      * **Kết quả mong đợi:** client hiện `Device busy: another controller is logged in`, thiết bị vẫn `offline` ở Terminal 3. Server đã trả `ERROR|0|DEVICE_BUSY|Device already has an active session!` rồi đóng kết nối của Terminal 3.
   5. Quay lại **Terminal 2**, nhập `2` (**Info**) $\rightarrow$ vẫn hiện thông tin `DEV-I01`: phiên của client thứ nhất không bị ảnh hưởng.
   6. **Hai client không ghi đè vườn của nhau:** ở **Terminal 3** nhập `0` về menu vườn $\rightarrow$ `1` (**Create garden**) $\rightarrow$ đặt tên `vuon-phu` $\rightarrow$ thấy `Garden saved.`. Ở **Terminal 2** nhập `0` về menu vườn $\rightarrow$ `2` (**Select garden**):
      ```text
      Garden list changed by another controller, reloaded.
      1. G001  vuon-test
      2. G002  vuon-phu
      ```
      Nhập `1` để chọn lại `vuon-test`. `DEV-I01` vẫn còn trong vườn và vẫn `connected`.
   7. Ở **Terminal 3** nhập `0` để thoát client thứ hai.
   8. Kiểm tra log ở một terminal bất kỳ:
      ```bash
      grep HELLO logs/DEV-I01.log
      ```
      * **Kết quả mong đợi:** một dòng `HELLO | AUTH | AUTH_OK` của Terminal 2 và một dòng `HELLO | AUTH | DEVICE_BUSY` của Terminal 3 (không ghi mật khẩu).

### Bước 3: Gửi frame TCP sai chuẩn giao thức trực tiếp tới Server (Terminal 3)
Bước này dùng chương trình C `test/bad_frames.c`, đóng vai một client viết sai giao thức. Nó tự mở kết nối TCP mới tới thiết bị, nên phiên của client ở Terminal 2 vẫn giữ nguyên.

1. Ở **Terminal 3** (đã thoát client thứ hai ở mục 2.4), build công cụ:
   ```bash
   make bad_frames
   ```
2. Gửi 3 frame sai tới `DEV-I01` (IP `127.0.0.1`, cổng `41002`):
   ```bash
   ./bad_frames 127.0.0.1 41002
   ```
   * **Kết quả mong đợi** (in đúng 3 dòng):
     ```text
     1. Gui lenh truoc HELLO: ERROR|0|BAD_FORMAT|Expected HELLO
     2. Sai protocol version: ERROR|0|UNSUPPORTED_VERSION|Unsupported protocol version
     3. Frame vuot qua 4096 bytes: <server dong ket noi>
     ```
   * Dòng 1: gửi `GET_INFO|2|FAKE_TOKEN` khi chưa đăng nhập. Server trả `BAD_FORMAT` vì lệnh đầu tiên của mỗi kết nối phải là `HELLO`, rồi đóng kết nối.
   * Dòng 2: gửi `HELLO|99|APP-TEST|123456` với phiên bản giao thức `99`. Server trả `UNSUPPORTED_VERSION` (chỉ hỗ trợ phiên bản `1`), rồi đóng kết nối.
   * Dòng 3: gửi phần đầu frame báo dài 999999 byte, vượt giới hạn 4096 byte. Server không trả lời mà đóng kết nối ngay, không cố đọc dữ liệu lớn.
3. Kiểm tra log ghi nhận cả 3 lần:
   ```bash
   tail -n 4 logs/DEV-I01.log
   ```
   * **Kết quả mong đợi:**
     ```text
     ... | DEV-I01 | HELLO | TCP | BAD_FORMAT_EXPECTED_HELLO
     ... | DEV-I01 | HELLO | TCP | UNSUPPORTED_VERSION
     ... | DEV-I01 | HELLO_RECV | TCP | FAIL
     ```
4. Kiểm tra thiết bị vẫn chạy ổn định: Terminal 1 không báo lỗi và không thoát; ở **Terminal 2** nhập `2` (**Info**) vẫn nhận thông tin `DEV-I01` bình thường.
5. Kết thúc: Terminal 2 nhập `0` hai lần để thoát client, Terminal 1 `Ctrl+C`.

---

## Kịch bản 5: Tưới, bón phân và đèn tự động (chạy bằng file cấu hình)

**Mục tiêu:** Chứng minh hệ thống **tự** chạy theo đúng đề: cảm biến ghi dữ liệu mỗi T phút, tưới khi độ ẩm dưới `HMIN`, tưới theo giờ nếu độ ẩm không vượt `HMAX`, bón phân khi N/P/K dưới ngưỡng, đèn sáng theo lịch và trở lại lịch sau khi điều khiển tay. Thời gian khoảng 6–8 phút.

File `config/sensor_demo.conf` đặt T = 1 phút và **chỉ nhập một mẫu ban đầu**: độ ẩm 25%, N=15, P=10, K=20 (đất khô, thiếu dinh dưỡng). Sau đó không nhập gì thêm: máy tưới và máy bón tự chạy, rồi cảm biến tự cập nhật độ ẩm và N, P, K theo lượng nước đã tưới và lượng phân đã bón.

**Công thức** (tham số đặt trong `config/sensor_demo.conf`):

| Đại lượng | Công thức | Kịch bản này |
|---|---|---|
| Khối lượng phân mỗi lần bón | m = C × V | 2,5 g/L × 5 L = 12,5 g |
| Độ ẩm tăng sau khi tưới | ΔH = số giây bơm chạy × `WATER_GAIN_PCT_PER_SEC` | 10 s × 5 %/s = +50% |
| N, P, K tăng sau khi bón | ΔN = ΔP = ΔK = m × `FERTILIZER_NPK_PCT`/100 × 1000 / `SOIL_MASS_KG` | 12,5 g × 20% × 1000 / 100 kg = +25 mg/kg |

* Máy tưới ghi tổng số giây bơm đã chạy (`WATERED_TOTAL_SEC`), máy bón ghi tổng số gam đã bón (`FERTILIZED_TOTAL_G`). Cả hai hiện trong `2. Info`.
* `garden_client` đọc hai tổng này mỗi 5 giây và chuyển sang cảm biến cùng vườn (`WATER_APPLIED`, `FERTILIZER_APPLIED`). Cảm biến chỉ cộng phần tăng thêm, nên gửi lại cùng một tổng thì không cộng hai lần.
* Giá trị mới xuất hiện ở mẫu tiếp theo. Mỗi mẫu dao động nhẹ (độ ẩm ±2, N/P/K ±1) quanh giá trị hiện tại.
* Ngưỡng: máy tưới `HMIN`=30, `HMAX`=70; máy bón `NMIN`=20, `PMIN`=15, `KMIN`=25. Máy tưới và máy bón có sẵn `AUTO_ENABLED=ON`, `SENSOR_SOURCE_ID=DEV-S01`.

### Bước 0: Dọn dữ liệu của kịch bản trước
Thoát mọi `garden_client` còn mở (nhập `0` đến khi thoát) và dừng mọi thiết bị (`Ctrl+C`) ở các terminal cũ, rồi chạy ở thư mục gốc của dự án:
```bash
make
pkill -f device_simulator || true
rm -rf data/devices data/gardens.dat logs/*.log
mkdir -p logs
```
`make` build lại `garden_client` và `device_simulator` nếu code vừa thay đổi (ví dụ sau khi `git pull`); không build lại thì vẫn chạy chương trình cũ. Các lệnh còn lại xóa vườn đã lưu (`data/gardens.dat`), tham số và mật khẩu đã đổi của thiết bị (`data/devices/`) và log cũ, nên kịch bản bắt đầu như lần chạy đầu tiên. App ID trong `data/app_id.conf` được giữ lại.

### Bước 1: Khởi chạy 4 thiết bị và theo dõi log
Tham số đã lưu ở `data/devices/` được ưu tiên hơn file cấu hình, nên nhớ chạy Bước 0 trước.

* **Terminal 1:** `./device_simulator config/sensor_demo.conf`
* **Terminal 2:** `./device_simulator config/irrigation.conf`
* **Terminal 3:** `./device_simulator config/fertilizer.conf`
* **Terminal 4:** `./device_simulator config/light.conf`
* **Terminal 5 (xem log trực tiếp):**
  ```bash
  tail -F ---disable-inotify -s 1 logs/DEV-S01.log logs/DEV-I01.log logs/DEV-F01.log logs/DEV-L01.log
  ```
  Thêm `---disable-inotify -s 1` (ba dấu gạch) để `tail` tự đọc lại file mỗi giây. Nếu dự án nằm trên ổ Windows (`/mnt/c/...`), `tail -F` thường **không hiện dòng mới** vì WSL không báo thay đổi file trên ổ đó, dù thiết bị vẫn ghi log đúng lúc. Có thể chạy lệnh này trước khi khởi động thiết bị; khi file log xuất hiện, `tail` báo `has appeared` rồi theo dõi tiếp.

### Bước 2: Thêm thiết bị, đặt lịch đèn và bật nguồn (Terminal 6)
Mở `./garden_client`, quét (`3`), tạo vườn `vuon-auto` (`1`), thêm cả 4 thiết bị (`4`). Sau đó vào `5` và làm **đúng thứ tự** dưới đây. Sau mỗi thiết bị nhập `0` để quay ra, **không nhập `1` (Disconnect)**, vì client chỉ chuyển số liệu cảm biến khi các thiết bị còn kết nối.

1. **`DEV-L01`:** `1. Log in` $\rightarrow$ `5. Configure` $\rightarrow$ `SCHEDULE` = từ 2 phút sau đến 30 phút sau giờ hiện tại (ví dụ đang là 14:00 thì nhập `14:02-14:30`) $\rightarrow$ `3. Power on`.
2. **`DEV-F01`:** `1. Log in` $\rightarrow$ `3. Power on`.
3. **`DEV-I01`:** `1. Log in` $\rightarrow$ `3. Power on` $\rightarrow$ `2. Info` thấy `AUTO_ENABLED=ON`, `CURRENT_HUMIDITY=-` (chưa có mẫu).
4. **`DEV-S01`:** `1. Log in` $\rightarrow$ `3. Power on` (bật cuối cùng để mẫu 25% đến khi các thiết bị khác đã sẵn sàng).

### Bước 3: Tưới theo ngưỡng `HMIN`, bón phân tự động và cảm biến cập nhật theo công thức
1. **Mẫu 1 (mẫu duy nhất được nhập):** trong khoảng 5–15 giây sau khi bật cảm biến, Terminal 5 hiện:
   ```text
   ... | DEV-S01 | NEW_SAMPLE | SCHEDULER | <id>.1 H=25 N=15 P=10 K=20
   ... | DEV-I01 | SAMPLE_ACCEPTED | RELAY | <id>.1
   ... | DEV-I01 | PUMP_ON | AUTO | HUMIDITY_LOW
   ... | DEV-F01 | SAMPLE_ACCEPTED | RELAY | <id>.1
   ... | DEV-F01 | FERTILIZE | AUTO | STARTED mass_g=12.5
   ... | DEV-F01 | FERTILIZE | TIMER | COMPLETED                     (5 giây sau STARTED)
   ... | DEV-S01 | FERTILIZER_APPLIED | RELAY | DEV-F01 +12.5g x 20% x 1000 / 100kg = NPK+25 -> N=40 P=35 K=45
   ... | DEV-I01 | PUMP_OFF | TIMER | DURATION_ELAPSED              (10 giây sau PUMP_ON)
   ... | DEV-S01 | WATER_APPLIED | RELAY | DEV-I01 +10s x 5%/s = H+50 -> H=75
   ```
   * Độ ẩm 25% < `HMIN`=30 nên bơm tự bật, chạy đủ `WATER_DURATION_SEC`=10 giây rồi tự tắt. Cảm biến nhận 10 giây tưới: H = 25 + 10 × 5 = 75.
   * N, P, K đều dưới ngưỡng nên máy bón tự chạy một chu kỳ 5 giây với m = C × V = 12,5 g. Cảm biến nhận 12,5 g phân: mỗi chất tăng 12,5 × 20% × 1000 / 100 = 25 mg/kg, nên N=40, P=35, K=45.
   * **Vì sao giờ ở các dòng lệch nhau vài giây:** các thiết bị không gửi thẳng cho nhau. `garden_client` đọc mỗi 5 giây (`SENSOR_POLL_INTERVAL_SEC`) rồi chuyển đi, nên mỗi bước chuyển có thể trễ từ 0 đến khoảng 5 giây. Mỗi thiết bị cũng có file log riêng, và `tail` in theo từng file (có dòng tiêu đề `==> logs/DEV-F01.log <==`). Vì vậy các dòng trên Terminal 5 có thể không đúng thứ tự như trên; hãy so cột giờ ở đầu dòng.
2. **Xem tổng lượng đã làm:** vào `DEV-I01` $\rightarrow$ `2. Info` thấy `WATERED_TOTAL_SEC=10`; vào `DEV-F01` $\rightarrow$ `2. Info` thấy `FERTILIZER_MASS_G=12.5`, `FERTILIZED_TOTAL_G=12.5`.
3. **Máy bón nghỉ 60 giây giữa hai lần bón:** ngay sau `FERTILIZE | TIMER | COMPLETED`, vào `DEV-F01` $\rightarrow$ `7. Manual control` $\rightarrow$ `1. Fertilize now`. Client hiện `INVALID_STATE: Resting between cycles, try again in <N> s`. Nhập `0` để quay ra.
4. **Mẫu 2, sau 1 phút, do cảm biến tự đo:** Terminal 5 hiện (số có thể lệch nhẹ do dao động):
   ```text
   ... | DEV-S01 | NEW_SAMPLE | SCHEDULER | <id>.2 H=75 N=40 P=35 K=45
   ... | DEV-I01 | SAMPLE_ACCEPTED | RELAY | <id>.2
   ... | DEV-F01 | SAMPLE_ACCEPTED | RELAY | <id>.2
   ```
   * Cảm biến lấy mẫu đúng chu kỳ T = 1 phút, giá trị đã tăng theo công thức ở trên.
   * N, P, K đều đạt ngưỡng nên **không có dòng `FERTILIZE` mới**. `DEV-F01` $\rightarrow$ `2. Info` thấy `CURRENT_N`, `CURRENT_P`, `CURRENT_K` khoảng 40/35/45, `FERTILIZING=NO`.
   * Độ ẩm khoảng 75% ≥ `HMAX`=70 nên bơm cũng không tự bật.

### Bước 4: Tưới theo lịch với điều kiện `HMAX`
Chờ đến khi `DEV-I01` nhận mẫu 2 (`2. Info` thấy `CURRENT_HUMIDITY` khoảng 75), rồi vào `DEV-I01`:
1. **Độ ẩm vượt `HMAX` thì không tưới:** `5. Configure` $\rightarrow$ `SCHEDULE` = 1 phút sau giờ hiện tại. Đến giờ, log hiện:
   ```text
   ... | DEV-I01 | SKIP | SCHEDULE | HUMIDITY_ABOVE_HMAX
   ```
2. **Độ ẩm không vượt `HMAX` thì tưới:** đặt `HMAX` = `80`, rồi `SCHEDULE` = 1 phút sau giờ hiện tại. Đến giờ, log hiện:
   ```text
   ... | DEV-I01 | PUMP_ON | SCHEDULE | SCHEDULED
   ... | DEV-I01 | PUMP_OFF | TIMER | DURATION_ELAPSED
   ... | DEV-S01 | WATER_APPLIED | RELAY | DEV-I01 +10s x 5%/s = H+50 -> H=100
   ```
   Lần tưới này cũng được tính vào độ ẩm: khoảng 75 + 50, chặn ở tối đa 100%. `DEV-I01` $\rightarrow$ `2. Info` thấy `WATERED_TOTAL_SEC=20`.

Không dùng `7. Manual control` trên `DEV-I01` trong bước này: lệnh tay tạm dừng chế độ tự động 60 giây.

Trong suốt bước này, mỗi phút cảm biến vẫn tự ghi một mẫu (N, P, K khoảng 40/35/45) và hai thiết bị vẫn ghi `SAMPLE_ACCEPTED`. Máy bón không bón thêm vì N, P, K đã đủ.

### Bước 5: Đèn theo lịch và điều khiển tay bên cạnh lịch
1. Đến giờ bắt đầu đã đặt ở Bước 2, log hiện `DEV-L01 | LIGHT_ON | SCHEDULE | START_TIME`; `2. Info` trên `DEV-L01` thấy `LIGHT_STATE=ON`, `POWER_WATT=60`.
2. Khi đèn đang sáng theo lịch, chọn `7. Manual control` $\rightarrow$ `2. Off`: đèn tắt ngay (`LIGHT_OFF | MANUAL`).
3. Sau 60 giây, đèn tự sáng lại theo lịch (`LIGHT_ON | SCHEDULE`).
4. Đặt lại `SCHEDULE` giữ giờ bắt đầu, giờ kết thúc là 1 phút sau giờ hiện tại (ví dụ `14:02-14:09`). Đến giờ kết thúc, log hiện `DEV-L01 | LIGHT_OFF | SCHEDULE | END_TIME`.

Thoát `garden_client` (`0`) trước, rồi dừng 4 thiết bị (`Ctrl+C`). Nếu client còn kết nối, thiết bị có thể mất tới 60 giây mới dừng hẳn.
