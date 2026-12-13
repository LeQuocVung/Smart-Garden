# parser.md

Giải thích module parser: `include/parser.h` và `src/common/parser.c`. Module này tách chuỗi payload nhận được từ `recv_frame()` thành các trường dữ liệu riêng biệt, nhận diện loại lệnh và trích xuất tham số đầu vào. Mã trả về là `ProtocolErrorCode` trong `protocol.h` (xem `protocol.md`).

Module chạy trên chuỗi đã được framing đảm bảo không có `\n`, `\r` hay byte NUL ở giữa.

## 1. Cấu trúc bản tin giao thức

Mọi bản tin (payload) đều là chuỗi ký tự phân tách các trường bằng ký tự `|` (pipe):

```text
<COMMAND>|<FIELD_1>|<FIELD_2>|...|<FIELD_N>
```

- Số lượng trường tối đa của một bản tin là `MAX_PARSER_PARTS`.
- Ngoại trừ `HELLO` dùng số phiên bản (`1`), tất cả các lệnh khác đều bắt đầu tham số bằng `<request_id>` và `<token>`.
- Giá trị `<request_id>` phải là số nguyên không dấu nằm trong khoảng từ `2` đến `UINT32_MAX` (`4294967295`). Giá trị `0` và `1` không hợp lệ (`1` dành riêng cho bước bắt tay `HELLO`).

Ví dụ: `SET_PARAM|5|abc123token|temp|25` gồm 5 trường, lệnh là `SET_PARAM`, `request_id = 5`.

## 2. Các hàm

| Hàm | Chức năng |
| --- | --- |
| `parser_split(payload, parts, out_count)` | Cắt chuỗi `payload` theo ký tự `|` thành mảng các con trỏ chuỗi |
| `parser_get_cmd(cmd_str, out_cmd)` | Ánh xạ chuỗi tên lệnh (`parts[0]`) sang enum `CommandType` |
| `parser_parse_hello(...)` | Kiểm tra phiên bản và lấy `app_id`, `password` |
| `parser_parse_get_info(...)` | Lấy `request_id`, `token` |
| `parser_parse_set_param(...)` | Lấy `request_id`, `token`, `key`, `value` |
| `parser_parse_control(...)` | Lấy `request_id`, `token`, `key`, `value` |
| `parser_parse_manual(...)` | Lấy `request_id`, `token`, `action`, `args` (cho phép `args` rỗng) |
| `parser_parse_change_password(...)` | Lấy `request_id`, `token`, `old_password`, `new_password` |

Các hàm `copy_val` và `parse_req_id` là hàm nội bộ (`static`), không gọi trực tiếp từ bên ngoài.

### Mã trả về

Tất cả hàm trả `PROTO_OK` khi thành công. Các mã lỗi trả về:

| Mã | Hàm có thể trả | Khi nào |
| --- | --- | --- |
| `PROTO_OK` | tất cả | Tách chuỗi, nhận diện lệnh hoặc trích xuất tham số thành công |
| `ERR_BAD_FORMAT` | tất cả | Con trỏ NULL, chuỗi rỗng, sai số lượng trường, vượt quá `MAX_PARSER_PARTS`, `request_id` không hợp lệ, tham số bị rỗng (trừ `args` của `MANUAL`), hoặc độ dài vượt quá kích thước buffer đích |
| `ERR_UNKNOWN_COMMAND` | `parser_get_cmd` | Tên lệnh không nằm trong danh sách hỗ trợ |
| `ERR_UNSUPPORTED_VERSION` | `parser_parse_hello` | Trường phiên bản (`parts[1]`) khác `"1"` |

## 3. Cách hoạt động

### `parser_split`

1. Kiểm tra tham số đầu vào; từ chối nếu `payload`, `parts`, `out_count` là NULL hoặc `payload` rỗng (`ERR_BAD_FORMAT`).
2. Duyệt từng ký tự trên `payload`. Mỗi khi gặp ký tự `|`, hàm ghi đè ký tự đó thành `'\0'` (ngắt chuỗi tại chỗ) và lưu địa chỉ ký tự kế tiếp (`p + 1`) vào mảng `parts`.
3. Các dấu `|` nằm ở đầu, ở cuối hoặc liền kề nhau (`||`) vẫn được tính là ranh giới và tạo ra các phần tử chuỗi rỗng `""`. Nếu không có dấu `|`, hàm trả về `count = 1`.
4. Nếu số trường đạt ngưỡng `MAX_PARSER_PARTS` mà vẫn còn ký tự `|`, hàm dừng lại và trả về `ERR_BAD_FORMAT`.

Hàm này **không cấp phát bộ nhớ động** mà trỏ trực tiếp vào vùng nhớ của `payload`.

### `parser_get_cmd`

So sánh chính xác từng ký tự (phân biệt chữ hoa/thường, không cắt khoảng trắng thừa) của `cmd_str` bằng `strcmp()` với các hằng số lệnh trong `protocol.h` (`CMD_HELLO`, `CMD_GET_INFO`, `CMD_CONTROL`, `CMD_SET_PARAM`, `CMD_MANUAL`, `CMD_CHANGE_PASSWORD`). Nếu không khớp lệnh nào, gán `*out_cmd = CMD_TYPE_UNKNOWN` và trả `ERR_UNKNOWN_COMMAND`.

### Nhóm hàm `parser_parse_<command>`

1. **Kiểm tra số lượng trường (`count`):** `HELLO` yêu cầu đúng 4 trường, `GET_INFO` yêu cầu đúng 3 trường, các lệnh còn lại yêu cầu đúng 5 trường.
2. **Kiểm tra phiên bản / `request_id`:**
   - Với `HELLO`: kiểm tra `parts[1]` phải bằng `"1"`.
   - Với các lệnh khác: gọi `parse_req_id()` để đảm bảo `parts[1]` chỉ chứa các ký tự số thập phân `'0'-'9'` (từ chối dấu `+`, `-`, khoảng trắng, tiền tố `0x`), sau đó chuyển sang số bằng `strtoul()` và kiểm tra điều kiện `2 <= v <= UINT32_MAX`.
3. **Sao chép tham số:** Gọi `copy_val()` để kiểm tra kích thước (`dst_size > 0` và `strlen(src) < dst_size`, đảm bảo luôn đủ chỗ cho ký tự kết thúc `'\0'`) và sao chép bằng `memcpy()`.
   - Hầu hết các trường không được phép rỗng (`isAllowEmpty = 0`), ví dụ `GET_INFO|2|` sẽ bị từ chối.
   - Riêng trường `args` của lệnh `MANUAL` được phép rỗng (`isAllowEmpty = 1`), ví dụ `MANUAL|5|TOK1|FERTILIZE|` là hợp lệ.

## 4. Cách dùng

Quy trình chuẩn sau khi nhận được buffer hợp lệ từ `recv_frame()`:

```c
char buf[MAX_PAYLOAD_SIZE + 1];
char *parts[MAX_PARSER_PARTS];
int count = 0;
CommandType cmd;

/* 1. Cắt chuỗi theo dấu '|' */
ProtocolErrorCode err = parser_split(buf, parts, &count);
if (err != PROTO_OK) {
    /* trả về mã lỗi ERR_BAD_FORMAT cho client */
    return;
}

/* 2. Xác định loại lệnh */
err = parser_get_cmd(parts[0], &cmd);
if (err != PROTO_OK) {
    /* trả về mã lỗi ERR_UNKNOWN_COMMAND */
    return;
}

/* 3. Trích xuất tham số tương ứng */
if (cmd == CMD_TYPE_SET_PARAM) {
    uint32_t req_id;
    char token[MAX_TOKEN_LEN], key[MAX_KEY_LEN], val[MAX_VAL_LEN];

    err = parser_parse_set_param(parts, count, &req_id,
                                 token, sizeof(token),
                                 key, sizeof(key),
                                 val, sizeof(val));
    if (err != PROTO_OK) {
        /* xử lý lỗi format */
        return;
    }
    /* Thực thi logic với req_id, token, key, val */
}
```

## 5. Quy tắc bắt buộc

1. **Phải gọi `parser_split()` trước khi gọi `parser_get_cmd()` và `parser_parse_*()`.** Truyền trực tiếp chuỗi payload thô chưa tách (như `"GET_INFO|2|TOK"`) vào `parser_get_cmd()` sẽ luôn bị từ chối với mã `ERR_UNKNOWN_COMMAND`.
2. **Buffer `payload` truyền vào `parser_split` phải có thể ghi được (mutable).** Hàm sẽ thay thế trực tiếp các ký tự `|` thành `'\0'`. Không truyền chuỗi hằng (string literal) vào hàm này.
3. **Giữ `payload` còn hiệu lực trong suốt quá trình dùng `parts`.** Vì mảng `parts` chỉ lưu con trỏ trỏ vào `payload`, nếu buffer gốc bị ghi đè hoặc giải phóng trước khi gọi `parser_parse_*`, dữ liệu sẽ bị hỏng.
4. **Buffer đích phải có kích thước tối thiểu `strlen(src) + 1` byte** để chứa ký tự `'\0'` kết thúc chuỗi, và luôn truyền đúng `sizeof(dst)` vào tham số `_size`.
5. **Tên lệnh phải viết in hoa chính xác và không có khoảng trắng.** Chuỗi có dấu cách thừa (như `"GET_INFO "`) hoặc viết thường (`"get_info"`) đều bị xem là lệnh không hợp lệ.
6. **Không cần đóng kết nối khi gặp lỗi parser.** Khác với lỗi framing (làm lệch ranh giới byte trên socket), lỗi parser chỉ là lỗi cú pháp của một bản tin trọn vẹn; Server chỉ cần gửi bản tin phản hồi lỗi tương ứng và tiếp tục phục vụ session.

## 6. Các trường hợp đã kiểm tra

Module đã được kiểm thử đơn vị (unit test) với các tình huống bình thường và giá trị biên:

| Tình huống | Kết quả |
| --- | --- |
| Tách chuỗi bình thường (1, 3, 5 trường) | `PROTO_OK`, đúng số lượng và giá trị từng phần tử |
| Tách chuỗi có dấu `|` ở đầu (`\|A\|B`), cuối (`A\|B\|`), hoặc liền kề (`\|\|`) | `PROTO_OK`, tạo các phần tử chuỗi rỗng `""` tương ứng |
| Tách chuỗi có số trường bằng `MAX_PARSER_PARTS` | `PROTO_OK` |
| Tách chuỗi vượt quá `MAX_PARSER_PARTS`, chuỗi rỗng hoặc con trỏ NULL | `ERR_BAD_FORMAT` |
| Nhận diện 6 lệnh hợp lệ (`HELLO`, `GET_INFO`, `CONTROL`, `SET_PARAM`, `MANUAL`, `CHANGE_PASSWORD`) | `PROTO_OK`, đúng `CommandType` |
| Tên lệnh viết thường (`get_info`), dư khoảng trắng (`GET_INFO `), chuỗi chưa tách (`GET_INFO\|2\|TOK`) hoặc rỗng | `ERR_UNKNOWN_COMMAND`, gán `CMD_TYPE_UNKNOWN` |
| `HELLO` với phiên bản khác `"1"` (ví dụ `"0"`, `"2"`) | `ERR_UNSUPPORTED_VERSION` |
| `HELLO` có buffer đích vừa khít `strlen + 1` byte | `PROTO_OK` |
| `HELLO` có buffer đích thiếu 1 byte (chỉ bằng `strlen`) hoặc `_size = 0` | `ERR_BAD_FORMAT` |
| `request_id` ở hai đầu biên hợp lệ: `2` và `4294967295` (`UINT32_MAX`) | `PROTO_OK`, đúng giá trị số |
| `request_id` ngoài biên hoặc sai định dạng (`0`, `1`, `4294967296`, số âm `-2`, có dấu `+2`, khoảng trắng ` 2`, hex `0x2`, rỗng) | `ERR_BAD_FORMAT` |
| `MANUAL` có tham số `args` rỗng (`MANUAL\|5\|TOK1\|FERTILIZE\|`) | `PROTO_OK`, `args` nhận chuỗi rỗng `""` |
| `MANUAL` có `args` chứa thêm dấu `|` (`MANUAL\|5\|TOK1\|PUMP_ON\|A\|B`) | `ERR_BAD_FORMAT` (do tổng số trường vượt quá 5) |
| Bất kỳ trường bắt buộc nào bị rỗng (ví dụ `app_id`, `password`, `token`, `key`, `value`, `action`, `old_password`, `new_password`) | `ERR_BAD_FORMAT` |
| Sai số lượng trường (thiếu hoặc dư trường) cho từng loại lệnh | `ERR_BAD_FORMAT` |

## 7. Giới hạn hiện tại

- **Không hỗ trợ thoát ký tự (escaping) cho dấu `|`.** Nếu dữ liệu người dùng (như `password`, `value` hoặc `args`) có chứa dấu `|`, `parser_split` sẽ cắt nhầm thành thêm trường mới và trả về `ERR_BAD_FORMAT`.
- **Không kiểm tra ký tự trắng thừa hoặc ký tự điều khiển.** Các tham số như `app_id`, `key` hay `token` chỉ được kiểm tra không rỗng và vừa buffer; parser không kiểm tra khoảng trắng đầu/cuối hay ký tự không in được (non-printable ASCII).
- **`parser_parse_set_param` và `parser_parse_control` có logic giống hệt nhau.** Cả hai đều phân tích cú pháp `<CMD>|<id>|<token>|<key>|<value>`, hiện đang tách thành 2 hàm riêng để giữ sự tường minh theo từng loại lệnh.