<<<<<<< HEAD
# NHIỆM VỤ NGƯỜI 3

# Device Logic, Sensor Simulation và Automatic Control

## 1. Mục tiêu

Phụ trách toàn bộ logic hoạt động bên trong các thiết bị thuộc dự án **Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động**.

Xây dựng module `device_logic` bằng C trên Linux, cho phép các Device Simulator mô phỏng hoạt động của:

1. Sensor Device – Thiết bị cảm biến.
2. Irrigation Device – Thiết bị tưới nước.
3. Fertilizer Device – Thiết bị bón phân NPK.
4. Light Device – Thiết bị đèn quang hợp.

Người 3 chịu trách nhiệm:

- Mô phỏng dữ liệu cảm biến.
- Quản lý trạng thái hoạt động của thiết bị.
- Quản lý và kiểm tra các thông số cấu hình.
- Xử lý yêu cầu nghiệp vụ do Device Server chuyển tới.
- Xây dựng thuật toán tưới nước tự động.
- Xây dựng thuật toán bón phân tự động.
- Xây dựng thuật toán điều khiển đèn theo lịch.
- Xử lý xung đột giữa điều khiển thủ công và tự động.
- Quản lý dữ liệu cảm biến nhận từ Controller.
- Cung cấp thông tin và trạng thái thiết bị cho Device Server.

Người 3 **không phụ trách**:

- TCP Server.
- UDP Discovery Responder.
- TCP framing.
- Authentication và quản lý token.
- Quản lý TCP session.
- Giao diện CLI phía Controller.
- Quản lý vườn cây.
- UDP Discovery Client.
- TCP Client.
- Chuyển tiếp dữ liệu cảm biến qua mạng giữa các thiết bị.

Người 3 chỉ tập trung vào logic bên trong thiết bị. Việc nhận request từ Controller, kiểm tra giao thức và gửi response qua TCP do Người 1 phụ trách.

---

## 2. Kiến trúc và trách nhiệm

### 2.1. Vị trí của Device Logic

Device Logic là thành phần xử lý hoạt động bên trong từng thiết bị mô phỏng.

Device Server nhận request từ Controller, kiểm tra giao thức và xác thực, sau đó gọi API tương ứng của Device Logic.

```text
                  CONTROLLER
                       |
                       v
                TCP CONNECTION
                       |
                       v
                DEVICE SERVER
                  (NGƯỜI 1)
                       |
              Validate Request
                       |
              Check Authentication
                       |
                       v
                 DEVICE LOGIC
                  (NGƯỜI 3)
                       |
          +------------+------------+
          |            |            |
          v            v            v
       SENSOR      IRRIGATION   FERTILIZER
       LOGIC         LOGIC        LOGIC
          |            |            |
          +------------+------------+
                       |
                       v
                   LIGHT LOGIC
```

Nguyên tắc phân chia:

- Device Server chịu trách nhiệm giao tiếp mạng.
- Device Logic chịu trách nhiệm xử lý nghiệp vụ.
- Device Server không tự thực hiện thuật toán tưới nước, bón phân hoặc điều khiển đèn.
- Device Logic không trực tiếp tạo TCP socket hoặc xử lý UDP packet.
- Device Logic cung cấp API để Device Server gọi.
- Device Logic không phụ thuộc vào giao diện CLI của Controller.

### 2.2. Luồng hoạt động tổng thể

Ví dụ khi Controller gửi yêu cầu bật máy bơm:

```text
CONTROLLER
    |
    | CONTROL|3|TOKEN_I|POWER|ON
    |
    v
DEVICE SERVER
    |
    v
CHECK TOKEN
    |
    v
VALIDATE REQUEST
    |
    v
CALL DEVICE LOGIC
    |
    v
UPDATE DEVICE POWER
    |
    v
RETURN RESULT
    |
    v
DEVICE SERVER
    |
    v
SEND RESPONSE
    |
    v
CONTROLLER
```

Ví dụ khi Irrigation nhận dữ liệu cảm biến:

```text
CONTROLLER
    |
    | SET_PARAM|30|TOKEN_I|SENSOR_SAMPLE|DEV-S01,abc123.1,2,45
    |
    v
DEVICE SERVER
    |
    v
AUTHENTICATION
    |
    v
DEVICE LOGIC
    |
    v
UPDATE SENSOR SNAPSHOT
    |
    v
IRRIGATION LOGIC
    |
    v
EVALUATE AUTOMATIC CONDITION
    |
    v
UPDATE PUMP STATE
```

### 2.3. Các thành phần chính

| Thành phần | Trách nhiệm |
|---|---|
| Device State Manager | Quản lý trạng thái thiết bị |
| Sensor Logic | Mô phỏng dữ liệu cảm biến |
| Sensor Sampler | Lấy mẫu dữ liệu theo chu kỳ |
| Irrigation Logic | Xử lý hoạt động tưới nước |
| Fertilizer Logic | Xử lý hoạt động bón phân |
| Light Logic | Xử lý hoạt động đèn |
| Automatic Controller | Điều phối thuật toán tự động |
| Manual Controller | Xử lý thao tác thủ công |
| Configuration Manager | Quản lý và kiểm tra cấu hình |
| Sensor Snapshot Manager | Lưu dữ liệu cảm biến nhận từ Controller |
| Device Information | Cung cấp trạng thái thiết bị cho Server |

---

## 3. Thiết kế cấu trúc Device Logic

### 3.1. Nguyên tắc thiết kế

Mỗi thiết bị có một loại logic riêng, nhưng sử dụng chung một số cấu trúc và quy tắc xử lý.

Yêu cầu thiết kế:

- Các thiết bị có thể hoạt động độc lập.
- Logic thiết bị không phụ thuộc vào TCP socket.
- Có thể gọi logic từ Device Server thông qua API.
- Có thể kiểm thử logic mà không cần chạy Controller.
- Có thể mở rộng thêm loại thiết bị trong tương lai.

### 3.2. Cấu trúc dữ liệu chung

Đề xuất:

```c
#ifndef DEVICE_STATE_H
#define DEVICE_STATE_H

#include "protocol.h"

typedef struct {
    char device_id[64];
    char device_name[128];

    DeviceType type;

    int power_on;
} DeviceState;

#endif
```

Không nhầm lẫn các trạng thái:

- `power_on`: Thiết bị có được bật nguồn hay không.
- `pump_on`: Máy bơm có đang hoạt động hay không.
- `light_on`: Đèn có đang phát sáng hay không.
- `fertilizing`: Thiết bị có đang thực hiện quá trình bón phân hay không.

Ví dụ:

```text
Irrigation:
    power_on = 1
    pump_on  = 0

Light:
    power_on = 1
    light_on = 1
```

Thiết bị có thể đang bật nguồn nhưng cơ cấu hoạt động bên trong không nhất thiết đang chạy.

### 3.3. API chung

Đề xuất:

```c
int device_logic_init(const DeviceConfig *config);

int device_logic_get_info(
    char *buffer,
    size_t capacity
);

int device_logic_set_power(int enabled);

int device_logic_set_param(
    const char *key,
    const char *value
);

int device_logic_manual(
    const char *action,
    const char *argument
);

int device_logic_apply_snapshot(const SensorSnapshot *sample);

void device_logic_update(void);

void device_logic_cleanup(void);
```

`DeviceConfig` cung cấp loại thiết bị, đường dẫn khởi động và đường dẫn lưu tham số. API tự bảo vệ trạng thái dùng chung; mã kết quả theo file 01, mục 7.4.

**Yêu cầu:** Người 3 phải thống nhất với Người 1 cách gọi các hàm này từ Device Server trước khi triển khai.

---

## 4. Mô phỏng Sensor Device

### 4.1. Mục tiêu

Sensor Device mô phỏng thiết bị thu thập các thông số môi trường đất để cung cấp dữ liệu cho hệ thống chăm sóc cây trồng.

Các thông số cần mô phỏng:

| Thông số | Ý nghĩa | Đơn vị |
|---|---|---|
| `HUMIDITY` | Độ ẩm đất | % |
| `N` | Nitrogen | mg/kg (mô phỏng) |
| `P` | Phosphorus | mg/kg (mô phỏng) |
| `K` | Potassium | mg/kg (mô phỏng) |
| `SAMPLE_INTERVAL_MIN` | Chu kỳ lấy mẫu | Phút |

Các giá trị N, P, K sử dụng cùng thang đo với các ngưỡng mà thiết bị Fertilizer sử dụng.

Trong phiên bản đầu, không cần mô phỏng cảm biến vật lý thật. Có thể sử dụng dữ liệu giả lập được sinh bằng thuật toán ngẫu nhiên có giới hạn.

### 4.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef SENSOR_H
#define SENSOR_H

#include <time.h>

typedef struct {
    double humidity;

    double nitrogen;
    double phosphorus;
    double potassium;

    int sample_interval_min;

    time_t last_update;
    int valid;
} SensorData;

typedef struct {
    SensorData current;
} SensorDevice;

#endif
```

### 4.3. Sinh dữ liệu cảm biến

Sensor cần tạo dữ liệu ban đầu khi khởi động.

Ví dụ:

```text
HUMIDITY = 45
N = 30
P = 20
K = 25
```

Sau đó, Sensor cập nhật dữ liệu theo chu kỳ lấy mẫu.

Có thể sử dụng giá trị ngẫu nhiên có giới hạn để mô phỏng sự thay đổi của môi trường.

Ví dụ:

```text
Humidity: 45 -> 43 -> 46 -> 42 -> 40
Nitrogen: 30 -> 29 -> 30 -> 28 -> 27
Phosphorus: 20 -> 20 -> 19 -> 21 -> 20
Potassium: 25 -> 24 -> 26 -> 25 -> 24
```

Không nên tạo dữ liệu hoàn toàn độc lập giữa các lần lấy mẫu vì môi trường thực tế thường thay đổi dần theo thời gian.

Có thể sử dụng:

```text
new_value = old_value + random_delta
```

Trong đó `random_delta` nằm trong một khoảng nhỏ. Sau khi cập nhật cần kiểm tra giá trị nằm trong giới hạn hợp lệ.

Ví dụ:

```c
new_humidity = old_humidity + random_delta;
```

Không sử dụng `rand()` làm nguồn ngẫu nhiên bảo mật cho password hoặc token. Tuy nhiên, đối với dữ liệu môi trường mô phỏng không mang tính bảo mật, có thể sử dụng bộ sinh số giả ngẫu nhiên thông thường.

### 4.4. Chu kỳ lấy mẫu

Đề xuất mặc định:

```text
SAMPLE_INTERVAL_MIN = 5
```

Miền hợp lệ: số nguyên 1–10 phút.

Sensor chỉ cập nhật dữ liệu khi đến chu kỳ lấy mẫu.

Trong lúc chờ, các request `GET_INFO` vẫn có thể trả về snapshot mới nhất.

```text
TIME 10:00:00
    |
    v
SENSOR SAMPLE
    |
    v
HUMIDITY = 45
N = 30
P = 20
K = 25
    |
    v
WAIT
    |
    v
TIME 10:05:00
    |
    v
SENSOR SAMPLE
    |
    v
UPDATE VALUES
```

Dùng `clock_gettime(CLOCK_MONOTONIC)` để đo chu kỳ lấy mẫu và mọi thời lượng. Giờ hệ thống chỉ dùng cho `LAST_UPDATE`, lịch và log. Các trường `time_t` dùng để đo thời lượng (như `last_sensor_update`, `override_until`) lưu số giây của đồng hồ monotonic.

Không sử dụng vòng lặp `sleep()` dài làm cản trở việc Device Server xử lý các request mạng. Việc cập nhật cảm biến nên được gọi định kỳ từ vòng lặp chính hoặc cơ chế cập nhật không chặn.

### 4.5. Điều chỉnh dữ liệu mô phỏng

Để thuận tiện cho việc demo, nên hỗ trợ:

- Sinh dữ liệu ngẫu nhiên.
- Đặt giá trị cảm biến thủ công khi chạy chế độ test.
- Thiết lập giá trị ban đầu từ file cấu hình.

Ví dụ:

```text
HUMIDITY=25
N=15
P=10
K=20
SAMPLE_INTERVAL_MIN=5
```

Chức năng đặt giá trị thủ công nên được giới hạn trong chế độ mô phỏng hoặc kiểm thử, tránh nhầm lẫn với dữ liệu được sinh tự động.

### 4.6. GET_INFO

Khi Device Server gọi API lấy thông tin, Sensor trả dữ liệu hiện tại.

Ví dụ nội dung:

```text
POWER=ON
SENSOR_DATA_VALID=YES
HUMIDITY=45
N=30
P=20
K=25
SAMPLE_INTERVAL_MIN=5
LAST_UPDATE=1796821200
SAMPLE_ID=abc123.1
SAMPLE_AGE_SEC=2
```

Device Server chịu trách nhiệm chuyển dữ liệu này thành response theo protocol đã thống nhất.

### 4.7. API

```c
int sensor_init(void);

int sensor_get_data(
    SensorData *data
);

int sensor_update(void);

int sensor_set_sample_interval(
    int interval_min
);

int sensor_set_simulated_value(
    const SensorData *data
);

void sensor_cleanup(void);
```

---

## 5. Mô phỏng Irrigation Device

### 5.1. Mục tiêu

Irrigation Device mô phỏng hệ thống tưới nước tự động cho cây trồng.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Bật/tắt máy bơm.
- Cấu hình ngưỡng độ ẩm.
- Cấu hình lịch tưới.
- Cấu hình thời lượng tưới.
- Bật/tắt chế độ tự động.
- Điều khiển máy bơm thủ công.
- Nhận dữ liệu độ ẩm từ Controller.
- Tự động đánh giá điều kiện tưới.

### 5.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef IRRIGATION_H
#define IRRIGATION_H

#define MAX_SCHEDULES 10

typedef struct {
    int hour;
    int minute;
} IrrigationTime;

typedef struct {
    double hmin;
    double hmax;

    int water_duration_sec;

    IrrigationTime schedules[MAX_SCHEDULES];
    int schedule_count;

    int auto_enabled;
} IrrigationConfig;

typedef struct {
    int power_on;
    int pump_on;

    double current_humidity;

    int sensor_data_valid;

    time_t last_sensor_update;

    IrrigationConfig config;
} IrrigationDevice;

#endif
```

### 5.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `HMIN` | Ngưỡng độ ẩm thấp | % |
| `HMAX` | Ngưỡng độ ẩm cao | % |
| `SCHEDULE` | Lịch tưới | HH:MM |
| `WATER_DURATION_SEC` | Thời lượng tưới | Giây |
| `AUTO_ENABLED` | Bật/tắt chế độ tự động | ON/OFF |

Giá trị mặc định đề xuất:

```text
HMIN = 30
HMAX = 70
WATER_DURATION_SEC = 10
SCHEDULE = 06:00,17:30
AUTO_ENABLED = OFF
```

### 5.4. Thuật toán tưới nước tự động

Irrigation nhận độ ẩm qua `SENSOR_SAMPLE` và chỉ xét ngưỡng với mẫu mới còn hạn. Xem file 00, mục 3.8.

Thuật toán:

```text
IF power_on == 0:
    STOP

IF auto_enabled == 0:
    STOP

IF sensor_data_invalid:
    STOP

IF sensor_data_is_stale:
    STOP

IF humidity < HMIN:
    START PUMP

ELSE IF humidity >= HMAX:
    STOP PUMP

ELSE:
    KEEP CURRENT PUMP STATE
```

Điều kiện cấu hình:

\[
0 \leq HMIN < HMAX \leq 100
\]

Đây là cơ chế điều khiển có hai ngưỡng:

- Khi độ ẩm thấp hơn HMIN, bắt đầu tưới.
- Khi độ ẩm đạt hoặc vượt HMAX, dừng tưới.
- Khi độ ẩm nằm giữa hai ngưỡng, giữ trạng thái máy bơm hiện tại.

Ví dụ với `HMIN = 30`, `HMAX = 70`:

| Độ ẩm | Hành động |
|---|---|
| Dưới 30% | Bật máy bơm |
| Từ 30% đến dưới 70% | Giữ trạng thái hiện tại |
| Từ 70% trở lên | Tắt máy bơm |

### 5.5. Điều khiển theo lịch

Ngoài điều khiển dựa trên độ ẩm, Irrigation hỗ trợ tưới theo lịch.

Ví dụ:

```text
SCHEDULE=06:00,17:30
```

Thiết bị kiểm tra thời gian hiện tại và xác định có đến thời điểm tưới hay không.

Khi đến lịch:

1. Kiểm tra thiết bị đang bật nguồn.
2. Kiểm tra chế độ tự động.
3. Kiểm tra dữ liệu cảm biến còn hợp lệ.
4. Kiểm tra điều kiện tưới theo chính sách của nhóm.
5. Bật máy bơm.
6. Tưới trong thời lượng cấu hình.
7. Tắt máy bơm.

Phải lưu thông tin lần thực hiện gần nhất để mỗi mốc lịch chỉ kích hoạt một lần trong ngày.

Trong phiên bản đầu, có thể quy định lịch tưới là thời điểm kiểm tra và thực hiện tưới nếu độ ẩm `<= HMAX`. Không tưới theo lịch khi độ ẩm đã vượt HMAX. Ngưỡng dừng `>= HMAX` ở mục 5.4 chỉ được đánh giá khi nhận snapshot mới.

### 5.6. Điều khiển thủ công

Hỗ trợ:

```text
PUMP_ON
PUMP_OFF
```

Ví dụ:

```text
MANUAL|4|TOKEN_I|PUMP_ON|-
MANUAL|5|TOKEN_I|PUMP_OFF|-
```

Khi điều khiển thủ công:

- Nếu thiết bị đang tắt nguồn, không cho phép bật máy bơm.
- Nếu đang bật nguồn, cho phép điều khiển máy bơm.
- Trạng thái máy bơm phải được cập nhật ngay.
- Phải có quy tắc rõ ràng giữa Manual và Automatic.

Đề xuất chính sách **Manual Override**:

Khi người dùng thực hiện thao tác thủ công, trạng thái máy bơm được điều khiển theo lệnh thủ công. Thuật toán tự động không được ghi đè trạng thái đó trong một khoảng thời gian override đã thống nhất.

Sau khi hết thời gian override, thiết bị trở lại chế độ tự động nếu `AUTO_ENABLED = ON`.

Thời gian override là `MANUAL_OVERRIDE_SEC` = 60 giây. Trong thời gian này, tưới theo ngưỡng và theo lịch đều không được thực hiện.

Máy bơm bật bằng bất kỳ cách nào (tự động, lịch, thủ công) đều tự tắt sau `WATER_DURATION_SEC`.

### 5.7. GET_INFO

Ví dụ:

```text

POWER=ON
PUMP_STATE=OFF

AUTO_ENABLED=ON

HMIN=30
HMAX=70

SCHEDULE=06:00,17:30
WATER_DURATION_SEC=10

CURRENT_HUMIDITY=45
SENSOR_DATA_VALID=YES
```

### 5.8. API

```c
int irrigation_init(void);

int irrigation_set_param(
    const char *key,
    const char *value
);

int irrigation_update_sensor(const SensorSnapshot *sample);

int irrigation_manual(
    const char *action
);

int irrigation_update(void);

int irrigation_get_info(
    char *buffer,
    size_t capacity
);

void irrigation_cleanup(void);
```

---

## 6. Mô phỏng Fertilizer Device

### 6.1. Mục tiêu

Fertilizer Device mô phỏng hệ thống bón phân NPK tự động.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Nhận dữ liệu N, P, K từ Controller.
- Cấu hình ngưỡng NMIN, PMIN, KMIN.
- Cấu hình nồng độ phân bón.
- Cấu hình thể tích dung dịch.
- Tính khối lượng phân bón.
- Bật/tắt chế độ tự động.
- Thực hiện bón phân thủ công.
- Tự động đánh giá nhu cầu bón phân.

### 6.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef FERTILIZER_H
#define FERTILIZER_H

typedef struct {
    double nmin;
    double pmin;
    double kmin;

    double concentration_g_per_l;
    double volume_l;

    int auto_enabled;
} FertilizerConfig;

typedef struct {
    int power_on;
    int fertilizing;

    double current_n;
    double current_p;
    double current_k;

    int sensor_data_valid;

    time_t last_sensor_update;

    FertilizerConfig config;
} FertilizerDevice;

#endif
```

### 6.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `NMIN` | Ngưỡng Nitrogen tối thiểu | mg/kg |
| `PMIN` | Ngưỡng Phosphorus tối thiểu | mg/kg |
| `KMIN` | Ngưỡng Potassium tối thiểu | mg/kg |
| `CONCENTRATION_G_PER_L` | Nồng độ phân bón | g/L |
| `VOLUME_L` | Thể tích dung dịch | L |
| `AUTO_ENABLED` | Bật/tắt chế độ tự động | ON/OFF |

Giá trị mặc định đề xuất:

```text
NMIN = 20
PMIN = 15
KMIN = 25

CONCENTRATION_G_PER_L = 2.5
VOLUME_L = 5

AUTO_ENABLED = OFF
```

### 6.4. Nhận dữ liệu cảm biến

Cập nhật đồng thời N, P, K từ một `SENSOR_SAMPLE`. Từ chối mẫu thiếu trường và giữ nguyên snapshot cũ.

### 6.5. Thuật toán bón phân tự động

Thuật toán cơ bản:

```text
IF power_on == 0:
    STOP

IF auto_enabled == 0:
    STOP

IF sensor_data_invalid:
    STOP

IF sensor_data_is_stale:
    STOP

IF N < NMIN OR P < PMIN OR K < KMIN:
    START FERTILIZING
```

Nếu tất cả các giá trị đã đạt ngưỡng yêu cầu, thiết bị không thực hiện bón phân.

Tuy nhiên, không nên bón liên tục mỗi lần vòng lặp cập nhật chạy. Cần có cơ chế kiểm soát chu kỳ bón phân.

Đề xuất:

1. Kiểm tra dữ liệu N, P, K.
2. Nếu một hoặc nhiều thông số thấp hơn ngưỡng, xác định nhu cầu bón.
3. Kiểm tra thiết bị có đang trong quá trình bón hay không.
4. Kiểm tra thời gian nghỉ tối thiểu giữa hai lần bón.
5. Nếu đủ điều kiện, thực hiện một chu kỳ bón.
6. Kết thúc chu kỳ và ghi nhận thời điểm bón gần nhất.
7. Chờ dữ liệu cảm biến mới để đánh giá lại.

Tham số nội bộ: mỗi chu kỳ bón kéo dài `FERTILIZE_DURATION_SEC` = 5 giây, sau đó nghỉ `FERTILIZER_COOLDOWN_SEC` = 60 giây.

Snapshot hợp lệ được xét một lần. Mẫu đến lúc đang bón, cooldown hoặc override không được để dành để bón sau.

### 6.6. Tính khối lượng phân bón

Khối lượng phân bón mô phỏng được tính theo:

\[
m = C \times V
\]

Trong đó:

- \(C\): Nồng độ phân bón (g/L).
- \(V\): Thể tích dung dịch (L).
- \(m\): Khối lượng phân bón (g).

Ví dụ:

\[
m = 2.5 \times 5 = 12.5\text{ g}
\]

Cần kiểm tra:

- `CONCENTRATION_G_PER_L` lớn hơn 0.
- `VOLUME_L` lớn hơn 0.
- Kết quả tính toán nằm trong giới hạn mô phỏng.

### 6.7. Điều khiển thủ công

Hỗ trợ action:

```text
FERTILIZE
```

Ví dụ:

```text
MANUAL|6|TOKEN_F|FERTILIZE|-
```

Khi nhận lệnh:

1. Kiểm tra thiết bị đang bật nguồn.
2. Kiểm tra cấu hình nồng độ và thể tích hợp lệ.
3. Kiểm tra thiết bị không đang bón.
4. Kiểm tra quy tắc Manual Override.
5. Thực hiện một chu kỳ bón.
6. Tính khối lượng phân bón.
7. Cập nhật trạng thái và thời điểm bón gần nhất.

Không được thực hiện bón phân liên tục nếu Controller gửi lặp lại request. Lệnh `FERTILIZE` đến khi đang bón hoặc đang trong thời gian nghỉ bị từ chối; Server trả `ERROR|<id>|INVALID_STATE|Fertilizer is busy or cooling down`.

### 6.8. GET_INFO

Ví dụ:

```text

POWER=ON
FERTILIZING=NO

AUTO_ENABLED=ON

NMIN=20
PMIN=15
KMIN=25

CURRENT_N=30
CURRENT_P=20
CURRENT_K=25

CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
FERTILIZER_MASS_G=12.5
```

### 6.9. API

```c
int fertilizer_init(void);

int fertilizer_set_param(
    const char *key,
    const char *value
);

int fertilizer_update_sensor(const SensorSnapshot *sample);

int fertilizer_manual(
    const char *action
);

int fertilizer_update(void);

int fertilizer_get_info(
    char *buffer,
    size_t capacity
);

void fertilizer_cleanup(void);
```

---

## 7. Mô phỏng Light Device

### 7.1. Mục tiêu

Light Device mô phỏng hệ thống đèn hỗ trợ quá trình quang hợp của cây trồng.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Bật/tắt đèn.
- Cấu hình công suất.
- Cấu hình lịch bật/tắt.
- Bật/tắt chế độ lịch.
- Điều khiển thủ công.
- Tự động bật/tắt theo lịch.
- Xử lý xung đột giữa điều khiển thủ công và lịch tự động.

### 7.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef LIGHT_H
#define LIGHT_H

typedef struct {
    int start_hour;
    int start_minute;

    int end_hour;
    int end_minute;

    int schedule_enabled;
    int power_watt;
} LightConfig;

typedef struct {
    int power_on;
    int light_on;

    LightConfig config;

    int manual_override;
    time_t override_until;
} LightDevice;

#endif
```

### 7.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `POWER_WATT` | Công suất đèn | W |
| `SCHEDULE` | Lịch bật/tắt | HH:MM-HH:MM |
| `SCHEDULE_ENABLED` | Bật/tắt chế độ lịch | ON/OFF |

Giá trị mặc định đề xuất:

```text
POWER_WATT = 60
SCHEDULE = 18:00-22:00
SCHEDULE_ENABLED = OFF
```

### 7.4. Thuật toán điều khiển theo lịch

Ví dụ:

```text
SCHEDULE = 18:00-22:00
```

Quy tắc:

- Từ 18:00 đến trước 22:00: bật đèn.
- Từ 22:00 trở đi: tắt đèn.
- Ngoài khoảng thời gian cấu hình: tắt đèn.

Thuật toán:

```text
IF power_on == 0:
    TURN LIGHT OFF
    STOP

IF schedule_enabled == 0:
    STOP

IF manual_override_is_active:
    STOP

IF current_time is inside schedule:
    TURN LIGHT ON
ELSE:
    TURN LIGHT OFF
```

Cần xử lý cả trường hợp lịch đi qua nửa đêm, ví dụ:

```text
SCHEDULE = 22:00-06:00
```

Trong trường hợp này, đèn hoạt động từ 22:00 đến trước 06:00 ngày hôm sau.

### 7.5. Điều khiển thủ công

Hỗ trợ:

```text
LIGHT_ON
LIGHT_OFF
```

Ví dụ:

```text
MANUAL|7|TOKEN_L|LIGHT_ON|-
MANUAL|8|TOKEN_L|LIGHT_OFF|-
```

Khi điều khiển thủ công:

- Kiểm tra thiết bị đang bật nguồn.
- Cập nhật trạng thái đèn.
- Tạm thời không để thuật toán lịch tự động ghi đè.
- Sau khi hết thời gian override, trở lại điều khiển theo lịch nếu `SCHEDULE_ENABLED = ON`.

Thời gian override là `MANUAL_OVERRIDE_SEC` = 60 giây.

### 7.6. GET_INFO

Ví dụ:

```text

POWER=ON
LIGHT_STATE=ON

POWER_WATT=60

SCHEDULE_ENABLED=ON
SCHEDULE=18:00-22:00
```

### 7.7. API

```c
int light_init(void);

int light_set_param(
    const char *key,
    const char *value
);

int light_manual(
    const char *action
);

int light_update(void);

int light_get_info(
    char *buffer,
    size_t capacity
);

void light_cleanup(void);
```

---

## 8. Quản lý trạng thái nguồn và thiết bị

### 8.1. Mục tiêu

Mỗi thiết bị cần có trạng thái nguồn và trạng thái hoạt động riêng.

Không được coi việc bật nguồn đồng nghĩa với việc cơ cấu bên trong luôn hoạt động.

Ví dụ:

```text
Irrigation:
    POWER = ON
    PUMP_STATE = OFF

Fertilizer:
    POWER = ON
    FERTILIZING = NO

Light:
    POWER = ON
    LIGHT_STATE = OFF
```

### 8.2. CONTROL

Device Logic cần xử lý yêu cầu bật/tắt nguồn do Device Server chuyển tới.

Ví dụ:

```text
CONTROL|3|TOKEN_I|POWER|ON
CONTROL|4|TOKEN_I|POWER|OFF
```

Quy tắc:

Khi bật nguồn:

- Cập nhật `power_on = 1`.
- Cho phép logic tự động hoạt động nếu được bật.
- Không nhất thiết phải bật máy bơm hoặc đèn ngay lập tức.

Khi tắt nguồn:

- Cập nhật `power_on = 0`. Sensor dừng lấy mẫu; khi bật lại lấy mẫu mới. Sensor không hỗ trợ MANUAL.
- Dừng máy bơm.
- Dừng hoạt động bón phân.
- Tắt đèn.
- Không cho phép thuật toán tự động bật lại cơ cấu khi nguồn đang tắt.

### 8.3. API

```c
int device_logic_set_power(int enabled);
```

Các hàm này có thể được triển khai riêng cho từng loại thiết bị nếu cấu trúc nội bộ khác nhau.

---

## 9. Quản lý cấu hình thiết bị

### 9.1. Mục tiêu

Device Logic phải tiếp nhận và kiểm tra các tham số do Controller gửi đến.

Controller có thể kiểm tra dữ liệu trước khi gửi, nhưng Device Logic vẫn phải kiểm tra lại để bảo vệ trạng thái thiết bị.

### 9.2. Quy tắc kiểm tra

| Thiết bị | Parameter | Điều kiện |
|---|---|---|
| Irrigation | `HMIN` | 0–100 |
| Irrigation | `HMAX` | 0–100 và lớn hơn HMIN |
| Sensor | `SAMPLE_INTERVAL_MIN` | Số nguyên 1–10 |
| Irrigation | `WATER_DURATION_SEC` | Lớn hơn 0 |
| Irrigation | `SCHEDULE` | Đúng format giờ |
| Irrigation | `AUTO_ENABLED` | ON hoặc OFF |
| Fertilizer | `NMIN` | 0–1000 mg/kg |
| Fertilizer | `PMIN` | 0–1000 mg/kg |
| Fertilizer | `KMIN` | 0–1000 mg/kg |
| Fertilizer | `CONCENTRATION_G_PER_L` | Lớn hơn 0 |
| Fertilizer | `VOLUME_L` | Lớn hơn 0 |
| Fertilizer | `AUTO_ENABLED` | ON hoặc OFF |
| Light | `POWER_WATT` | Lớn hơn 0 |
| Light | `SCHEDULE` | Đúng format giờ |
| Light | `SCHEDULE_ENABLED` | ON hoặc OFF |

Miền N/P/K và các ngưỡng NMIN/PMIN/KMIN là 0–1000 mg/kg theo file 00, mục 3.7.

### 9.3. Cập nhật cấu hình an toàn

Khi cập nhật nhiều tham số có quan hệ với nhau, cần tránh trạng thái cấu hình không hợp lệ.

Ví dụ:

```text
HMIN = 30
HMAX = 70
```

Nếu `HMIN = 80` trong khi HMAX bằng 70, từ chối. Dùng `HUMIDITY_RANGE|80,90` để thay cả cặp trong cùng lần kiểm tra và lưu.

Không được để cấu hình cuối cùng rơi vào trạng thái:

```text
HMIN >= HMAX
```

### 9.4. API

```c
int config_validate(
    const char *device_type,
    const char *key,
    const char *value
);

int config_update(
    const char *key,
    const char *value
);
```

---

## 10. Nhận dữ liệu cảm biến từ Controller

### 10.1. Mục tiêu

Irrigation và Fertilizer không tự tạo dữ liệu cảm biến đầu vào.

Controller chịu trách nhiệm lấy dữ liệu từ Sensor và chuyển tiếp đến các thiết bị sử dụng dữ liệu đó.

Người 3 chịu trách nhiệm tiếp nhận và sử dụng snapshot được chuyển tới.

### 10.2. Mẫu cảm biến

Dùng `SENSOR_SAMPLE` theo file 00, mục 3.8. Người 1 parse payload thành `SensorSnapshot`; Người 3 kiểm tra nguồn, miền giá trị, tuổi mẫu và ID trùng trước khi cập nhật.

### 10.3. Kiểm tra dữ liệu

Tuổi mẫu tối đa `SENSOR_FRESH_SEC` tính từ lúc Sensor lấy mẫu. Mẫu lặp không gia hạn. Khi mẫu hết hạn, ngừng tự động dựa trên mẫu và dừng bơm đang chạy do tự động hoặc lịch.

### 10.4. Cấu trúc SensorSnapshot

Định nghĩa dùng chung trong `sensor_snapshot.h`:

```c
#ifndef SENSOR_SNAPSHOT_H
#define SENSOR_SNAPSHOT_H

#include <time.h>

typedef struct {
    char source_id[32];
    char sample_id[54];
    double humidity;
    double nitrogen;
    double phosphorus;
    double potassium;
    time_t timestamp;
    unsigned int age_sec;
    int valid;
} SensorSnapshot;

#endif
```

Controller có thể dùng cùng cấu trúc để lưu snapshot. Device Logic của Irrigation và Fertilizer chỉ sử dụng các trường cần thiết.

### 10.5. API

```c
int irrigation_update_sensor(const SensorSnapshot *sample);

int fertilizer_update_sensor(const SensorSnapshot *sample);
```

---

## 11. Điều khiển thủ công và tự động

### 11.1. Mục tiêu

Một thiết bị có thể nhận lệnh thủ công từ Controller trong khi chế độ tự động đang bật.

Cần có quy tắc rõ ràng để tránh hai cơ chế liên tục ghi đè trạng thái của nhau.

### 11.2. Chính sách đề xuất

Sử dụng cơ chế **Manual Override**:

- Khi nhận lệnh thủ công hợp lệ, thực hiện lệnh ngay.
- Ghi nhận thời điểm bắt đầu override.
- Trong thời gian override, thuật toán tự động không được ghi đè trạng thái do người dùng đặt.
- Khi hết thời gian override, thiết bị quay lại chế độ tự động nếu chế độ đó vẫn được bật.
- Nếu người dùng tắt nguồn, mọi hoạt động phải dừng ngay.

Thời gian override đề xuất:

```text
MANUAL_OVERRIDE_SEC = 60
```

Áp dụng chung cho Irrigation, Fertilizer và Light. Mỗi lệnh thủ công mới tính lại 60 giây.

Đây là tham số nội bộ, không nhất thiết phải cho Controller cấu hình trong phiên bản đầu.

### 11.3. Quy tắc ưu tiên

Thứ tự ưu tiên:

1. Tắt nguồn thiết bị.
2. Điều khiển thủ công đang trong thời gian override.
3. Điều khiển tự động.
4. Trạng thái chờ.

Ví dụ:

```text
IF power_on == 0:
    STOP ALL ACTUATORS

ELSE IF manual_override_is_active:
    KEEP MANUAL STATE

ELSE IF auto_enabled:
    RUN AUTOMATIC LOGIC

ELSE:
    KEEP CURRENT STATE
```

Đối với Light, điều kiện tự động là `SCHEDULE_ENABLED`.

### 11.4. Lưu ý

Người 3 cần thống nhất với Người 1 về cách trả response khi:

- Lệnh manual không hợp lệ.
- Thiết bị đang tắt nguồn.
- Thiết bị đang bận.
- Không thể thực hiện thao tác do trạng thái hiện tại.

Device Logic chỉ trả kết quả nghiệp vụ. Device Server chịu trách nhiệm đóng gói thành response protocol.

---

## 12. Mô phỏng hoạt động và trạng thái thiết bị

### 12.1. Mục tiêu

Các thiết bị không chỉ thay đổi biến trạng thái mà cần mô phỏng được quá trình hoạt động.

Ví dụ:

- Máy bơm đang tưới trong 10 giây.
- Fertilizer đang thực hiện một chu kỳ bón.
- Đèn đang bật trong khoảng thời gian lịch.
- Sensor cập nhật dữ liệu sau mỗi chu kỳ lấy mẫu.

### 12.2. Irrigation

Khi máy bơm bật:

```text
PUMP_STATE = ON
```

Sau khi hết `WATER_DURATION_SEC`:

```text
PUMP_STATE = OFF
```

Cần lưu thời điểm bắt đầu tưới để xác định thời lượng đã trôi qua.

Không sử dụng `sleep(WATER_DURATION_SEC)` trong xử lý request vì sẽ chặn Device Server.

### 12.3. Fertilizer

Khi bắt đầu bón:

```text
FERTILIZING = YES
```

Sau khi hoàn tất chu kỳ:

```text
FERTILIZING = NO
```

Cần lưu:

- Thời điểm bắt đầu.
- Thời lượng chu kỳ.
- Khối lượng phân bón mô phỏng.
- Thời điểm hoàn thành gần nhất.

### 12.4. Light

Trạng thái đèn được cập nhật theo lịch hoặc lệnh manual.

Công suất tiêu thụ tức thời mô phỏng:

\[
P_{\text{current}} =
\begin{cases}
P_{\text{rated}}, & \text{nếu đèn đang bật}\\
0, & \text{nếu đèn đang tắt}
\end{cases}
\]

Trong đó:

- \(P_{\text{rated}}\): Công suất định mức (W).
- \(P_{\text{current}}\): Công suất tức thời mô phỏng (W).

### 12.5. Cập nhật không chặn

`device_logic_update()` được gọi mỗi `SCHEDULER_TICK_SEC` = 1 giây.

Các quá trình có thời lượng phải sử dụng thời gian thực để kiểm tra trạng thái, không chặn luồng xử lý mạng.

Ví dụ:

```text
device_logic_update()
    |
    +--> Update Sensor Sampling
    |
    +--> Update Irrigation Pump Timer
    |
    +--> Update Fertilizer Cycle
    |
    +--> Update Light Schedule
    |
    +--> Check Manual Override
```

---

## 13. Lưu cấu hình thiết bị

### 13.1. Mục tiêu

Các tham số cấu hình cần được giữ lại sau khi Device Simulator tắt và chạy lại.

Ví dụ:

- HMIN, HMAX.
- Lịch tưới.
- Thời lượng tưới.
- NMIN, PMIN, KMIN.
- Nồng độ phân bón.
- Thể tích dung dịch.
- Công suất đèn.
- Lịch đèn.

### 13.2. Cấu trúc thư mục

Dùng file khởi động trong `config/` và file override `data/devices/<device_id>/settings.conf`. Thứ tự đọc và trách nhiệm lưu theo file 00, mục 4.6.

### 13.3. Ví dụ file cấu hình Irrigation

```text
HMIN=30
HMAX=70
WATER_DURATION_SEC=10
SCHEDULE=06:00,17:30
AUTO_ENABLED=ON
```

### 13.4. Ví dụ file cấu hình Fertilizer

```text
NMIN=20
PMIN=15
KMIN=25
CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
AUTO_ENABLED=ON
```

### 13.5. Ví dụ file cấu hình Light

```text
POWER_WATT=60
SCHEDULE=18:00-22:00
SCHEDULE_ENABLED=ON
```

### 13.6. Yêu cầu

- Đọc cấu hình khi khởi động.
- Kiểm tra dữ liệu trước khi sử dụng.
- Nếu file runtime chưa có, dùng cấu hình nền đã đọc từ file khởi động.
- Nếu file lỗi, không làm chương trình crash.
- Lưu cấu hình sau khi cập nhật thành công.
- Không lưu password hoặc token trong file cấu hình Device Logic.

Nên ghi vào file tạm rồi đổi tên sang file chính sau khi ghi thành công để giảm nguy cơ hỏng dữ liệu khi chương trình bị dừng đột ngột.

Việc lưu password thuộc trách nhiệm của module Authentication/Device Server, không thuộc Device Logic.

---

## 14. Cung cấp thông tin thiết bị cho Device Server

### 14.1. Mục tiêu

Device Server cần lấy thông tin hiện tại của thiết bị để trả lời request `GET_INFO`.

Device Logic phải cung cấp dữ liệu thực tế đang được mô phỏng, không sử dụng chuỗi response hard-code cố định.

### 14.2. Thông tin Sensor

```text
POWER=ON
SENSOR_DATA_VALID=YES
HUMIDITY=45
N=30
P=20
K=25
SAMPLE_INTERVAL_MIN=5
LAST_UPDATE=1796821200
SAMPLE_ID=abc123.1
SAMPLE_AGE_SEC=2
```

### 14.3. Thông tin Irrigation

```text

POWER=ON
PUMP_STATE=OFF

AUTO_ENABLED=ON

HMIN=30
HMAX=70
SCHEDULE=06:00,17:30
WATER_DURATION_SEC=10

CURRENT_HUMIDITY=45
SENSOR_DATA_VALID=YES
```

### 14.4. Thông tin Fertilizer

```text

POWER=ON
FERTILIZING=NO

AUTO_ENABLED=ON

NMIN=20
PMIN=15
KMIN=25

CURRENT_N=30
CURRENT_P=20
CURRENT_K=25

CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
FERTILIZER_MASS_G=12.5
```

### 14.5. Thông tin Light

```text

POWER=ON
LIGHT_STATE=OFF

POWER_WATT=60

SCHEDULE_ENABLED=ON
SCHEDULE=18:00-22:00
```

Các khối trên liệt kê trường theo từng dòng để dễ đọc. `device_logic_get_info()` chỉ trả `KEY=VALUE;KEY=VALUE` kèm NUL. Server tự ghép Request ID, Device ID và Device Type vào vỏ INFO.

---

## 15. Xử lý command từ Controller

### 15.1. Các command cần hỗ trợ

| Command | Trách nhiệm Device Logic |
|---|---|
| `GET_INFO` | Cung cấp trạng thái và cấu hình |
| `CONTROL` | Bật/tắt nguồn |
| `SET_PARAM` | Cập nhật tham số |
| `MANUAL` | Thực hiện thao tác thủ công |
| `CHANGE_PASSWORD` | Không xử lý; thuộc Authentication/Server |

### 15.2. CONTROL

Ví dụ:

```text
CONTROL|3|TOKEN_I|POWER|ON
CONTROL|4|TOKEN_I|POWER|OFF
```

Device Logic kiểm tra trạng thái hiện tại và cập nhật nguồn.

### 15.3. SET_PARAM

Ví dụ:

```text
SET_PARAM|9|TOKEN_I|HMIN|30
SET_PARAM|10|TOKEN_I|HMAX|70
SET_PARAM|11|TOKEN_I|AUTO_ENABLED|ON
```

Đối với dữ liệu cảm biến:

```text
SET_PARAM|30|TOKEN_I|SENSOR_SAMPLE|DEV-S01,abc123.1,2,45
```

Device Logic phải phân biệt:

- Tham số cấu hình do người dùng thiết lập.
- Dữ liệu cảm biến được Controller chuyển tiếp.

### 15.4. MANUAL

Các action thống nhất:

| Thiết bị | Action |
|---|---|
| Irrigation | `PUMP_ON` |
| Irrigation | `PUMP_OFF` |
| Fertilizer | `FERTILIZE` |
| Light | `LIGHT_ON` |
| Light | `LIGHT_OFF` |

Device Logic cần kiểm tra action có phù hợp với loại thiết bị hay không.

### 15.5. Quy tắc xử lý

- Không chấp nhận parameter không thuộc thiết bị.
- Không chấp nhận action không hợp lệ.
- Không cập nhật cấu hình nếu giá trị sai.
- Không thực hiện hoạt động khi thiết bị tắt nguồn.
- Không giả định command thành công trước khi logic xử lý xong.
- Trả mã kết quả nghiệp vụ để Device Server tạo response.

---

## 16. Cấu trúc file phụ trách

Đề xuất:

```text
include/
    device_logic.h
    device_state.h
    sensor.h
    sensor_snapshot.h
    irrigation.h
    fertilizer.h
    light.h
    device_config.h

src/
    device_logic/
        device_logic.c
        device_state.c
        sensor.c
        irrigation.c
        fertilizer.c
        light.c
        device_config.c
        automatic_controller.c
        manual_controller.c
        sensor_snapshot.c
```

### 16.1. `device_logic.c`

Phụ trách:

- Khởi tạo Device Logic.
- Xác định loại thiết bị.
- Điều phối API đến module tương ứng.
- Lấy thông tin thiết bị.
- Cập nhật trạng thái.
- Giải phóng tài nguyên.

### 16.2. `device_state.c`

Phụ trách:

- Quản lý trạng thái nguồn.
- Quản lý trạng thái cơ cấu hoạt động.
- Cập nhật trạng thái bật/tắt.
- Kiểm tra trạng thái trước khi thực hiện thao tác.

### 16.3. `sensor.c`

Phụ trách:

- Khởi tạo dữ liệu cảm biến.
- Sinh dữ liệu mô phỏng.
- Lấy mẫu theo chu kỳ.
- Kiểm tra giới hạn dữ liệu.
- Cung cấp snapshot cho Device Server.

### 16.4. `irrigation.c`

Phụ trách:

- Cấu hình tưới nước.
- Nhận độ ẩm từ Controller.
- Điều khiển máy bơm.
- Kiểm tra ngưỡng HMIN/HMAX.
- Điều khiển theo lịch.
- Điều khiển thủ công.
- Cập nhật trạng thái tưới.

### 16.5. `fertilizer.c`

Phụ trách:

- Cấu hình NPK.
- Nhận N/P/K từ Controller.
- Kiểm tra ngưỡng NMIN/PMIN/KMIN.
- Tính khối lượng phân bón.
- Điều khiển chu kỳ bón.
- Điều khiển thủ công.
- Kiểm soát thời gian nghỉ giữa các lần bón.

### 16.6. `light.c`

Phụ trách:

- Cấu hình công suất.
- Cấu hình lịch bật/tắt.
- Kiểm tra thời gian hiện tại.
- Bật/tắt đèn tự động.
- Điều khiển thủ công.
- Xử lý Manual Override.

### 16.7. `automatic_controller.c`

Phụ trách:

- Gọi các thuật toán tự động.
- Kiểm tra trạng thái nguồn.
- Kiểm tra dữ liệu cảm biến.
- Kiểm tra Manual Override.
- Điều phối hoạt động theo chu kỳ.

### 16.8. `manual_controller.c`

Phụ trách:

- Tiếp nhận action manual.
- Kiểm tra action.
- Kiểm tra trạng thái thiết bị.
- Thực hiện thao tác.
- Thiết lập thời gian override.

### 16.9. `device_config.c`

Phụ trách:

- Đọc cấu hình.
- Kiểm tra cấu hình.
- Cập nhật cấu hình.
- Lưu cấu hình.
- Khôi phục cấu hình mặc định khi cần.

---

## 17. API cần bàn giao

### 17.1. API chung

```c
int device_logic_init(const DeviceConfig *config);

int device_logic_get_info(
    char *buffer,
    size_t capacity
);

int device_logic_set_power(int enabled);

int device_logic_set_param(
    const char *key,
    const char *value
);

int device_logic_manual(
    const char *action,
    const char *argument
);

int device_logic_apply_snapshot(const SensorSnapshot *sample);

void device_logic_update(void);

void device_logic_cleanup(void);
```

### 17.2. Sensor

```c
int sensor_init(void);

int sensor_get_data(
    SensorData *data
);

int sensor_update(void);

void sensor_cleanup(void);
```

### 17.3. Irrigation

```c
int irrigation_init(void);

int irrigation_set_param(
    const char *key,
    const char *value
);

int irrigation_update_sensor(const SensorSnapshot *sample);

int irrigation_manual(
    const char *action
);

int irrigation_update(void);

int irrigation_get_info(
    char *buffer,
    size_t capacity
);

void irrigation_cleanup(void);
```

### 17.4. Fertilizer

```c
int fertilizer_init(void);

int fertilizer_set_param(
    const char *key,
    const char *value
);

int fertilizer_update_sensor(const SensorSnapshot *sample);

int fertilizer_manual(
    const char *action
);

int fertilizer_update(void);

int fertilizer_get_info(
    char *buffer,
    size_t capacity
);

void fertilizer_cleanup(void);
```

### 17.5. Light

```c
int light_init(void);

int light_set_param(
    const char *key,
    const char *value
);

int light_manual(
    const char *action
);

int light_update(void);

int light_get_info(
    char *buffer,
    size_t capacity
);

void light_cleanup(void);
```

Chữ ký API có thể được điều chỉnh, nhưng phải thống nhất với Người 1 trước khi tích hợp.

---

## 18. Phối hợp với các thành viên

### 18.1. Với Người 1 – Device Server

Người 3 cần thống nhất:

- Cách Device Server gọi Device Logic.
- Cách khởi tạo logic theo từng loại thiết bị.
- Cách gọi `GET_INFO`.
- Cách gọi `CONTROL`.
- Cách gọi `SET_PARAM`.
- Cách gọi `MANUAL`.
- Quy ước mã trả về khi xử lý thành công hoặc thất bại.
- Format dữ liệu thông tin thiết bị.
- Cách cập nhật trạng thái thiết bị sau mỗi command.

Người 3 không tự xử lý TCP framing, token hoặc authentication.

Người 1 không tự triển khai thuật toán nghiệp vụ của thiết bị.

### 18.2. Với Người 2 – Controller Client

Người 3 cần thống nhất:

- Tên parameter của từng thiết bị.
- Đơn vị của từng parameter.
- Format lịch tưới.
- Format lịch đèn.
- Các action manual.
- Các key nhận dữ liệu cảm biến.
- Cấu trúc SensorSnapshot.
- Quy tắc xác định dữ liệu cảm biến hợp lệ.
- Quy tắc freshness timeout.
- Các trường xuất hiện trong `GET_INFO`.

Người 2 chịu trách nhiệm lấy dữ liệu Sensor và chuyển tiếp tới Irrigation/Fertilizer.

Người 3 chịu trách nhiệm tiếp nhận dữ liệu và thực hiện thuật toán tự động.

### 18.3. Các file cần thống nhất

| File | Người phụ trách chính | Người cần phối hợp |
|---|---|---|
| `protocol.h` | Người 1 | Người 2, Người 3 |
| `framing.h` | Người 1 | Người 2 |
| `device_logic.h` | Người 3 | Người 1 |
| `sensor.h` | Người 3 | Người 1, Người 2 |
| `irrigation.h` | Người 3 | Người 1, Người 2 |
| `fertilizer.h` | Người 3 | Người 1, Người 2 |
| `light.h` | Người 3 | Người 1, Người 2 |
| `sensor_snapshot.h` | Người 3 | Người 2 |
| `README.md` | Cả nhóm | Cả nhóm |

---

## 19. Các bước triển khai

### Giai đoạn 1: Thiết kế cấu trúc dữ liệu

- Xây dựng `DeviceState`.
- Xây dựng cấu trúc SensorData.
- Xây dựng cấu trúc IrrigationConfig.
- Xây dựng cấu trúc FertilizerConfig.
- Xây dựng cấu trúc LightConfig.
- Thống nhất API với Người 1.

Kết quả: Có cấu trúc dữ liệu và API rõ ràng cho từng loại thiết bị.

### Giai đoạn 2: Sensor Simulation

- Khởi tạo dữ liệu cảm biến.
- Sinh dữ liệu mô phỏng.
- Kiểm tra giới hạn dữ liệu.
- Lấy mẫu theo chu kỳ.
- Cung cấp dữ liệu cho `GET_INFO`.

Kết quả: Sensor có thể tạo và cung cấp dữ liệu cảm biến thay đổi theo thời gian.

### Giai đoạn 3: Irrigation Logic

- Xây dựng cấu hình tưới.
- Nhận độ ẩm từ Controller.
- Kiểm tra dữ liệu cảm biến.
- Xây dựng thuật toán HMIN/HMAX.
- Xây dựng tưới theo lịch.
- Xây dựng điều khiển thủ công.
- Xử lý Manual Override.

Kết quả: Irrigation có thể tưới nước tự động và thủ công.

### Giai đoạn 4: Fertilizer Logic

- Xây dựng cấu hình NPK.
- Nhận dữ liệu N/P/K.
- Kiểm tra ngưỡng.
- Tính khối lượng phân bón.
- Xây dựng chu kỳ bón phân.
- Xây dựng điều khiển thủ công.
- Kiểm soát thời gian nghỉ giữa các lần bón.

Kết quả: Fertilizer có thể đánh giá nhu cầu và thực hiện bón phân mô phỏng.

### Giai đoạn 5: Light Logic

- Xây dựng cấu hình công suất.
- Xây dựng cấu hình lịch.
- Kiểm tra thời gian.
- Bật/tắt đèn theo lịch.
- Điều khiển thủ công.
- Xử lý Manual Override.

Kết quả: Light có thể hoạt động theo lịch và theo lệnh người dùng.

### Giai đoạn 6: Configuration và Device State

- Xây dựng kiểm tra tham số.
- Cập nhật cấu hình.
- Lưu cấu hình.
- Đọc cấu hình khi khởi động.
- Quản lý trạng thái nguồn.
- Quản lý trạng thái cơ cấu hoạt động.

Kết quả: Các thiết bị giữ được cấu hình và trạng thái hợp lệ.

### Giai đoạn 7: Tích hợp Device Server

- Tích hợp API với Người 1.
- Xử lý `GET_INFO`.
- Xử lý `CONTROL`.
- Xử lý `SET_PARAM`.
- Xử lý `MANUAL`.
- Kiểm tra mã kết quả.
- Kiểm tra trạng thái sau khi xử lý command.

Kết quả: Device Server có thể điều khiển logic của từng thiết bị.

### Giai đoạn 8: Tích hợp Controller

- Nhận dữ liệu Sensor qua Controller.
- Kiểm tra SensorSnapshot.
- Nhận độ ẩm tại Irrigation.
- Nhận N/P/K tại Fertilizer.
- Kiểm tra thuật toán tự động.
- Kiểm tra các thao tác thủ công.
- Kiểm tra thông tin trả về Controller.

Kết quả: Hệ thống hoạt động đồng bộ giữa Controller và các Device Simulator.

### Giai đoạn 9: Kiểm thử và hoàn thiện

- Kiểm thử từng module độc lập.
- Kiểm thử cấu hình.
- Kiểm thử dữ liệu cảm biến.
- Kiểm thử thuật toán tự động.
- Kiểm thử điều khiển thủ công.
- Kiểm thử lỗi đầu vào.
- Kiểm thử khi thiết bị mất dữ liệu cảm biến.
- Kiểm thử end-to-end.

---

## 20. Test bắt buộc

### 20.1. Sensor Simulation

- [ ] Sensor khởi tạo được dữ liệu ban đầu.
- [ ] Sensor sinh được dữ liệu mô phỏng.
- [ ] Humidity nằm trong khoảng 0–100.
- [ ] N/P/K không âm.
- [ ] Dữ liệu thay đổi theo chu kỳ lấy mẫu.
- [ ] GET_INFO trả dữ liệu mới nhất.
- [ ] Không cập nhật dữ liệu liên tục ngoài chu kỳ.
- [ ] Từ chối `SAMPLE_INTERVAL_MIN` ngoài khoảng 1–10.
- [ ] Có thể đặt dữ liệu test khi chạy chế độ mô phỏng.
- [ ] Sensor không làm chặn xử lý request mạng.

### 20.2. Irrigation Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật HMIN.
- [ ] Cập nhật HMAX.
- [ ] Từ chối HMIN không hợp lệ.
- [ ] Từ chối HMAX không hợp lệ.
- [ ] Từ chối cấu hình HMIN >= HMAX.
- [ ] Nhận được độ ẩm qua SENSOR_SAMPLE.
- [ ] Độ ẩm dưới HMIN làm bật máy bơm khi đủ điều kiện.
- [ ] Độ ẩm đạt HMAX làm tắt máy bơm.
- [ ] Độ ẩm nằm giữa hai ngưỡng giữ trạng thái.
- [ ] Dữ liệu cảm biến không hợp lệ không kích hoạt tự động.
- [ ] Dữ liệu quá cũ không kích hoạt tự động.
- [ ] Tưới theo lịch đúng thời điểm khi độ ẩm `<= HMAX`, không tưới khi độ ẩm `> HMAX`.
- [ ] Mỗi mốc lịch chỉ kích hoạt một lần.
- [ ] Máy bơm tự tắt sau thời lượng cấu hình.
- [ ] Manual PUMP_ON hoạt động.
- [ ] Manual PUMP_OFF hoạt động.
- [ ] Không bật máy bơm khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.3. Fertilizer Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật NMIN.
- [ ] Cập nhật PMIN.
- [ ] Cập nhật KMIN.
- [ ] Cập nhật nồng độ.
- [ ] Cập nhật thể tích.
- [ ] Từ chối giá trị âm.
- [ ] Nhận đồng thời N/P/K qua SENSOR_SAMPLE và xử lý đúng mẫu lặp.
- [ ] Dữ liệu không hợp lệ không kích hoạt tự động.
- [ ] Dữ liệu quá cũ không kích hoạt tự động.
- [ ] Phát hiện nhu cầu bón khi N/P/K thấp hơn ngưỡng.
- [ ] Không bón liên tục trong mỗi vòng lặp.
- [ ] Kiểm soát thời gian nghỉ giữa hai lần bón.
- [ ] Tính đúng khối lượng phân bón.
- [ ] Manual FERTILIZE hoạt động.
- [ ] Không bón phân khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.4. Light Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật công suất.
- [ ] Cập nhật lịch bật/tắt.
- [ ] Từ chối lịch sai format.
- [ ] Bật đèn đúng thời điểm.
- [ ] Tắt đèn đúng thời điểm.
- [ ] Xử lý lịch đi qua nửa đêm.
- [ ] Manual LIGHT_ON hoạt động.
- [ ] Manual LIGHT_OFF hoạt động.
- [ ] Không bật đèn khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.5. Device State

- [ ] Bật nguồn thiết bị thành công.
- [ ] Tắt nguồn thiết bị thành công.
- [ ] Tắt nguồn làm dừng cơ cấu hoạt động.
- [ ] Không tự bật cơ cấu khi nguồn tắt.
- [ ] Trạng thái GET_INFO phản ánh đúng trạng thái nội bộ.

### 20.6. Configuration

- [ ] Đọc được cấu hình khi khởi động.
- [ ] Sử dụng mặc định khi chưa có file cấu hình.
- [ ] Từ chối tham số không hợp lệ.
- [ ] Lưu cấu hình sau khi cập nhật thành công.
- [ ] Cấu hình còn sau khi khởi động lại.
- [ ] File cấu hình lỗi không làm chương trình crash.
- [ ] Không lưu password hoặc token trong file cấu hình.

### 20.7. Integration

- [ ] Device Server gọi được Device Logic.
- [ ] GET_INFO trả đúng dữ liệu.
- [ ] CONTROL cập nhật đúng trạng thái.
- [ ] SET_PARAM cập nhật đúng tham số.
- [ ] MANUAL thực hiện đúng action.
- [ ] Controller chuyển tiếp được dữ liệu cảm biến.
- [ ] Irrigation nhận đúng độ ẩm.
- [ ] Fertilizer nhận đúng N/P/K.
- [ ] Các thuật toán tự động sử dụng dữ liệu được chuyển tiếp.
- [ ] Lỗi logic không làm Device Server crash.

---

## 21. Kịch bản demo bắt buộc

Người 3 cần phối hợp với Người 1 và Người 2 để thực hiện kịch bản end-to-end.

### Bước 1: Khởi động các Device Simulator

Chạy mỗi lệnh trong một terminal riêng. Trong demo tự động, khởi động Sensor sau khi hai thiết bị đích đã cấu hình xong.

```text
./device_simulator config/sensor.conf
./device_simulator config/irrigation.conf
./device_simulator config/fertilizer.conf
./device_simulator config/light.conf
```

Các thiết bị khởi tạo trạng thái và đọc cấu hình.

### Bước 2: Kiểm tra Sensor

Dùng fixture cố định 25% → 75%, chu kỳ 1 phút. Chuẩn bị cấu hình và đăng nhập hai thiết bị đích trước khi lấy mẫu đầu. Mẫu đầu:

```text
HUMIDITY = 25
N = 15
P = 10
K = 20
```

Controller gửi `GET_INFO` và nhận dữ liệu.

### Bước 3: Cấu hình Irrigation

Đặt:

```text
HMIN = 30
HMAX = 70
WATER_DURATION_SEC = 90
AUTO_ENABLED = ON
```

### Bước 4: Chuyển tiếp độ ẩm

Controller gửi:

```text
Mẫu độ ẩm = 25%
```

Irrigation nhận dữ liệu và đánh giá:

```text
25 < 30
```

Kết quả:

```text
PUMP_STATE = ON
```

### Bước 5: Kiểm tra điều kiện dừng tưới

Giá trị 90 giây ở bước 3 dành cho demo, để mẫu sau đến trước timer. Ghi nhận log dừng do HMAX.

Controller chuyển tiếp dữ liệu mới:

```text
Mẫu độ ẩm = 75%, SAMPLE_ID mới
```

Irrigation đánh giá:

```text
75 >= 70
```

Kết quả:

```text
PUMP_STATE = OFF
```

### Bước 6: Cấu hình Fertilizer

Đặt:

```text
NMIN = 20
PMIN = 15
KMIN = 25

CONCENTRATION_G_PER_L = 2.5
VOLUME_L = 5

AUTO_ENABLED = ON
```

### Bước 7: Chuyển tiếp N/P/K

Controller gửi:

```text
Mẫu N/P/K = 15/10/20 mg/kg
```

Fertilizer đánh giá:

```text
N < NMIN
P < PMIN
K < KMIN
```

Kết quả:

```text
FERTILIZING = YES
FERTILIZER_MASS_G = 12.5
```

Sau khi hoàn thành chu kỳ:

```text
FERTILIZING = NO
```

### Bước 8: Cấu hình Light

Đặt:

```text
POWER_WATT = 60
SCHEDULE = 18:00-22:00
SCHEDULE_ENABLED = ON
```

Thay đổi thời gian mô phỏng hoặc sử dụng chế độ test để kiểm tra:

- Đèn bật trong khoảng lịch.
- Đèn tắt ngoài khoảng lịch.

### Bước 9: Kiểm tra điều khiển thủ công

Thực hiện:

```text
PUMP_ON
PUMP_OFF
FERTILIZE
LIGHT_ON
LIGHT_OFF
```

Kiểm tra trạng thái thiết bị và quy tắc Manual Override.

### Bước 10: Kiểm tra tắt nguồn

Tắt nguồn từng thiết bị.

Kiểm tra:

- Máy bơm dừng.
- Quá trình bón phân dừng.
- Đèn tắt.
- Thuật toán tự động không tự kích hoạt cơ cấu khi nguồn đang tắt.

### Bước 11: Kiểm tra lưu cấu hình

Thoát và chạy lại Device Simulator.

Kiểm tra các tham số cấu hình đã thiết lập vẫn được giữ lại.

---

## 22. Tiêu chí hoàn thành

Người 3 được xem là hoàn thành khi:

- [ ] Thiết kế được cấu trúc Device Logic.
- [ ] Có API rõ ràng để Device Server gọi.
- [ ] Sensor mô phỏng được dữ liệu.
- [ ] Sensor lấy mẫu theo chu kỳ.
- [ ] Irrigation quản lý được trạng thái máy bơm.
- [ ] Irrigation nhận được dữ liệu độ ẩm.
- [ ] Irrigation thực hiện được tưới tự động.
- [ ] Irrigation thực hiện được tưới theo lịch.
- [ ] Irrigation hỗ trợ điều khiển thủ công.
- [ ] Fertilizer quản lý được trạng thái bón phân.
- [ ] Fertilizer nhận được dữ liệu N/P/K.
- [ ] Fertilizer thực hiện được bón phân tự động.
- [ ] Fertilizer tính được khối lượng phân bón.
- [ ] Fertilizer hỗ trợ điều khiển thủ công.
- [ ] Light quản lý được trạng thái đèn.
- [ ] Light điều khiển được theo lịch.
- [ ] Light hỗ trợ điều khiển thủ công.
- [ ] Có cơ chế Manual Override.
- [ ] Các thiết bị kiểm tra dữ liệu cảm biến hợp lệ.
- [ ] Các thiết bị xử lý dữ liệu cảm biến quá cũ.
- [ ] Cấu hình được lưu và khôi phục.
- [ ] GET_INFO trả đúng trạng thái thực tế.
- [ ] Tích hợp thành công với Người 1 và Người 2.

---

## 23. Sản phẩm bàn giao

Người 3 cần bàn giao:

1. Source code Device Logic.
2. Module Sensor Simulation.
3. Module Sensor Sampling.
4. Module Irrigation Logic.
5. Module Fertilizer Logic.
6. Module Light Logic.
7. Module Automatic Controller.
8. Module Manual Controller.
9. Module Device State Manager.
10. Module Configuration Manager.
11. Module Sensor Snapshot.
12. Các file cấu hình mẫu.
13. Header/API để Người 1 tích hợp Device Server.
14. Hướng dẫn build và run.
15. Hướng dẫn cấu hình từng thiết bị.
16. Danh sách test và kết quả.
17. Ảnh chụp terminal chứng minh các chức năng.

=======
# NHIỆM VỤ NGƯỜI 3

# Device Logic, Sensor Simulation và Automatic Control

## 1. Mục tiêu

Phụ trách toàn bộ logic hoạt động bên trong các thiết bị thuộc dự án **Ứng dụng mô phỏng điều khiển hệ thống chăm sóc vườn cây tự động**.

Xây dựng module `device_logic` bằng C trên Linux, cho phép các Device Simulator mô phỏng hoạt động của:

1. Sensor Device – Thiết bị cảm biến.
2. Irrigation Device – Thiết bị tưới nước.
3. Fertilizer Device – Thiết bị bón phân NPK.
4. Light Device – Thiết bị đèn quang hợp.

Người 3 chịu trách nhiệm:

- Mô phỏng dữ liệu cảm biến.
- Quản lý trạng thái hoạt động của thiết bị.
- Quản lý và kiểm tra các thông số cấu hình.
- Xử lý yêu cầu nghiệp vụ do Device Server chuyển tới.
- Xây dựng thuật toán tưới nước tự động.
- Xây dựng thuật toán bón phân tự động.
- Xây dựng thuật toán điều khiển đèn theo lịch.
- Xử lý xung đột giữa điều khiển thủ công và tự động.
- Quản lý dữ liệu cảm biến nhận từ Controller.
- Cung cấp thông tin và trạng thái thiết bị cho Device Server.

Người 3 **không phụ trách**:

- TCP Server.
- UDP Discovery Responder.
- TCP framing.
- Authentication và quản lý token.
- Quản lý TCP session.
- Giao diện CLI phía Controller.
- Quản lý vườn cây.
- UDP Discovery Client.
- TCP Client.
- Chuyển tiếp dữ liệu cảm biến qua mạng giữa các thiết bị.

Người 3 chỉ tập trung vào logic bên trong thiết bị. Việc nhận request từ Controller, kiểm tra giao thức và gửi response qua TCP do Người 1 phụ trách.

---

## 2. Kiến trúc và trách nhiệm

### 2.1. Vị trí của Device Logic

Device Logic là thành phần xử lý hoạt động bên trong từng thiết bị mô phỏng.

Device Server nhận request từ Controller, kiểm tra giao thức và xác thực, sau đó gọi API tương ứng của Device Logic.

```text
                  CONTROLLER
                       |
                       v
                TCP CONNECTION
                       |
                       v
                DEVICE SERVER
                  (NGƯỜI 1)
                       |
              Validate Request
                       |
              Check Authentication
                       |
                       v
                 DEVICE LOGIC
                  (NGƯỜI 3)
                       |
          +------------+------------+
          |            |            |
          v            v            v
       SENSOR      IRRIGATION   FERTILIZER
       LOGIC         LOGIC        LOGIC
          |            |            |
          +------------+------------+
                       |
                       v
                   LIGHT LOGIC
```

Nguyên tắc phân chia:

- Device Server chịu trách nhiệm giao tiếp mạng.
- Device Logic chịu trách nhiệm xử lý nghiệp vụ.
- Device Server không tự thực hiện thuật toán tưới nước, bón phân hoặc điều khiển đèn.
- Device Logic không trực tiếp tạo TCP socket hoặc xử lý UDP packet.
- Device Logic cung cấp API để Device Server gọi.
- Device Logic không phụ thuộc vào giao diện CLI của Controller.

### 2.2. Luồng hoạt động tổng thể

Ví dụ khi Controller gửi yêu cầu bật máy bơm:

```text
CONTROLLER
    |
    | CONTROL|3|TOKEN_I|POWER|ON
    |
    v
DEVICE SERVER
    |
    v
CHECK TOKEN
    |
    v
VALIDATE REQUEST
    |
    v
CALL DEVICE LOGIC
    |
    v
UPDATE DEVICE POWER
    |
    v
RETURN RESULT
    |
    v
DEVICE SERVER
    |
    v
SEND RESPONSE
    |
    v
CONTROLLER
```

Ví dụ khi Irrigation nhận dữ liệu cảm biến:

```text
CONTROLLER
    |
    | SET_PARAM|30|TOKEN_I|SENSOR_HUMIDITY|45
    |
    v
DEVICE SERVER
    |
    v
AUTHENTICATION
    |
    v
DEVICE LOGIC
    |
    v
UPDATE SENSOR SNAPSHOT
    |
    v
IRRIGATION LOGIC
    |
    v
EVALUATE AUTOMATIC CONDITION
    |
    v
UPDATE PUMP STATE
```

### 2.3. Các thành phần chính

| Thành phần | Trách nhiệm |
|---|---|
| Device State Manager | Quản lý trạng thái thiết bị |
| Sensor Logic | Mô phỏng dữ liệu cảm biến |
| Sensor Sampler | Lấy mẫu dữ liệu theo chu kỳ |
| Irrigation Logic | Xử lý hoạt động tưới nước |
| Fertilizer Logic | Xử lý hoạt động bón phân |
| Light Logic | Xử lý hoạt động đèn |
| Automatic Controller | Điều phối thuật toán tự động |
| Manual Controller | Xử lý thao tác thủ công |
| Configuration Manager | Quản lý và kiểm tra cấu hình |
| Sensor Snapshot Manager | Lưu dữ liệu cảm biến nhận từ Controller |
| Device Information | Cung cấp trạng thái thiết bị cho Server |

---

## 3. Thiết kế cấu trúc Device Logic

### 3.1. Nguyên tắc thiết kế

Mỗi thiết bị có một loại logic riêng, nhưng sử dụng chung một số cấu trúc và quy tắc xử lý.

Yêu cầu thiết kế:

- Các thiết bị có thể hoạt động độc lập.
- Logic thiết bị không phụ thuộc vào TCP socket.
- Có thể gọi logic từ Device Server thông qua API.
- Có thể kiểm thử logic mà không cần chạy Controller.
- Có thể mở rộng thêm loại thiết bị trong tương lai.

### 3.2. Cấu trúc dữ liệu chung

Đề xuất:

```c
#ifndef DEVICE_LOGIC_H
#define DEVICE_LOGIC_H

typedef enum {
    DEVICE_SENSOR,
    DEVICE_IRRIGATION,
    DEVICE_FERTILIZER,
    DEVICE_LIGHT
} DeviceType;

typedef struct {
    char device_id[64];
    char device_name[128];

    DeviceType type;

    int power_on;
} DeviceState;

#endif
```

Không nhầm lẫn các trạng thái:

- `power_on`: Thiết bị có được bật nguồn hay không.
- `pump_on`: Máy bơm có đang hoạt động hay không.
- `light_on`: Đèn có đang phát sáng hay không.
- `fertilizing`: Thiết bị có đang thực hiện quá trình bón phân hay không.

Ví dụ:

```text
Irrigation:
    power_on = 1
    pump_on  = 0

Light:
    power_on = 1
    light_on = 1
```

Thiết bị có thể đang bật nguồn nhưng cơ cấu hoạt động bên trong không nhất thiết đang chạy.

### 3.3. API chung

Đề xuất:

```c
int device_logic_init(void);

int device_logic_get_info(
    char *buffer,
    size_t capacity
);

int device_logic_set_power(int enabled);

int device_logic_set_param(
    const char *key,
    const char *value
);

int device_logic_manual(
    const char *action,
    const char *argument
);

void device_logic_update(void);

void device_logic_cleanup(void);
```

Các API này là định hướng. Có thể tách thành API riêng cho từng loại thiết bị.

**Yêu cầu:** Người 3 phải thống nhất với Người 1 cách gọi các hàm này từ Device Server trước khi triển khai.

---

## 4. Mô phỏng Sensor Device

### 4.1. Mục tiêu

Sensor Device mô phỏng thiết bị thu thập các thông số môi trường đất để cung cấp dữ liệu cho hệ thống chăm sóc cây trồng.

Các thông số cần mô phỏng:

| Thông số | Ý nghĩa | Đơn vị |
|---|---|---|
| `HUMIDITY` | Độ ẩm đất | % |
| `N` | Nitrogen | Theo thang đo mô phỏng |
| `P` | Phosphorus | Theo thang đo mô phỏng |
| `K` | Potassium | Theo thang đo mô phỏng |
| `SAMPLE_INTERVAL_MIN` | Chu kỳ lấy mẫu | Phút |

Các giá trị N, P, K sử dụng cùng thang đo với các ngưỡng mà thiết bị Fertilizer sử dụng.

Trong phiên bản đầu, không cần mô phỏng cảm biến vật lý thật. Có thể sử dụng dữ liệu giả lập được sinh bằng thuật toán ngẫu nhiên có giới hạn.

### 4.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef SENSOR_H
#define SENSOR_H

#include <time.h>

typedef struct {
    double humidity;

    double nitrogen;
    double phosphorus;
    double potassium;

    int sample_interval_min;

    time_t last_update;
    int valid;
} SensorData;

typedef struct {
    SensorData current;
} SensorDevice;

#endif
```

### 4.3. Sinh dữ liệu cảm biến

Sensor cần tạo dữ liệu ban đầu khi khởi động.

Ví dụ:

```text
HUMIDITY = 45
N = 30
P = 20
K = 25
```

Sau đó, Sensor cập nhật dữ liệu theo chu kỳ lấy mẫu.

Có thể sử dụng giá trị ngẫu nhiên có giới hạn để mô phỏng sự thay đổi của môi trường.

Ví dụ:

```text
Humidity: 45 -> 43 -> 46 -> 42 -> 40
Nitrogen: 30 -> 29 -> 30 -> 28 -> 27
Phosphorus: 20 -> 20 -> 19 -> 21 -> 20
Potassium: 25 -> 24 -> 26 -> 25 -> 24
```

Không nên tạo dữ liệu hoàn toàn độc lập giữa các lần lấy mẫu vì môi trường thực tế thường thay đổi dần theo thời gian.

Có thể sử dụng:

```text
new_value = old_value + random_delta
```

Trong đó `random_delta` nằm trong một khoảng nhỏ. Sau khi cập nhật cần kiểm tra giá trị nằm trong giới hạn hợp lệ.

Ví dụ:

```c
new_humidity = old_humidity + random_delta;
```

Không sử dụng `rand()` làm nguồn ngẫu nhiên bảo mật cho password hoặc token. Tuy nhiên, đối với dữ liệu môi trường mô phỏng không mang tính bảo mật, có thể sử dụng bộ sinh số giả ngẫu nhiên thông thường.

### 4.4. Chu kỳ lấy mẫu

Đề xuất mặc định:

```text
SAMPLE_INTERVAL_MIN = 5
```

Miền hợp lệ: số nguyên 1–10 phút.

Sensor chỉ cập nhật dữ liệu khi đến chu kỳ lấy mẫu.

Trong lúc chờ, các request `GET_INFO` vẫn có thể trả về snapshot mới nhất.

```text
TIME 10:00:00
    |
    v
SENSOR SAMPLE
    |
    v
HUMIDITY = 45
N = 30
P = 20
K = 25
    |
    v
WAIT
    |
    v
TIME 10:05:00
    |
    v
SENSOR SAMPLE
    |
    v
UPDATE VALUES
```

Dùng `clock_gettime(CLOCK_MONOTONIC)` để đo chu kỳ lấy mẫu và mọi thời lượng. Giờ hệ thống chỉ dùng cho `LAST_UPDATE`, lịch và log. Các trường `time_t` dùng để đo thời lượng (như `last_sensor_update`, `override_until`) lưu số giây của đồng hồ monotonic.

Không sử dụng vòng lặp `sleep()` dài làm cản trở việc Device Server xử lý các request mạng. Việc cập nhật cảm biến nên được gọi định kỳ từ vòng lặp chính hoặc cơ chế cập nhật không chặn.

### 4.5. Điều chỉnh dữ liệu mô phỏng

Để thuận tiện cho việc demo, nên hỗ trợ:

- Sinh dữ liệu ngẫu nhiên.
- Đặt giá trị cảm biến thủ công khi chạy chế độ test.
- Thiết lập giá trị ban đầu từ file cấu hình.

Ví dụ:

```text
HUMIDITY=25
N=15
P=10
K=20
SAMPLE_INTERVAL_MIN=5
```

Chức năng đặt giá trị thủ công nên được giới hạn trong chế độ mô phỏng hoặc kiểm thử, tránh nhầm lẫn với dữ liệu được sinh tự động.

### 4.6. GET_INFO

Khi Device Server gọi API lấy thông tin, Sensor trả dữ liệu hiện tại.

Ví dụ nội dung:

```text
DEVICE_ID=DEV-S01
DEVICE_TYPE=SENSOR
HUMIDITY=45
N=30
P=20
K=25
SAMPLE_INTERVAL_MIN=5
LAST_UPDATE=10:30:00
```

Device Server chịu trách nhiệm chuyển dữ liệu này thành response theo protocol đã thống nhất.

### 4.7. API

```c
int sensor_init(void);

int sensor_get_data(
    SensorData *data
);

int sensor_update(void);

int sensor_set_sample_interval(
    int interval_min
);

int sensor_set_simulated_value(
    const SensorData *data
);

void sensor_cleanup(void);
```

---

## 5. Mô phỏng Irrigation Device

### 5.1. Mục tiêu

Irrigation Device mô phỏng hệ thống tưới nước tự động cho cây trồng.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Bật/tắt máy bơm.
- Cấu hình ngưỡng độ ẩm.
- Cấu hình lịch tưới.
- Cấu hình thời lượng tưới.
- Bật/tắt chế độ tự động.
- Điều khiển máy bơm thủ công.
- Nhận dữ liệu độ ẩm từ Controller.
- Tự động đánh giá điều kiện tưới.

### 5.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef IRRIGATION_H
#define IRRIGATION_H

#define MAX_SCHEDULES 10

typedef struct {
    int hour;
    int minute;
} IrrigationTime;

typedef struct {
    int hmin;
    int hmax;

    int water_duration_sec;

    IrrigationTime schedules[MAX_SCHEDULES];
    int schedule_count;

    int auto_enabled;
} IrrigationConfig;

typedef struct {
    int power_on;
    int pump_on;

    double current_humidity;

    int sensor_data_valid;

    time_t last_sensor_update;

    IrrigationConfig config;
} IrrigationDevice;

#endif
```

### 5.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `HMIN` | Ngưỡng độ ẩm thấp | % |
| `HMAX` | Ngưỡng độ ẩm cao | % |
| `SCHEDULE` | Lịch tưới | HH:MM |
| `WATER_DURATION_SEC` | Thời lượng tưới | Giây |
| `AUTO_ENABLED` | Bật/tắt chế độ tự động | ON/OFF |

Giá trị mặc định đề xuất:

```text
HMIN = 30
HMAX = 70
WATER_DURATION_SEC = 10
SCHEDULE = 06:00,17:30
AUTO_ENABLED = OFF
```

### 5.4. Thuật toán tưới nước tự động

Irrigation nhận dữ liệu độ ẩm từ Controller thông qua:

```text
SET_PARAM|<request_id>|<token>|SENSOR_HUMIDITY|<value>
```

Ví dụ:

```text
SET_PARAM|30|TOKEN_I|SENSOR_HUMIDITY|25
```

Sau khi nhận dữ liệu, Device Logic cập nhật giá trị độ ẩm hiện tại.

Thuật toán:

```text
IF power_on == 0:
    STOP

IF auto_enabled == 0:
    STOP

IF sensor_data_invalid:
    STOP

IF sensor_data_is_stale:
    STOP

IF humidity < HMIN:
    START PUMP

ELSE IF humidity >= HMAX:
    STOP PUMP

ELSE:
    KEEP CURRENT PUMP STATE
```

Điều kiện cấu hình:

\[
0 \leq HMIN < HMAX \leq 100
\]

Đây là cơ chế điều khiển có hai ngưỡng:

- Khi độ ẩm thấp hơn HMIN, bắt đầu tưới.
- Khi độ ẩm đạt hoặc vượt HMAX, dừng tưới.
- Khi độ ẩm nằm giữa hai ngưỡng, giữ trạng thái máy bơm hiện tại.

Ví dụ với `HMIN = 30`, `HMAX = 70`:

| Độ ẩm | Hành động |
|---|---|
| Dưới 30% | Bật máy bơm |
| Từ 30% đến dưới 70% | Giữ trạng thái hiện tại |
| Từ 70% trở lên | Tắt máy bơm |

### 5.5. Điều khiển theo lịch

Ngoài điều khiển dựa trên độ ẩm, Irrigation hỗ trợ tưới theo lịch.

Ví dụ:

```text
SCHEDULE=06:00,17:30
```

Thiết bị kiểm tra thời gian hiện tại và xác định có đến thời điểm tưới hay không.

Khi đến lịch:

1. Kiểm tra thiết bị đang bật nguồn.
2. Kiểm tra chế độ tự động.
3. Kiểm tra dữ liệu cảm biến còn hợp lệ.
4. Kiểm tra điều kiện tưới theo chính sách của nhóm.
5. Bật máy bơm.
6. Tưới trong thời lượng cấu hình.
7. Tắt máy bơm.

Phải lưu thông tin lần thực hiện gần nhất để mỗi mốc lịch chỉ kích hoạt một lần trong ngày.

Trong phiên bản đầu, có thể quy định lịch tưới là thời điểm kiểm tra và thực hiện tưới nếu độ ẩm `<= HMAX`. Không tưới theo lịch khi độ ẩm đã vượt HMAX. Ngưỡng dừng `>= HMAX` ở mục 5.4 chỉ được đánh giá khi nhận snapshot mới.

### 5.6. Điều khiển thủ công

Hỗ trợ:

```text
PUMP_ON
PUMP_OFF
```

Ví dụ:

```text
MANUAL|4|TOKEN_I|PUMP_ON|-
MANUAL|5|TOKEN_I|PUMP_OFF|-
```

Khi điều khiển thủ công:

- Nếu thiết bị đang tắt nguồn, không cho phép bật máy bơm.
- Nếu đang bật nguồn, cho phép điều khiển máy bơm.
- Trạng thái máy bơm phải được cập nhật ngay.
- Phải có quy tắc rõ ràng giữa Manual và Automatic.

Đề xuất chính sách **Manual Override**:

Khi người dùng thực hiện thao tác thủ công, trạng thái máy bơm được điều khiển theo lệnh thủ công. Thuật toán tự động không được ghi đè trạng thái đó trong một khoảng thời gian override đã thống nhất.

Sau khi hết thời gian override, thiết bị trở lại chế độ tự động nếu `AUTO_ENABLED = ON`.

Thời gian override là `MANUAL_OVERRIDE_SEC` = 60 giây. Trong thời gian này, tưới theo ngưỡng và theo lịch đều không được thực hiện.

Máy bơm bật bằng bất kỳ cách nào (tự động, lịch, thủ công) đều tự tắt sau `WATER_DURATION_SEC`.

### 5.7. GET_INFO

Ví dụ:

```text
DEVICE_ID=DEV-I01
DEVICE_TYPE=IRRIGATION

POWER=ON
PUMP_STATE=OFF

AUTO_ENABLED=ON

HMIN=30
HMAX=70

SCHEDULE=06:00,17:30
WATER_DURATION_SEC=10

CURRENT_HUMIDITY=45
SENSOR_DATA_VALID=YES
```

### 5.8. API

```c
int irrigation_init(void);

int irrigation_set_param(
    const char *key,
    const char *value
);

int irrigation_update_sensor(
    double humidity,
    time_t timestamp
);

int irrigation_manual(
    const char *action
);

int irrigation_update(void);

int irrigation_get_info(
    char *buffer,
    size_t capacity
);

void irrigation_cleanup(void);
```

---

## 6. Mô phỏng Fertilizer Device

### 6.1. Mục tiêu

Fertilizer Device mô phỏng hệ thống bón phân NPK tự động.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Nhận dữ liệu N, P, K từ Controller.
- Cấu hình ngưỡng NMIN, PMIN, KMIN.
- Cấu hình nồng độ phân bón.
- Cấu hình thể tích dung dịch.
- Tính khối lượng phân bón.
- Bật/tắt chế độ tự động.
- Thực hiện bón phân thủ công.
- Tự động đánh giá nhu cầu bón phân.

### 6.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef FERTILIZER_H
#define FERTILIZER_H

typedef struct {
    double nmin;
    double pmin;
    double kmin;

    double concentration_g_per_l;
    double volume_l;

    int auto_enabled;
} FertilizerConfig;

typedef struct {
    int power_on;
    int fertilizing;

    double current_n;
    double current_p;
    double current_k;

    int sensor_data_valid;

    time_t last_sensor_update;

    FertilizerConfig config;
} FertilizerDevice;

#endif
```

### 6.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `NMIN` | Ngưỡng Nitrogen tối thiểu | Theo thang đo Sensor |
| `PMIN` | Ngưỡng Phosphorus tối thiểu | Theo thang đo Sensor |
| `KMIN` | Ngưỡng Potassium tối thiểu | Theo thang đo Sensor |
| `CONCENTRATION_G_PER_L` | Nồng độ phân bón | g/L |
| `VOLUME_L` | Thể tích dung dịch | L |
| `AUTO_ENABLED` | Bật/tắt chế độ tự động | ON/OFF |

Giá trị mặc định đề xuất:

```text
NMIN = 20
PMIN = 15
KMIN = 25

CONCENTRATION_G_PER_L = 2.5
VOLUME_L = 5

AUTO_ENABLED = OFF
```

### 6.4. Nhận dữ liệu cảm biến

Fertilizer nhận dữ liệu N, P, K từ Controller thông qua các command:

```text
SET_PARAM|<request_id>|<token>|SENSOR_N|<value>
SET_PARAM|<request_id>|<token>|SENSOR_P|<value>
SET_PARAM|<request_id>|<token>|SENSOR_K|<value>
```

Ví dụ:

```text
SET_PARAM|31|TOKEN_F|SENSOR_N|30
SET_PARAM|32|TOKEN_F|SENSOR_P|20
SET_PARAM|33|TOKEN_F|SENSOR_K|25
```

Các giá trị nhận được phải được kiểm tra trước khi cập nhật.

Nên lưu thời điểm nhận snapshot để xác định dữ liệu còn mới hay đã quá cũ.

### 6.5. Thuật toán bón phân tự động

Thuật toán cơ bản:

```text
IF power_on == 0:
    STOP

IF auto_enabled == 0:
    STOP

IF sensor_data_invalid:
    STOP

IF sensor_data_is_stale:
    STOP

IF N < NMIN OR P < PMIN OR K < KMIN:
    START FERTILIZING
```

Nếu tất cả các giá trị đã đạt ngưỡng yêu cầu, thiết bị không thực hiện bón phân.

Tuy nhiên, không nên bón liên tục mỗi lần vòng lặp cập nhật chạy. Cần có cơ chế kiểm soát chu kỳ bón phân.

Đề xuất:

1. Kiểm tra dữ liệu N, P, K.
2. Nếu một hoặc nhiều thông số thấp hơn ngưỡng, xác định nhu cầu bón.
3. Kiểm tra thiết bị có đang trong quá trình bón hay không.
4. Kiểm tra thời gian nghỉ tối thiểu giữa hai lần bón.
5. Nếu đủ điều kiện, thực hiện một chu kỳ bón.
6. Kết thúc chu kỳ và ghi nhận thời điểm bón gần nhất.
7. Chờ dữ liệu cảm biến mới để đánh giá lại.

Tham số nội bộ: mỗi chu kỳ bón kéo dài `FERTILIZE_DURATION_SEC` = 5 giây, sau đó nghỉ `FERTILIZER_COOLDOWN_SEC` = 60 giây.

Snapshot được đánh giá một lần, sau khi nhận đủ `SENSOR_N`, `SENSOR_P`, `SENSOR_K` (gửi theo thứ tự này, trong vòng `IO_TIMEOUT_SEC` = 5 giây kể từ `SENSOR_N`). Bộ dữ liệu thiếu thì bỏ qua. Snapshot đến trong lúc đang bón, nghỉ hoặc override không được để dành để bón sau.

### 6.6. Tính khối lượng phân bón

Khối lượng phân bón mô phỏng được tính theo:

\[
m = C \times V
\]

Trong đó:

- \(C\): Nồng độ phân bón (g/L).
- \(V\): Thể tích dung dịch (L).
- \(m\): Khối lượng phân bón (g).

Ví dụ:

\[
m = 2.5 \times 5 = 12.5\text{ g}
\]

Cần kiểm tra:

- `CONCENTRATION_G_PER_L` lớn hơn 0.
- `VOLUME_L` lớn hơn 0.
- Kết quả tính toán nằm trong giới hạn mô phỏng.

### 6.7. Điều khiển thủ công

Hỗ trợ action:

```text
FERTILIZE
```

Ví dụ:

```text
MANUAL|6|TOKEN_F|FERTILIZE|-
```

Khi nhận lệnh:

1. Kiểm tra thiết bị đang bật nguồn.
2. Kiểm tra cấu hình nồng độ và thể tích hợp lệ.
3. Kiểm tra thiết bị không đang bón.
4. Kiểm tra quy tắc Manual Override.
5. Thực hiện một chu kỳ bón.
6. Tính khối lượng phân bón.
7. Cập nhật trạng thái và thời điểm bón gần nhất.

Không được thực hiện bón phân liên tục nếu Controller gửi lặp lại request. Lệnh `FERTILIZE` đến khi đang bón hoặc đang trong thời gian nghỉ bị từ chối; Server trả `ERROR|<id>|INVALID_ARGUMENT|Fertilizer is busy or cooling down`.

### 6.8. GET_INFO

Ví dụ:

```text
DEVICE_ID=DEV-F01
DEVICE_TYPE=FERTILIZER

POWER=ON
FERTILIZING=NO

AUTO_ENABLED=ON

NMIN=20
PMIN=15
KMIN=25

CURRENT_N=30
CURRENT_P=20
CURRENT_K=25

CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
FERTILIZER_MASS_G=12.5
```

### 6.9. API

```c
int fertilizer_init(void);

int fertilizer_set_param(
    const char *key,
    const char *value
);

int fertilizer_update_sensor(
    double nitrogen,
    double phosphorus,
    double potassium,
    time_t timestamp
);

int fertilizer_manual(
    const char *action
);

int fertilizer_update(void);

int fertilizer_get_info(
    char *buffer,
    size_t capacity
);

void fertilizer_cleanup(void);
```

---

## 7. Mô phỏng Light Device

### 7.1. Mục tiêu

Light Device mô phỏng hệ thống đèn hỗ trợ quá trình quang hợp của cây trồng.

Thiết bị cần hỗ trợ:

- Bật/tắt nguồn.
- Bật/tắt đèn.
- Cấu hình công suất.
- Cấu hình lịch bật/tắt.
- Bật/tắt chế độ lịch.
- Điều khiển thủ công.
- Tự động bật/tắt theo lịch.
- Xử lý xung đột giữa điều khiển thủ công và lịch tự động.

### 7.2. Cấu trúc dữ liệu

Đề xuất:

```c
#ifndef LIGHT_H
#define LIGHT_H

typedef struct {
    int start_hour;
    int start_minute;

    int end_hour;
    int end_minute;

    int schedule_enabled;
    int power_watt;
} LightConfig;

typedef struct {
    int power_on;
    int light_on;

    LightConfig config;

    int manual_override;
    time_t override_until;
} LightDevice;

#endif
```

### 7.3. Các tham số cấu hình

| Parameter | Ý nghĩa | Đơn vị |
|---|---|---|
| `POWER_WATT` | Công suất đèn | W |
| `SCHEDULE` | Lịch bật/tắt | HH:MM-HH:MM |
| `SCHEDULE_ENABLED` | Bật/tắt chế độ lịch | ON/OFF |

Giá trị mặc định đề xuất:

```text
POWER_WATT = 60
SCHEDULE = 18:00-22:00
SCHEDULE_ENABLED = OFF
```

### 7.4. Thuật toán điều khiển theo lịch

Ví dụ:

```text
SCHEDULE = 18:00-22:00
```

Quy tắc:

- Từ 18:00 đến trước 22:00: bật đèn.
- Từ 22:00 trở đi: tắt đèn.
- Ngoài khoảng thời gian cấu hình: tắt đèn.

Thuật toán:

```text
IF power_on == 0:
    TURN LIGHT OFF
    STOP

IF schedule_enabled == 0:
    STOP

IF manual_override_is_active:
    STOP

IF current_time is inside schedule:
    TURN LIGHT ON
ELSE:
    TURN LIGHT OFF
```

Cần xử lý cả trường hợp lịch đi qua nửa đêm, ví dụ:

```text
SCHEDULE = 22:00-06:00
```

Trong trường hợp này, đèn hoạt động từ 22:00 đến trước 06:00 ngày hôm sau.

### 7.5. Điều khiển thủ công

Hỗ trợ:

```text
LIGHT_ON
LIGHT_OFF
```

Ví dụ:

```text
MANUAL|7|TOKEN_L|LIGHT_ON|-
MANUAL|8|TOKEN_L|LIGHT_OFF|-
```

Khi điều khiển thủ công:

- Kiểm tra thiết bị đang bật nguồn.
- Cập nhật trạng thái đèn.
- Tạm thời không để thuật toán lịch tự động ghi đè.
- Sau khi hết thời gian override, trở lại điều khiển theo lịch nếu `SCHEDULE_ENABLED = ON`.

Thời gian override là `MANUAL_OVERRIDE_SEC` = 60 giây.

### 7.6. GET_INFO

Ví dụ:

```text
DEVICE_ID=DEV-L01
DEVICE_TYPE=LIGHT

POWER=ON
LIGHT_STATE=ON

POWER_WATT=60

SCHEDULE_ENABLED=ON
SCHEDULE=18:00-22:00
```

### 7.7. API

```c
int light_init(void);

int light_set_param(
    const char *key,
    const char *value
);

int light_manual(
    const char *action
);

int light_update(void);

int light_get_info(
    char *buffer,
    size_t capacity
);

void light_cleanup(void);
```

---

## 8. Quản lý trạng thái nguồn và thiết bị

### 8.1. Mục tiêu

Mỗi thiết bị cần có trạng thái nguồn và trạng thái hoạt động riêng.

Không được coi việc bật nguồn đồng nghĩa với việc cơ cấu bên trong luôn hoạt động.

Ví dụ:

```text
Irrigation:
    POWER = ON
    PUMP_STATE = OFF

Fertilizer:
    POWER = ON
    FERTILIZING = NO

Light:
    POWER = ON
    LIGHT_STATE = OFF
```

### 8.2. CONTROL

Device Logic cần xử lý yêu cầu bật/tắt nguồn do Device Server chuyển tới.

Ví dụ:

```text
CONTROL|3|TOKEN_I|POWER|ON
CONTROL|4|TOKEN_I|POWER|OFF
```

Quy tắc:

Khi bật nguồn:

- Cập nhật `power_on = 1`.
- Cho phép logic tự động hoạt động nếu được bật.
- Không nhất thiết phải bật máy bơm hoặc đèn ngay lập tức.

Khi tắt nguồn:

- Cập nhật `power_on = 0`.
- Dừng máy bơm.
- Dừng hoạt động bón phân.
- Tắt đèn.
- Không cho phép thuật toán tự động bật lại cơ cấu khi nguồn đang tắt.

### 8.3. API

```c
int device_set_power(int enabled);

int device_get_power(void);
```

Các hàm này có thể được triển khai riêng cho từng loại thiết bị nếu cấu trúc nội bộ khác nhau.

---

## 9. Quản lý cấu hình thiết bị

### 9.1. Mục tiêu

Device Logic phải tiếp nhận và kiểm tra các tham số do Controller gửi đến.

Controller có thể kiểm tra dữ liệu trước khi gửi, nhưng Device Logic vẫn phải kiểm tra lại để bảo vệ trạng thái thiết bị.

### 9.2. Quy tắc kiểm tra

| Thiết bị | Parameter | Điều kiện |
|---|---|---|
| Irrigation | `HMIN` | 0–100 |
| Irrigation | `HMAX` | 0–100 và lớn hơn HMIN |
| Sensor | `SAMPLE_INTERVAL_MIN` | Số nguyên 1–10 |
| Irrigation | `WATER_DURATION_SEC` | Lớn hơn 0 |
| Irrigation | `SCHEDULE` | Đúng format giờ |
| Irrigation | `AUTO_ENABLED` | ON hoặc OFF |
| Fertilizer | `NMIN` | Không âm |
| Fertilizer | `PMIN` | Không âm |
| Fertilizer | `KMIN` | Không âm |
| Fertilizer | `CONCENTRATION_G_PER_L` | Lớn hơn 0 |
| Fertilizer | `VOLUME_L` | Lớn hơn 0 |
| Fertilizer | `AUTO_ENABLED` | ON hoặc OFF |
| Light | `POWER_WATT` | Lớn hơn 0 |
| Light | `SCHEDULE` | Đúng format giờ |
| Light | `SCHEDULE_ENABLED` | ON hoặc OFF |

Các giá trị giới hạn tối đa của N, P, K, công suất và thể tích cần được nhóm thống nhất.

### 9.3. Cập nhật cấu hình an toàn

Khi cập nhật nhiều tham số có quan hệ với nhau, cần tránh trạng thái cấu hình không hợp lệ.

Ví dụ:

```text
HMIN = 30
HMAX = 70
```

Nếu Controller gửi `HMIN = 80` trong khi HMAX vẫn bằng 70, Device Logic phải từ chối cập nhật hoặc yêu cầu cập nhật đồng thời cả hai tham số.

Không được để cấu hình cuối cùng rơi vào trạng thái:

```text
HMIN >= HMAX
```

### 9.4. API

```c
int config_validate(
    const char *device_type,
    const char *key,
    const char *value
);

int config_update(
    const char *key,
    const char *value
);
```

---

## 10. Nhận dữ liệu cảm biến từ Controller

### 10.1. Mục tiêu

Irrigation và Fertilizer không tự tạo dữ liệu cảm biến đầu vào.

Controller chịu trách nhiệm lấy dữ liệu từ Sensor và chuyển tiếp đến các thiết bị sử dụng dữ liệu đó.

Người 3 chịu trách nhiệm tiếp nhận và sử dụng snapshot được chuyển tới.

### 10.2. Các key thống nhất

Đối với Irrigation:

```text
SENSOR_HUMIDITY
```

Đối với Fertilizer:

```text
SENSOR_N
SENSOR_P
SENSOR_K
```

Ví dụ:

```text
SET_PARAM|30|TOKEN_I|SENSOR_HUMIDITY|45

SET_PARAM|31|TOKEN_F|SENSOR_N|30
SET_PARAM|32|TOKEN_F|SENSOR_P|20
SET_PARAM|33|TOKEN_F|SENSOR_K|25
```

### 10.3. Kiểm tra dữ liệu

Irrigation cần kiểm tra:

```text
0 <= HUMIDITY <= 100
```

Fertilizer cần kiểm tra:

```text
N >= 0
P >= 0
K >= 0
```

Ngoài giá trị, cần lưu thời điểm nhận dữ liệu.

Nếu dữ liệu quá cũ:

- Đánh dấu snapshot không còn hợp lệ.
- Không tiếp tục sử dụng dữ liệu cũ để kích hoạt tự động.
- Dừng hoặc đưa thiết bị về trạng thái an toàn theo chính sách đã thống nhất.

Freshness timeout là `SENSOR_FRESH_SEC` = 660 giây, tính từ lúc thiết bị nhận dữ liệu. Controller chỉ chuyển tiếp khi Sensor có mẫu mới (tối đa 10 phút một lần), nên không được đặt giá trị này ngắn hơn chu kỳ lấy mẫu.

Khi snapshot hết hạn, máy bơm đang chạy do tự động hoặc lịch phải tắt; thao tác thủ công không phụ thuộc snapshot.

### 10.4. Cấu trúc SensorSnapshot

Đề xuất dùng chung:

```c
#ifndef SENSOR_SNAPSHOT_H
#define SENSOR_SNAPSHOT_H

#include <time.h>

typedef struct {
    double humidity;

    double nitrogen;
    double phosphorus;
    double potassium;

    time_t timestamp;

    int valid;
} SensorSnapshot;

#endif
```

Controller có thể dùng cùng cấu trúc để lưu snapshot. Device Logic của Irrigation và Fertilizer chỉ sử dụng các trường cần thiết.

### 10.5. API

```c
int irrigation_update_sensor(
    double humidity,
    time_t timestamp
);

int fertilizer_update_sensor(
    double nitrogen,
    double phosphorus,
    double potassium,
    time_t timestamp
);
```

---

## 11. Điều khiển thủ công và tự động

### 11.1. Mục tiêu

Một thiết bị có thể nhận lệnh thủ công từ Controller trong khi chế độ tự động đang bật.

Cần có quy tắc rõ ràng để tránh hai cơ chế liên tục ghi đè trạng thái của nhau.

### 11.2. Chính sách đề xuất

Sử dụng cơ chế **Manual Override**:

- Khi nhận lệnh thủ công hợp lệ, thực hiện lệnh ngay.
- Ghi nhận thời điểm bắt đầu override.
- Trong thời gian override, thuật toán tự động không được ghi đè trạng thái do người dùng đặt.
- Khi hết thời gian override, thiết bị quay lại chế độ tự động nếu chế độ đó vẫn được bật.
- Nếu người dùng tắt nguồn, mọi hoạt động phải dừng ngay.

Thời gian override đề xuất:

```text
MANUAL_OVERRIDE_SEC = 60
```

Áp dụng chung cho Irrigation, Fertilizer và Light. Mỗi lệnh thủ công mới tính lại 60 giây.

Đây là tham số nội bộ, không nhất thiết phải cho Controller cấu hình trong phiên bản đầu.

### 11.3. Quy tắc ưu tiên

Thứ tự ưu tiên:

1. Tắt nguồn thiết bị.
2. Điều khiển thủ công đang trong thời gian override.
3. Điều khiển tự động.
4. Trạng thái chờ.

Ví dụ:

```text
IF power_on == 0:
    STOP ALL ACTUATORS

ELSE IF manual_override_is_active:
    KEEP MANUAL STATE

ELSE IF auto_enabled:
    RUN AUTOMATIC LOGIC

ELSE:
    KEEP CURRENT STATE
```

Đối với Light, điều kiện tự động là `SCHEDULE_ENABLED`.

### 11.4. Lưu ý

Người 3 cần thống nhất với Người 1 về cách trả response khi:

- Lệnh manual không hợp lệ.
- Thiết bị đang tắt nguồn.
- Thiết bị đang bận.
- Không thể thực hiện thao tác do trạng thái hiện tại.

Device Logic chỉ trả kết quả nghiệp vụ. Device Server chịu trách nhiệm đóng gói thành response protocol.

---

## 12. Mô phỏng hoạt động và trạng thái thiết bị

### 12.1. Mục tiêu

Các thiết bị không chỉ thay đổi biến trạng thái mà cần mô phỏng được quá trình hoạt động.

Ví dụ:

- Máy bơm đang tưới trong 10 giây.
- Fertilizer đang thực hiện một chu kỳ bón.
- Đèn đang bật trong khoảng thời gian lịch.
- Sensor cập nhật dữ liệu sau mỗi chu kỳ lấy mẫu.

### 12.2. Irrigation

Khi máy bơm bật:

```text
PUMP_STATE = ON
```

Sau khi hết `WATER_DURATION_SEC`:

```text
PUMP_STATE = OFF
```

Cần lưu thời điểm bắt đầu tưới để xác định thời lượng đã trôi qua.

Không sử dụng `sleep(WATER_DURATION_SEC)` trong xử lý request vì sẽ chặn Device Server.

### 12.3. Fertilizer

Khi bắt đầu bón:

```text
FERTILIZING = YES
```

Sau khi hoàn tất chu kỳ:

```text
FERTILIZING = NO
```

Cần lưu:

- Thời điểm bắt đầu.
- Thời lượng chu kỳ.
- Khối lượng phân bón mô phỏng.
- Thời điểm hoàn thành gần nhất.

### 12.4. Light

Trạng thái đèn được cập nhật theo lịch hoặc lệnh manual.

Công suất tiêu thụ tức thời mô phỏng:

\[
P_{\text{current}} =
\begin{cases}
P_{\text{rated}}, & \text{nếu đèn đang bật}\\
0, & \text{nếu đèn đang tắt}
\end{cases}
\]

Trong đó:

- \(P_{\text{rated}}\): Công suất định mức (W).
- \(P_{\text{current}}\): Công suất tức thời mô phỏng (W).

### 12.5. Cập nhật không chặn

`device_logic_update()` được gọi mỗi `SCHEDULER_TICK_SEC` = 1 giây.

Các quá trình có thời lượng phải sử dụng thời gian thực để kiểm tra trạng thái, không chặn luồng xử lý mạng.

Ví dụ:

```text
device_logic_update()
    |
    +--> Update Sensor Sampling
    |
    +--> Update Irrigation Pump Timer
    |
    +--> Update Fertilizer Cycle
    |
    +--> Update Light Schedule
    |
    +--> Check Manual Override
```

---

## 13. Lưu cấu hình thiết bị

### 13.1. Mục tiêu

Các tham số cấu hình cần được giữ lại sau khi Device Simulator tắt và chạy lại.

Ví dụ:

- HMIN, HMAX.
- Lịch tưới.
- Thời lượng tưới.
- NMIN, PMIN, KMIN.
- Nồng độ phân bón.
- Thể tích dung dịch.
- Công suất đèn.
- Lịch đèn.

### 13.2. Cấu trúc thư mục

Đề xuất:

```text
data/
    DEV-S01/
        sensor.conf

    DEV-I01/
        irrigation.conf

    DEV-F01/
        fertilizer.conf

    DEV-L01/
        light.conf
```

### 13.3. Ví dụ file cấu hình Irrigation

```text
HMIN=30
HMAX=70
WATER_DURATION_SEC=10
SCHEDULE=06:00,17:30
AUTO_ENABLED=ON
```

### 13.4. Ví dụ file cấu hình Fertilizer

```text
NMIN=20
PMIN=15
KMIN=25
CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
AUTO_ENABLED=ON
```

### 13.5. Ví dụ file cấu hình Light

```text
POWER_WATT=60
SCHEDULE=18:00-22:00
SCHEDULE_ENABLED=ON
```

### 13.6. Yêu cầu

- Đọc cấu hình khi khởi động.
- Kiểm tra dữ liệu trước khi sử dụng.
- Nếu file không tồn tại, sử dụng cấu hình mặc định.
- Nếu file lỗi, không làm chương trình crash.
- Lưu cấu hình sau khi cập nhật thành công.
- Không lưu password hoặc token trong file cấu hình Device Logic.

Nên ghi vào file tạm rồi đổi tên sang file chính sau khi ghi thành công để giảm nguy cơ hỏng dữ liệu khi chương trình bị dừng đột ngột.

Việc lưu password thuộc trách nhiệm của module Authentication/Device Server, không thuộc Device Logic.

---

## 14. Cung cấp thông tin thiết bị cho Device Server

### 14.1. Mục tiêu

Device Server cần lấy thông tin hiện tại của thiết bị để trả lời request `GET_INFO`.

Device Logic phải cung cấp dữ liệu thực tế đang được mô phỏng, không sử dụng chuỗi response hard-code cố định.

### 14.2. Thông tin Sensor

```text
DEVICE_ID=DEV-S01
DEVICE_TYPE=SENSOR
HUMIDITY=45
N=30
P=20
K=25
SAMPLE_INTERVAL_MIN=5
LAST_UPDATE=10:30:00
```

### 14.3. Thông tin Irrigation

```text
DEVICE_ID=DEV-I01
DEVICE_TYPE=IRRIGATION

POWER=ON
PUMP_STATE=OFF

AUTO_ENABLED=ON

HMIN=30
HMAX=70
SCHEDULE=06:00,17:30
WATER_DURATION_SEC=10

CURRENT_HUMIDITY=45
SENSOR_DATA_VALID=YES
```

### 14.4. Thông tin Fertilizer

```text
DEVICE_ID=DEV-F01
DEVICE_TYPE=FERTILIZER

POWER=ON
FERTILIZING=NO

AUTO_ENABLED=ON

NMIN=20
PMIN=15
KMIN=25

CURRENT_N=30
CURRENT_P=20
CURRENT_K=25

CONCENTRATION_G_PER_L=2.5
VOLUME_L=5
FERTILIZER_MASS_G=12.5
```

### 14.5. Thông tin Light

```text
DEVICE_ID=DEV-L01
DEVICE_TYPE=LIGHT

POWER=ON
LIGHT_STATE=OFF

POWER_WATT=60

SCHEDULE_ENABLED=ON
SCHEDULE=18:00-22:00
```

Device Logic có thể trả dữ liệu theo cấu trúc hoặc buffer nội bộ. Device Server chịu trách nhiệm chuyển đổi sang format `INFO` theo protocol.

---

## 15. Xử lý command từ Controller

### 15.1. Các command cần hỗ trợ

| Command | Trách nhiệm Device Logic |
|---|---|
| `GET_INFO` | Cung cấp trạng thái và cấu hình |
| `CONTROL` | Bật/tắt nguồn |
| `SET_PARAM` | Cập nhật tham số |
| `MANUAL` | Thực hiện thao tác thủ công |
| `CHANGE_PASSWORD` | Không xử lý; thuộc Authentication/Server |

### 15.2. CONTROL

Ví dụ:

```text
CONTROL|3|TOKEN_I|POWER|ON
CONTROL|4|TOKEN_I|POWER|OFF
```

Device Logic kiểm tra trạng thái hiện tại và cập nhật nguồn.

### 15.3. SET_PARAM

Ví dụ:

```text
SET_PARAM|9|TOKEN_I|HMIN|30
SET_PARAM|10|TOKEN_I|HMAX|70
SET_PARAM|11|TOKEN_I|AUTO_ENABLED|ON
```

Đối với dữ liệu cảm biến:

```text
SET_PARAM|30|TOKEN_I|SENSOR_HUMIDITY|45
```

Device Logic phải phân biệt:

- Tham số cấu hình do người dùng thiết lập.
- Dữ liệu cảm biến được Controller chuyển tiếp.

### 15.4. MANUAL

Các action thống nhất:

| Thiết bị | Action |
|---|---|
| Irrigation | `PUMP_ON` |
| Irrigation | `PUMP_OFF` |
| Fertilizer | `FERTILIZE` |
| Light | `LIGHT_ON` |
| Light | `LIGHT_OFF` |

Device Logic cần kiểm tra action có phù hợp với loại thiết bị hay không.

### 15.5. Quy tắc xử lý

- Không chấp nhận parameter không thuộc thiết bị.
- Không chấp nhận action không hợp lệ.
- Không cập nhật cấu hình nếu giá trị sai.
- Không thực hiện hoạt động khi thiết bị tắt nguồn.
- Không giả định command thành công trước khi logic xử lý xong.
- Trả mã kết quả nghiệp vụ để Device Server tạo response.

---

## 16. Cấu trúc file phụ trách

Đề xuất:

```text
include/
    device_logic.h
    device_state.h
    sensor.h
    sensor_snapshot.h
    irrigation.h
    fertilizer.h
    light.h
    device_config.h

src/
    device_logic/
        device_logic.c
        device_state.c
        sensor.c
        irrigation.c
        fertilizer.c
        light.c
        device_config.c
        automatic_controller.c
        manual_controller.c
        sensor_snapshot.c
```

### 16.1. `device_logic.c`

Phụ trách:

- Khởi tạo Device Logic.
- Xác định loại thiết bị.
- Điều phối API đến module tương ứng.
- Lấy thông tin thiết bị.
- Cập nhật trạng thái.
- Giải phóng tài nguyên.

### 16.2. `device_state.c`

Phụ trách:

- Quản lý trạng thái nguồn.
- Quản lý trạng thái cơ cấu hoạt động.
- Cập nhật trạng thái bật/tắt.
- Kiểm tra trạng thái trước khi thực hiện thao tác.

### 16.3. `sensor.c`

Phụ trách:

- Khởi tạo dữ liệu cảm biến.
- Sinh dữ liệu mô phỏng.
- Lấy mẫu theo chu kỳ.
- Kiểm tra giới hạn dữ liệu.
- Cung cấp snapshot cho Device Server.

### 16.4. `irrigation.c`

Phụ trách:

- Cấu hình tưới nước.
- Nhận độ ẩm từ Controller.
- Điều khiển máy bơm.
- Kiểm tra ngưỡng HMIN/HMAX.
- Điều khiển theo lịch.
- Điều khiển thủ công.
- Cập nhật trạng thái tưới.

### 16.5. `fertilizer.c`

Phụ trách:

- Cấu hình NPK.
- Nhận N/P/K từ Controller.
- Kiểm tra ngưỡng NMIN/PMIN/KMIN.
- Tính khối lượng phân bón.
- Điều khiển chu kỳ bón.
- Điều khiển thủ công.
- Kiểm soát thời gian nghỉ giữa các lần bón.

### 16.6. `light.c`

Phụ trách:

- Cấu hình công suất.
- Cấu hình lịch bật/tắt.
- Kiểm tra thời gian hiện tại.
- Bật/tắt đèn tự động.
- Điều khiển thủ công.
- Xử lý Manual Override.

### 16.7. `automatic_controller.c`

Phụ trách:

- Gọi các thuật toán tự động.
- Kiểm tra trạng thái nguồn.
- Kiểm tra dữ liệu cảm biến.
- Kiểm tra Manual Override.
- Điều phối hoạt động theo chu kỳ.

### 16.8. `manual_controller.c`

Phụ trách:

- Tiếp nhận action manual.
- Kiểm tra action.
- Kiểm tra trạng thái thiết bị.
- Thực hiện thao tác.
- Thiết lập thời gian override.

### 16.9. `device_config.c`

Phụ trách:

- Đọc cấu hình.
- Kiểm tra cấu hình.
- Cập nhật cấu hình.
- Lưu cấu hình.
- Khôi phục cấu hình mặc định khi cần.

---

## 17. API cần bàn giao

### 17.1. API chung

```c
int device_logic_init(void);

int device_logic_get_info(
    char *buffer,
    size_t capacity
);

int device_logic_set_power(int enabled);

int device_logic_set_param(
    const char *key,
    const char *value
);

int device_logic_manual(
    const char *action,
    const char *argument
);

void device_logic_update(void);

void device_logic_cleanup(void);
```

### 17.2. Sensor

```c
int sensor_init(void);

int sensor_get_data(
    SensorData *data
);

int sensor_update(void);

void sensor_cleanup(void);
```

### 17.3. Irrigation

```c
int irrigation_init(void);

int irrigation_set_param(
    const char *key,
    const char *value
);

int irrigation_update_sensor(
    double humidity,
    time_t timestamp
);

int irrigation_manual(
    const char *action
);

int irrigation_update(void);

int irrigation_get_info(
    char *buffer,
    size_t capacity
);

void irrigation_cleanup(void);
```

### 17.4. Fertilizer

```c
int fertilizer_init(void);

int fertilizer_set_param(
    const char *key,
    const char *value
);

int fertilizer_update_sensor(
    double nitrogen,
    double phosphorus,
    double potassium,
    time_t timestamp
);

int fertilizer_manual(
    const char *action
);

int fertilizer_update(void);

int fertilizer_get_info(
    char *buffer,
    size_t capacity
);

void fertilizer_cleanup(void);
```

### 17.5. Light

```c
int light_init(void);

int light_set_param(
    const char *key,
    const char *value
);

int light_manual(
    const char *action
);

int light_update(void);

int light_get_info(
    char *buffer,
    size_t capacity
);

void light_cleanup(void);
```

Chữ ký API có thể được điều chỉnh, nhưng phải thống nhất với Người 1 trước khi tích hợp.

---

## 18. Phối hợp với các thành viên

### 18.1. Với Người 1 – Device Server

Người 3 cần thống nhất:

- Cách Device Server gọi Device Logic.
- Cách khởi tạo logic theo từng loại thiết bị.
- Cách gọi `GET_INFO`.
- Cách gọi `CONTROL`.
- Cách gọi `SET_PARAM`.
- Cách gọi `MANUAL`.
- Quy ước mã trả về khi xử lý thành công hoặc thất bại.
- Format dữ liệu thông tin thiết bị.
- Cách cập nhật trạng thái thiết bị sau mỗi command.

Người 3 không tự xử lý TCP framing, token hoặc authentication.

Người 1 không tự triển khai thuật toán nghiệp vụ của thiết bị.

### 18.2. Với Người 2 – Controller Client

Người 3 cần thống nhất:

- Tên parameter của từng thiết bị.
- Đơn vị của từng parameter.
- Format lịch tưới.
- Format lịch đèn.
- Các action manual.
- Các key nhận dữ liệu cảm biến.
- Cấu trúc SensorSnapshot.
- Quy tắc xác định dữ liệu cảm biến hợp lệ.
- Quy tắc freshness timeout.
- Các trường xuất hiện trong `GET_INFO`.

Người 2 chịu trách nhiệm lấy dữ liệu Sensor và chuyển tiếp tới Irrigation/Fertilizer.

Người 3 chịu trách nhiệm tiếp nhận dữ liệu và thực hiện thuật toán tự động.

### 18.3. Các file cần thống nhất

| File | Người phụ trách chính | Người cần phối hợp |
|---|---|---|
| `protocol.h` | Người 1 | Người 2, Người 3 |
| `framing.h` | Người 1 | Người 2 |
| `device_logic.h` | Người 3 | Người 1 |
| `sensor.h` | Người 3 | Người 1, Người 2 |
| `irrigation.h` | Người 3 | Người 1, Người 2 |
| `fertilizer.h` | Người 3 | Người 1, Người 2 |
| `light.h` | Người 3 | Người 1, Người 2 |
| `sensor_snapshot.h` | Người 3 | Người 2 |
| `README.md` | Cả nhóm | Cả nhóm |

---

## 19. Các bước triển khai

### Giai đoạn 1: Thiết kế cấu trúc dữ liệu

- Xây dựng `DeviceState`.
- Xây dựng cấu trúc SensorData.
- Xây dựng cấu trúc IrrigationConfig.
- Xây dựng cấu trúc FertilizerConfig.
- Xây dựng cấu trúc LightConfig.
- Thống nhất API với Người 1.

Kết quả: Có cấu trúc dữ liệu và API rõ ràng cho từng loại thiết bị.

### Giai đoạn 2: Sensor Simulation

- Khởi tạo dữ liệu cảm biến.
- Sinh dữ liệu mô phỏng.
- Kiểm tra giới hạn dữ liệu.
- Lấy mẫu theo chu kỳ.
- Cung cấp dữ liệu cho `GET_INFO`.

Kết quả: Sensor có thể tạo và cung cấp dữ liệu cảm biến thay đổi theo thời gian.

### Giai đoạn 3: Irrigation Logic

- Xây dựng cấu hình tưới.
- Nhận độ ẩm từ Controller.
- Kiểm tra dữ liệu cảm biến.
- Xây dựng thuật toán HMIN/HMAX.
- Xây dựng tưới theo lịch.
- Xây dựng điều khiển thủ công.
- Xử lý Manual Override.

Kết quả: Irrigation có thể tưới nước tự động và thủ công.

### Giai đoạn 4: Fertilizer Logic

- Xây dựng cấu hình NPK.
- Nhận dữ liệu N/P/K.
- Kiểm tra ngưỡng.
- Tính khối lượng phân bón.
- Xây dựng chu kỳ bón phân.
- Xây dựng điều khiển thủ công.
- Kiểm soát thời gian nghỉ giữa các lần bón.

Kết quả: Fertilizer có thể đánh giá nhu cầu và thực hiện bón phân mô phỏng.

### Giai đoạn 5: Light Logic

- Xây dựng cấu hình công suất.
- Xây dựng cấu hình lịch.
- Kiểm tra thời gian.
- Bật/tắt đèn theo lịch.
- Điều khiển thủ công.
- Xử lý Manual Override.

Kết quả: Light có thể hoạt động theo lịch và theo lệnh người dùng.

### Giai đoạn 6: Configuration và Device State

- Xây dựng kiểm tra tham số.
- Cập nhật cấu hình.
- Lưu cấu hình.
- Đọc cấu hình khi khởi động.
- Quản lý trạng thái nguồn.
- Quản lý trạng thái cơ cấu hoạt động.

Kết quả: Các thiết bị giữ được cấu hình và trạng thái hợp lệ.

### Giai đoạn 7: Tích hợp Device Server

- Tích hợp API với Người 1.
- Xử lý `GET_INFO`.
- Xử lý `CONTROL`.
- Xử lý `SET_PARAM`.
- Xử lý `MANUAL`.
- Kiểm tra mã kết quả.
- Kiểm tra trạng thái sau khi xử lý command.

Kết quả: Device Server có thể điều khiển logic của từng thiết bị.

### Giai đoạn 8: Tích hợp Controller

- Nhận dữ liệu Sensor qua Controller.
- Kiểm tra SensorSnapshot.
- Nhận độ ẩm tại Irrigation.
- Nhận N/P/K tại Fertilizer.
- Kiểm tra thuật toán tự động.
- Kiểm tra các thao tác thủ công.
- Kiểm tra thông tin trả về Controller.

Kết quả: Hệ thống hoạt động đồng bộ giữa Controller và các Device Simulator.

### Giai đoạn 9: Kiểm thử và hoàn thiện

- Kiểm thử từng module độc lập.
- Kiểm thử cấu hình.
- Kiểm thử dữ liệu cảm biến.
- Kiểm thử thuật toán tự động.
- Kiểm thử điều khiển thủ công.
- Kiểm thử lỗi đầu vào.
- Kiểm thử khi thiết bị mất dữ liệu cảm biến.
- Kiểm thử end-to-end.

---

## 20. Test bắt buộc

### 20.1. Sensor Simulation

- [ ] Sensor khởi tạo được dữ liệu ban đầu.
- [ ] Sensor sinh được dữ liệu mô phỏng.
- [ ] Humidity nằm trong khoảng 0–100.
- [ ] N/P/K không âm.
- [ ] Dữ liệu thay đổi theo chu kỳ lấy mẫu.
- [ ] GET_INFO trả dữ liệu mới nhất.
- [ ] Không cập nhật dữ liệu liên tục ngoài chu kỳ.
- [ ] Từ chối `SAMPLE_INTERVAL_MIN` ngoài khoảng 1–10.
- [ ] Có thể đặt dữ liệu test khi chạy chế độ mô phỏng.
- [ ] Sensor không làm chặn xử lý request mạng.

### 20.2. Irrigation Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật HMIN.
- [ ] Cập nhật HMAX.
- [ ] Từ chối HMIN không hợp lệ.
- [ ] Từ chối HMAX không hợp lệ.
- [ ] Từ chối cấu hình HMIN >= HMAX.
- [ ] Nhận được SENSOR_HUMIDITY.
- [ ] Độ ẩm dưới HMIN làm bật máy bơm khi đủ điều kiện.
- [ ] Độ ẩm đạt HMAX làm tắt máy bơm.
- [ ] Độ ẩm nằm giữa hai ngưỡng giữ trạng thái.
- [ ] Dữ liệu cảm biến không hợp lệ không kích hoạt tự động.
- [ ] Dữ liệu quá cũ không kích hoạt tự động.
- [ ] Tưới theo lịch đúng thời điểm khi độ ẩm `<= HMAX`, không tưới khi độ ẩm `> HMAX`.
- [ ] Mỗi mốc lịch chỉ kích hoạt một lần.
- [ ] Máy bơm tự tắt sau thời lượng cấu hình.
- [ ] Manual PUMP_ON hoạt động.
- [ ] Manual PUMP_OFF hoạt động.
- [ ] Không bật máy bơm khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.3. Fertilizer Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật NMIN.
- [ ] Cập nhật PMIN.
- [ ] Cập nhật KMIN.
- [ ] Cập nhật nồng độ.
- [ ] Cập nhật thể tích.
- [ ] Từ chối giá trị âm.
- [ ] Nhận được SENSOR_N.
- [ ] Nhận được SENSOR_P.
- [ ] Nhận được SENSOR_K.
- [ ] Dữ liệu không hợp lệ không kích hoạt tự động.
- [ ] Dữ liệu quá cũ không kích hoạt tự động.
- [ ] Phát hiện nhu cầu bón khi N/P/K thấp hơn ngưỡng.
- [ ] Không bón liên tục trong mỗi vòng lặp.
- [ ] Kiểm soát thời gian nghỉ giữa hai lần bón.
- [ ] Tính đúng khối lượng phân bón.
- [ ] Manual FERTILIZE hoạt động.
- [ ] Không bón phân khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.4. Light Logic

- [ ] Khởi tạo được cấu hình mặc định.
- [ ] Cập nhật công suất.
- [ ] Cập nhật lịch bật/tắt.
- [ ] Từ chối lịch sai format.
- [ ] Bật đèn đúng thời điểm.
- [ ] Tắt đèn đúng thời điểm.
- [ ] Xử lý lịch đi qua nửa đêm.
- [ ] Manual LIGHT_ON hoạt động.
- [ ] Manual LIGHT_OFF hoạt động.
- [ ] Không bật đèn khi nguồn tắt.
- [ ] Manual Override hoạt động đúng.

### 20.5. Device State

- [ ] Bật nguồn thiết bị thành công.
- [ ] Tắt nguồn thiết bị thành công.
- [ ] Tắt nguồn làm dừng cơ cấu hoạt động.
- [ ] Không tự bật cơ cấu khi nguồn tắt.
- [ ] Trạng thái GET_INFO phản ánh đúng trạng thái nội bộ.

### 20.6. Configuration

- [ ] Đọc được cấu hình khi khởi động.
- [ ] Sử dụng mặc định khi chưa có file cấu hình.
- [ ] Từ chối tham số không hợp lệ.
- [ ] Lưu cấu hình sau khi cập nhật thành công.
- [ ] Cấu hình còn sau khi khởi động lại.
- [ ] File cấu hình lỗi không làm chương trình crash.
- [ ] Không lưu password hoặc token trong file cấu hình.

### 20.7. Integration

- [ ] Device Server gọi được Device Logic.
- [ ] GET_INFO trả đúng dữ liệu.
- [ ] CONTROL cập nhật đúng trạng thái.
- [ ] SET_PARAM cập nhật đúng tham số.
- [ ] MANUAL thực hiện đúng action.
- [ ] Controller chuyển tiếp được dữ liệu cảm biến.
- [ ] Irrigation nhận đúng độ ẩm.
- [ ] Fertilizer nhận đúng N/P/K.
- [ ] Các thuật toán tự động sử dụng dữ liệu được chuyển tiếp.
- [ ] Lỗi logic không làm Device Server crash.

---

## 21. Kịch bản demo bắt buộc

Người 3 cần phối hợp với Người 1 và Người 2 để thực hiện kịch bản end-to-end.

### Bước 1: Khởi động các Device Simulator

Chạy mỗi lệnh trong một terminal riêng:

```text
./device_simulator config/sensor.conf
./device_simulator config/irrigation.conf
./device_simulator config/fertilizer.conf
./device_simulator config/light.conf
```

Các thiết bị khởi tạo trạng thái và đọc cấu hình.

### Bước 2: Kiểm tra Sensor

Sensor sinh dữ liệu ban đầu:

```text
HUMIDITY = 25
N = 15
P = 10
K = 20
```

Controller gửi `GET_INFO` và nhận dữ liệu.

### Bước 3: Cấu hình Irrigation

Đặt:

```text
HMIN = 30
HMAX = 70
WATER_DURATION_SEC = 10
AUTO_ENABLED = ON
```

### Bước 4: Chuyển tiếp độ ẩm

Controller gửi:

```text
SENSOR_HUMIDITY = 25
```

Irrigation nhận dữ liệu và đánh giá:

```text
25 < 30
```

Kết quả:

```text
PUMP_STATE = ON
```

### Bước 5: Kiểm tra điều kiện dừng tưới

Controller chuyển tiếp dữ liệu mới:

```text
SENSOR_HUMIDITY = 75
```

Irrigation đánh giá:

```text
75 >= 70
```

Kết quả:

```text
PUMP_STATE = OFF
```

### Bước 6: Cấu hình Fertilizer

Đặt:

```text
NMIN = 20
PMIN = 15
KMIN = 25

CONCENTRATION_G_PER_L = 2.5
VOLUME_L = 5

AUTO_ENABLED = ON
```

### Bước 7: Chuyển tiếp N/P/K

Controller gửi:

```text
SENSOR_N = 15
SENSOR_P = 10
SENSOR_K = 20
```

Fertilizer đánh giá:

```text
N < NMIN
P < PMIN
K < KMIN
```

Kết quả:

```text
FERTILIZING = YES
FERTILIZER_MASS_G = 12.5
```

Sau khi hoàn thành chu kỳ:

```text
FERTILIZING = NO
```

### Bước 8: Cấu hình Light

Đặt:

```text
POWER_WATT = 60
SCHEDULE = 18:00-22:00
SCHEDULE_ENABLED = ON
```

Thay đổi thời gian mô phỏng hoặc sử dụng chế độ test để kiểm tra:

- Đèn bật trong khoảng lịch.
- Đèn tắt ngoài khoảng lịch.

### Bước 9: Kiểm tra điều khiển thủ công

Thực hiện:

```text
PUMP_ON
PUMP_OFF
FERTILIZE
LIGHT_ON
LIGHT_OFF
```

Kiểm tra trạng thái thiết bị và quy tắc Manual Override.

### Bước 10: Kiểm tra tắt nguồn

Tắt nguồn từng thiết bị.

Kiểm tra:

- Máy bơm dừng.
- Quá trình bón phân dừng.
- Đèn tắt.
- Thuật toán tự động không tự kích hoạt cơ cấu khi nguồn đang tắt.

### Bước 11: Kiểm tra lưu cấu hình

Thoát và chạy lại Device Simulator.

Kiểm tra các tham số cấu hình đã thiết lập vẫn được giữ lại.

---

## 22. Tiêu chí hoàn thành

Người 3 được xem là hoàn thành khi:

- [ ] Thiết kế được cấu trúc Device Logic.
- [ ] Có API rõ ràng để Device Server gọi.
- [ ] Sensor mô phỏng được dữ liệu.
- [ ] Sensor lấy mẫu theo chu kỳ.
- [ ] Irrigation quản lý được trạng thái máy bơm.
- [ ] Irrigation nhận được dữ liệu độ ẩm.
- [ ] Irrigation thực hiện được tưới tự động.
- [ ] Irrigation thực hiện được tưới theo lịch.
- [ ] Irrigation hỗ trợ điều khiển thủ công.
- [ ] Fertilizer quản lý được trạng thái bón phân.
- [ ] Fertilizer nhận được dữ liệu N/P/K.
- [ ] Fertilizer thực hiện được bón phân tự động.
- [ ] Fertilizer tính được khối lượng phân bón.
- [ ] Fertilizer hỗ trợ điều khiển thủ công.
- [ ] Light quản lý được trạng thái đèn.
- [ ] Light điều khiển được theo lịch.
- [ ] Light hỗ trợ điều khiển thủ công.
- [ ] Có cơ chế Manual Override.
- [ ] Các thiết bị kiểm tra dữ liệu cảm biến hợp lệ.
- [ ] Các thiết bị xử lý dữ liệu cảm biến quá cũ.
- [ ] Cấu hình được lưu và khôi phục.
- [ ] GET_INFO trả đúng trạng thái thực tế.
- [ ] Tích hợp thành công với Người 1 và Người 2.

---

## 23. Sản phẩm bàn giao

Người 3 cần bàn giao:

1. Source code Device Logic.
2. Module Sensor Simulation.
3. Module Sensor Sampling.
4. Module Irrigation Logic.
5. Module Fertilizer Logic.
6. Module Light Logic.
7. Module Automatic Controller.
8. Module Manual Controller.
9. Module Device State Manager.
10. Module Configuration Manager.
11. Module Sensor Snapshot.
12. Các file cấu hình mẫu.
13. Header/API để Người 1 tích hợp Device Server.
14. Hướng dẫn build và run.
15. Hướng dẫn cấu hình từng thiết bị.
16. Danh sách test và kết quả.
17. Ảnh chụp terminal chứng minh các chức năng.

>>>>>>> origin/Hoang1
**Mục tiêu cuối cùng:** Xây dựng được logic mô phỏng độc lập cho bốn loại thiết bị Sensor, Irrigation, Fertilizer và Light. Các thiết bị phải có thể nhận cấu hình, cập nhật trạng thái, sử dụng dữ liệu cảm biến được Controller chuyển tiếp, thực hiện điều khiển thủ công và vận hành tự động theo các điều kiện đã thống nhất. Device Logic phải tích hợp được với Device Server của Người 1 và Controller Client của Người 2.