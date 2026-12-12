# worker_pool.md

Giải thích module hàng đợi xử lý đa luồng: `include/worker_pool.h` và `src/server/worker_pool.c`. Module này triển khai mô hình Producer-Consumer với số lượng worker thread cố định và hàng đợi vòng (circular queue) có giới hạn kích thước để tiếp nhận và xử lý các kết nối socket (`client_fd`) trên Server.

---

## 1. Kiến trúc hàng đợi và luồng xử lý

Module tách biệt luồng chấp nhận kết nối (`accept()`) với các luồng xử lý nghiệp vụ phiên (`handler`), tránh chi phí tạo/hủy thread liên tục mỗi khi có kết nối mới:

```text
  Accept Thread(s) (Producer)
        │  worker_pool_submit(pool, client_fd)
        ▼
+-------------------------------------------------------+
| Circular Queue (mảng int kích thước cố định max_queue)|
|   [ front ] ──> fd_1 | fd_2 | ... | fd_k <── [ rear ] |
+-------------------------------------------------------+
        │  pthread_cond_wait / pthread_cond_signal
        ▼
  Worker Threads (Consumer: threads[0 .. num_threads-1])
        │  handler(client_fd, userdata)
        ▼
  Đọc/ghi frame, xác thực phiên và đóng client_fd
```

- **Hàng đợi vòng (Circular Queue):** Lưu trữ trực tiếp các file descriptor (`int`) bằng hai chỉ số `front` và `rear` quấn chiếu theo phép chia lấy dư (`% max_queue`), không cấp phát bộ nhớ động khi đẩy hoặc lấy job.
- **Đồng bộ hóa:** Sử dụng một `pthread_mutex_t` kết hợp một `pthread_cond_t` để đánh thức worker thread khi có `client_fd` mới hoặc khi nhận tín hiệu dừng (`stopped = 1`).
- **Tắt an toàn (Graceful Shutdown):** Khi gọi `worker_pool_destroy()`, pool ngừng nhận job mới (`stopped = 1`), đánh thức toàn bộ worker và **xử lý nốt toàn bộ `client_fd` còn tồn đọng trong hàng đợi** trước khi các luồng thoát hẳn.

---

## 2. Các hàm

| Hàm | Chức năng |
|---|---|
| `worker_pool_create(num_threads, queue_size, handler, userdata)` | Cấp phát hàng đợi và khởi tạo `num_threads` luồng worker |
| `worker_pool_submit(pool, client_fd)` | Đẩy một `client_fd` mới vào cuối hàng đợi (không block nếu hàng đợi đầy) |
| `worker_pool_destroy(pool)` | Bật cờ dừng, chờ tất cả worker hoàn tất job còn lại, rồi giải phóng tài nguyên |

Các hàm `push_fd`, `pop_fd` và `worker_loop` là hàm nội bộ (`static`), không gọi trực tiếp từ bên ngoài.

### Mã trả về

| Hàm | Giá trị trả về | Ý nghĩa |
|---|---|---|
| `worker_pool_create` | Con trỏ `WorkerPool*` | Khởi tạo thành công toàn bộ `num_threads` luồng |
|  | `NULL` | Tham số sai (`num_threads == 0`, `queue_size == 0`, `handler == NULL`), thiếu RAM, hoặc `pthread_create()` thất bại giữa chừng |
| `worker_pool_submit` | `0` | Đã đưa `client_fd` vào hàng đợi thành công |
|  | `-1` | Tham số sai (`pool == NULL`, `client_fd < 0`), pool đang dừng (`stopped == 1`), hoặc hàng đợi đã đầy (`size >= max_queue`) |
| `worker_pool_destroy` | *(void)* | Bỏ qua an toàn nếu `pool == NULL`; ngược lại block cho đến khi mọi worker kết thúc |

---

## 3. Cách hoạt động

### `worker_pool_create`

1. Từ chối ngay (`NULL`) nếu `num_threads == 0`, `queue_size == 0` hoặc `handler == NULL`.
2. Cấp phát cấu trúc `WorkerPool`, mảng `threads` và mảng `queue` bằng `calloc()`.
3. Khởi tạo `lock` và `cond`, sau đó chạy vòng lặp tạo đủ `num_threads` luồng thực thi `worker_loop`.
4. **Rollback khi lỗi:** Nếu `pthread_create()` thất bại ở luồng thứ `k`, hàm cập nhật `pool->num_threads = created` và gọi ngay `worker_pool_destroy(pool)` để thu hồi sạch các luồng đã tạo trước đó rồi trả về `NULL`.

### `worker_loop`

1. Khóa mutex và chờ trong vòng lặp `while (pool->size == 0 && pool->stopped == 0)` bằng `pthread_cond_wait()` (chống đánh thức giả - spurious wakeup).
2. Chỉ thoát vòng lặp khi thỏa mãn đồng thời **cả hai điều kiện**: `pool->stopped == 1` và `pool->size == 0`.
3. Lấy `client_fd` ở đầu hàng đợi qua `pop_fd()`, mở khóa mutex, rồi mới gọi `pool->handler(client_fd, pool->userdata)` để các worker khác không bị chặn trong lúc xử lý I/O mạng.

### `worker_pool_submit` & `worker_pool_destroy`

- **`worker_pool_submit`:** Không chờ khi hàng đợi đầy (non-blocking submit). Nếu `size >= max_queue` hoặc `stopped == 1`, hàm mở khóa và trả về `-1` ngay lập tức để luồng `accept()` không bị treo.
- **`worker_pool_destroy`:** Đặt `stopped = 1` và gọi `pthread_cond_broadcast(&pool->cond)` dưới sự bảo vệ của mutex, sau đó `pthread_join()` lần lượt từng worker thread rồi hủy mutex, condvar và giải phóng bộ nhớ.

---

## 4. Cách dùng

Quy trình tích hợp vào vòng lặp `accept()` chính của Server:

```c
static void handle_client_session(int client_fd, void *userdata) {
    ServerContext *ctx = (ServerContext *)userdata;
    /* Xử lý recv_frame / send_frame / auth cho client_fd */
    auth_revoke_by_fd(ctx->auth, client_fd);
    close(client_fd);
}

/* 1. Khởi tạo pool trước khi lắng nghe kết nối */
WorkerPool *pool = worker_pool_create(4, 32, handle_client_session, &server_ctx);
if (!pool) {
    return -1;
}

/* 2. Trong vòng lặp accept(): đẩy socket vào pool */
int client_fd = accept(listen_fd, NULL, NULL);
if (client_fd >= 0) {
    if (worker_pool_submit(pool, client_fd) != 0) {
        /* Hàng đợi đầy hoặc server đang tắt: bắt buộc tự đóng socket */
        close(client_fd);
    }
}

/* 3. Khi tắt Server: thu dọn toàn bộ luồng */
worker_pool_destroy(pool);
```

---

## 5. Quy tắc bắt buộc

1. **Khi `worker_pool_submit()` trả về `-1`, caller chịu trách nhiệm đóng `client_fd`.** Lúc này `client_fd` chưa hề được đưa vào hàng đợi nên worker thread sẽ không bao giờ nhận và đóng socket đó; bỏ sót `close(client_fd)` sẽ gây rò rỉ file descriptor.
2. **Khi `worker_pool_submit()` trả về `0`, quyền sở hữu `client_fd` thuộc về `handler`.** Luồng gọi `submit()` không được tiếp tục đọc, ghi hay gọi `close(client_fd)` nữa; hàm `handler` bắt buộc phải gọi `close(client_fd)` trước khi kết thúc.
3. **Không truyền `num_threads` hoặc `queue_size` vượt quá phạm vi `INT_MAX`**, vì bên trong struct lưu trữ hai giá trị này bằng kiểu `int`.
4. **Dữ liệu trỏ bởi `userdata` phải tồn tại suốt vòng đời của `WorkerPool`.** Không giải phóng `userdata` trước khi gọi xong `worker_pool_destroy(pool)`.
5. **Không gọi `worker_pool_destroy()` từ chính bên trong hàm `handler`.** Một worker thread tự gọi `pthread_join()` lên chính nó sẽ gây deadlock hoặc lỗi `EDEADLK`.
6. **Không gọi `worker_pool_destroy()` đồng thời từ nhiều thread hoặc gọi lặp lại trên cùng một con trỏ `pool`** (trừ trường hợp truyền `NULL`).

---

## 6. Các trường hợp đã kiểm tra

Module đã được kiểm thử đơn vị (unit test) qua các bài kiểm tra thường, biên và tải cao đa luồng:

| Tình huống | Kết quả |
|---|---|
| Khởi tạo với `num_threads = 0`, `queue_size = 0`, hoặc `handler = NULL` | Trả về `NULL` |
| Gọi `worker_pool_submit(NULL, ...)` hoặc `worker_pool_submit(pool, -1)` | Trả về `-1` |
| Gọi `worker_pool_destroy(NULL)` hoặc hủy ngay khi hàng đợi rỗng | Thoát an toàn, không lỗi hay treo |
| Gửi 12 kết nối vào pool 4 worker, hàng đợi 16 phần tử | Xử lý đủ cả 12 kết nối trước khi `destroy()` kết thúc |
| Quá tải hàng đợi (2 worker chậm, `max_queue = 3`, đẩy liên tiếp 10 kết nối) | Chấp nhận tối đa `2..5` kết nối (đang chạy + trong queue), từ chối phần dư (`-1`), và xử lý trọn vẹn các kết nối đã nhận |
| 8 producer thread đẩy đồng thời 2.000 kết nối (`8 x 250`) qua hàng đợi vòng 32 chỗ | Chỉ số `front`/`rear` quấn chiếu chính xác, tổng số xử lý bằng đúng số submit thành công |
| Ép gọi `worker_pool_destroy()` 100 vòng lặp trong lúc worker đang bận và hàng đợi còn job chờ | Không deadlock, không mất job đã được `submit()` chấp nhận |
| Khởi tạo và hủy pool 1.500 chu kỳ liên tiếp (mỗi chu kỳ 8 kết nối socketpair) | Số lượng file descriptor đang mở trước và sau khi chạy bằng nhau tuyệt đối (không rò rỉ `fd`) |

---

## 7. Giới hạn hiện tại

- **Kích thước hàng đợi cố định sau khi khởi tạo.** Hàng đợi không tự động mở rộng khi tải tăng đột biến; nếu `max_queue` quá nhỏ so với lượng kết nối đồng thời, các kết nối mới sẽ bị từ chối ngay lập tức.
- **Không hỗ trợ hủy ngang (force stop) bỏ qua job trong hàng đợi.** `worker_pool_destroy()` luôn chạy cạn toàn bộ job đã được chấp nhận trong `queue`; nếu một `handler` bị treo vô hạn do lỗi logic bên ngoài, `worker_pool_destroy()` sẽ chờ mãi tại `pthread_join()`.
- **Chưa kiểm tra lỗi trả về của `pthread_mutex_init` và `pthread_cond_init`.** Trên Linux/POSIX thông thường hai hàm này luôn thành công, nhưng về mặt chặt chẽ có thể bổ sung kiểm tra tương tự `auth_manager_create()`.