# Smart Garden | Báo cáo dự án

## 1. Bài toán và kiến trúc

Khi độ ẩm đất xuống 25%, làm sao máy tưới biết cần bật bơm? Smart Garden mô phỏng quá trình này trên mạng LAN. Người dùng quản lý nhiều vườn từ một giao diện dòng lệnh, theo dõi số đo, đặt ngưỡng và điều khiển thiết bị.

Nhóm viết hai chương trình bằng C trên Linux. **`garden_client`** (Controller) quản lý vườn và chuyển dữ liệu giữa các thiết bị cùng vườn. Mỗi tiến trình **`device_simulator`** mô phỏng một thiết bị, có máy chủ TCP và tự quyết định hành động dựa trên cấu hình, dữ liệu và lịch.

| Thiết bị mẫu | Cổng TCP | Vai trò |
|---|---:|---|
| `DEV-S01` · Cảm biến | 41001 | Đo độ ẩm và hàm lượng đạm (N), lân (P), kali (K) |
| `DEV-I01` · Máy tưới | 41002 | Chạy bơm theo độ ẩm, lịch hoặc lệnh tay |
| `DEV-F01` · Máy bón phân | 41003 | Bón khi ít nhất một chỉ số N/P/K dưới ngưỡng hoặc khi có lệnh tay |
| `DEV-L01` · Đèn | 41004 | Chiếu sáng theo khung giờ hoặc lệnh tay |

Mỗi vườn có tối đa một cảm biến. Một thiết bị chỉ thuộc một vườn trong danh sách của Controller. Khi Controller ngắt kết nối, thiết bị vẫn xử lý lịch và bộ đếm thời gian tại chỗ. Việc chuyển mẫu mới cần Controller kết nối với cả hai đầu.

## 2. Giao thức từ lúc quét đến lúc điều khiển

```mermaid
sequenceDiagram
    participant C as Controller
    participant S as Cảm biến
    participant I as Máy tưới
    C->>S: UDP broadcast DISCOVER
    C->>I: Cùng gói DISCOVER
    S-->>C: DEVICE, cổng 41001
    I-->>C: DEVICE, cổng 41002
    C->>S: TCP HELLO
    S-->>C: AUTH_OK, token của cảm biến
    C->>I: TCP HELLO
    I-->>C: AUTH_OK, token của máy tưới
    Note over C,I: Người dùng bật nguồn máy tưới rồi bật cảm biến
    C->>S: GET_INFO
    S-->>C: INFO, độ ẩm 25%
    C->>I: SET_PARAM, SENSOR_SAMPLE
    I-->>C: OK, SAMPLE_ACCEPTED
    C->>I: GET_INFO sau khi bơm dừng
    I-->>C: INFO, tổng thời gian tưới
    C->>S: SET_PARAM, WATER_APPLIED
    S-->>C: OK, PARAMETER_UPDATED
```

**Tìm thiết bị bằng UDP.** Controller phát `DISCOVER|1|APP-11223344` tới cổng `37020`. Trong 3 giây, Controller nhận từng phản hồi, lấy IP từ địa chỉ nguồn của gói UDP và lọc trùng theo ID. Ví dụ `DEVICE|1|DEV-I01|IRRIGATION|41002|Water-Pump` cho biết cần kết nối TCP tới cổng `41002`.

**Đăng nhập bằng TCP.** Controller gửi `HELLO|1|APP-11223344|123456`. Máy tưới trả `AUTH_OK|1|DEV-I01|<token>|IRRIGATION|Water-Pump` nếu mật khẩu đúng. Số `1` là phiên bản giao thức. Token là mã do thiết bị cấp để xác nhận các lệnh tiếp theo trên cùng kết nối. Sai mật khẩu dẫn đến `AUTH_FAIL`. Thiết bị đang có người điều khiển trả `DEVICE_BUSY`.

**Đóng khung và ghép phản hồi.** TCP truyền một luồng byte. Mỗi bản tin bắt đầu bằng 4 byte độ dài theo thứ tự byte mạng, tiếp theo là 1–4096 byte nội dung. Dấu `|` phân cách các trường. Sau đăng nhập, Controller đánh số yêu cầu từ `2` trên từng phiên và đối chiếu số đó trong phản hồi.

Trong ví dụ dưới đây, `<T>` đại diện cho token của máy tưới. Mỗi cặp dòng là một yêu cầu và phản hồi tương ứng.

```text
CONTROL|2|<T>|POWER|ON
OK|2|POWER_CHANGED

SET_PARAM|3|<T>|SENSOR_SAMPLE|DEV-S01,ab12.1,5,25
OK|3|SAMPLE_ACCEPTED

SET_PARAM|4|<T>|HMIN|95
ERROR|4|INVALID_ARGUMENT|Invalid argument
```

Mẫu `ab12.1` do `DEV-S01` đo cách đây 5 giây, độ ẩm 25%. `SAMPLE_ACCEPTED` xác nhận máy đã nhận mẫu. Muốn biết bơm có chạy, Controller dùng `GET_INFO` và đọc `PUMP_STATE`. Ví dụ cuối minh họa cách server từ chối ngưỡng dưới 95 khi ngưỡng trên là 70. Menu cũng kiểm tra điều kiện này trước khi gửi.

| Lệnh | Công dụng | Kết quả khi thành công |
|---|---|---|
| `GET_INFO` | Đọc trạng thái và tham số | `INFO` kèm các cặp `key=value` cách nhau bằng dấu chấm phẩy |
| `CONTROL` | Bật hoặc tắt nguồn thiết bị | `POWER_CHANGED` |
| `SET_PARAM` | Đổi tham số, gửi mẫu hoặc chuyển kết quả tưới/bón | `PARAMETER_UPDATED` hoặc `SAMPLE_ACCEPTED` |
| `MANUAL` | Ra lệnh trực tiếp cho bơm, máy bón hoặc đèn | `MANUAL_ACTION_COMPLETED` |
| `CHANGE_PASSWORD` | Đổi mật khẩu và kết thúc phiên | `PASSWORD_CHANGED`, sau đó đăng nhập lại |

## 3. Kết quả một chu kỳ chăm sóc

Với [cấu hình demo](../config/sensor_demo.conf), bật máy tưới và máy bón trước cảm biến. Controller kiểm tra dữ liệu khoảng **5 giây/lần**. Cảm biến tạo mẫu mới **1 phút/lần**. Hai chu kỳ này giải thích vì sao cùng một mẫu có thể được đọc nhiều lần.

| Bước | Quan sát trong lần chạy thử |
|---|---|
| 1. Đo | Độ ẩm 25%, N/P/K lần lượt là 15/10/20 mg/kg. |
| 2. Xử lý | Độ ẩm dưới 30% nên bơm chạy 10 giây. N/P/K dưới ngưỡng 20/15/25 nên máy bón chạy 5 giây, dùng 12,5 g phân. |
| 3. Phản hồi | Controller chuyển hai tổng tích lũy về cảm biến. Mô hình đất cập nhật độ ẩm lên 75% và N/P/K lên 40/35/45 mg/kg. |
| 4. Đo lại | Mẫu kế tiếp ghi nhận độ ẩm 76,9% và N/P/K lần lượt là 39,6 / 35,2 / 45,9 mg/kg do dao động mô phỏng. Cả hai máy nhận mẫu mới và không khởi động thêm chu kỳ. |

Nhóm có thể đối chiếu `SAMPLE_ID` trong các sự kiện `NEW_SAMPLE` và `SAMPLE_ACCEPTED` ở `logs/<device_id>.log`. Các số đo trên thuộc một lần chạy mô phỏng qua TCP cục bộ với lớp tương thích Windows. [Kịch bản demo](demo/demo.md) mô tả cách chạy trên Linux.

## 4. Phân công

- [Người 1 · Server và giao thức](01_Nguoi_1_Server.md) phụ trách truyền tin, xác thực và chuyển lệnh tới thiết bị.
- [Người 2 · Controller và quản lý vườn](02_Nguoi_2_Controller.md) phụ trách giao diện, kết nối và chuyển dữ liệu hai chiều.
- [Người 3 · Thiết bị và tự động hóa](03_Nguoi_3_Thiet_bi.md) phụ trách mô hình đất, quy tắc vận hành và ghi log.
