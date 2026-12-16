#include "../include/worker_pool.h"

#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct {
    pthread_mutex_t mtx;
    int handled_count;
    int sleep_us;
} SharedCtx;

typedef struct {
    WorkerPool *pool;
    int num_submits;
    int success_count;
    int reject_count;
} ProducerArg;

static int count_open_fds(void) {
    int count = 0;
    for (int fd = 0; fd < 1024; fd++) {
        if (fcntl(fd, F_GETFL) != -1) {
            count++;
        }
    }
    return count;
}

static int send_and_submit(WorkerPool *pool, const char *msg) {
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        return -1;
    }

    size_t len = 0;
    while (msg[len] != '\0') {
        len++;
    }
    if (len > 0) {
        ssize_t sent = write(sv[0], msg, len);
        (void)sent;
    }
    close(sv[0]);

    int rc = worker_pool_submit(pool, sv[1]);
    if (rc != 0) {
        close(sv[1]);
        return -1;
    }
    return 0;
}

static void normal_handler(int client_fd, void *userdata) {
    SharedCtx *ctx = (SharedCtx *)userdata;
    char buf[64];
    ssize_t n = read(client_fd, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
    }
    close(client_fd);

    pthread_mutex_lock(&ctx->mtx);
    ctx->handled_count++;
    pthread_mutex_unlock(&ctx->mtx);
}

static void slow_handler(int client_fd, void *userdata) {
    SharedCtx *ctx = (SharedCtx *)userdata;
    char buf[64];
    ssize_t n = read(client_fd, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
    }
    if (ctx->sleep_us > 0) {
        usleep((useconds_t)ctx->sleep_us);
    }
    close(client_fd);

    pthread_mutex_lock(&ctx->mtx);
    ctx->handled_count++;
    pthread_mutex_unlock(&ctx->mtx);
}

static void *producer_thread(void *arg) {
    ProducerArg *p = (ProducerArg *)arg;
    for (int i = 0; i < p->num_submits; i++) {
        if (send_and_submit(p->pool, "CMD") == 0) {
            p->success_count++;
        } else {
            p->reject_count++;
        }
    }
    return NULL;
}

static void test_normal(void) {
    SharedCtx ctx;
    pthread_mutex_init(&ctx.mtx, NULL);
    ctx.handled_count = 0;
    ctx.sleep_us = 0;

    WorkerPool *pool = worker_pool_create(4, 16, normal_handler, &ctx);
    assert(pool != NULL);

    for (int i = 0; i < 12; i++) {
        assert(send_and_submit(pool, "HELLO") == 0);
    }

    worker_pool_destroy(pool);
    assert(ctx.handled_count == 12);

    pthread_mutex_destroy(&ctx.mtx);
    printf("[PASS] test_normal\n");
}

static void test_boundary(void) {
    SharedCtx ctx;
    pthread_mutex_init(&ctx.mtx, NULL);
    ctx.handled_count = 0;
    ctx.sleep_us = 50000;

    /* Tham số create không hợp lệ */
    assert(worker_pool_create(0, 8, normal_handler, NULL) == NULL);
    assert(worker_pool_create(4, 0, normal_handler, NULL) == NULL);
    assert(worker_pool_create(4, 8, NULL, NULL) == NULL);

    /* Tham số submit / destroy biên */
    assert(worker_pool_submit(NULL, 1) == -1);
    worker_pool_destroy(NULL);

    /* Tạo và hủy ngay khi hàng đợi rỗng */
    WorkerPool *empty_pool = worker_pool_create(2, 4, normal_handler, NULL);
    assert(empty_pool != NULL);
    assert(worker_pool_submit(empty_pool, -1) == -1);
    worker_pool_destroy(empty_pool);

    /* Hàng đợi đầy (2 worker chậm, max_queue = 3) */
    WorkerPool *full_pool = worker_pool_create(2, 3, slow_handler, &ctx);
    assert(full_pool != NULL);

    int accepted = 0;
    int rejected = 0;
    for (int i = 0; i < 10; i++) {
        if (send_and_submit(full_pool, "GET_INFO") == 0) {
            accepted++;
        } else {
            rejected++;
        }
    }
    assert(accepted >= 2 && accepted <= 5);
    assert(rejected > 0);
    assert(accepted + rejected == 10);

    /* Destroy khi vẫn còn job đang chạy/chờ */
    worker_pool_destroy(full_pool);
    assert(ctx.handled_count == accepted);

    pthread_mutex_destroy(&ctx.mtx);
    printf("[PASS] test_boundary\n");
}

static void test_advanced(void) {
    /* 1. Nhiều producer submit đồng thời + quấn chiếu vòng lặp front/rear */
    SharedCtx ctx;
    pthread_mutex_init(&ctx.mtx, NULL);
    ctx.handled_count = 0;
    ctx.sleep_us = 200;

    const int num_producers = 8;
    const int submits_per_producer = 250;

    WorkerPool *pool = worker_pool_create(4, 32, slow_handler, &ctx);
    assert(pool != NULL);

    pthread_t prods[8];
    ProducerArg args[8];
    for (int i = 0; i < num_producers; i++) {
        args[i].pool = pool;
        args[i].num_submits = submits_per_producer;
        args[i].success_count = 0;
        args[i].reject_count = 0;
        assert(pthread_create(&prods[i], NULL, producer_thread, &args[i]) == 0);
    }

    int total_ok = 0;
    int total_rej = 0;
    for (int i = 0; i < num_producers; i++) {
        pthread_join(prods[i], NULL);
        total_ok += args[i].success_count;
        total_rej += args[i].reject_count;
    }
    assert(total_ok + total_rej == num_producers * submits_per_producer);

    worker_pool_destroy(pool);
    assert(ctx.handled_count == total_ok);
    pthread_mutex_destroy(&ctx.mtx);

    /* 2. Ép destroy ngay khi worker chậm và queue đang có job chờ */
    for (int round = 0; round < 100; round++) {
        SharedCtx c_busy;
        pthread_mutex_init(&c_busy.mtx, NULL);
        c_busy.handled_count = 0;
        c_busy.sleep_us = 100000;

        WorkerPool *p_busy = worker_pool_create(2, 16, slow_handler, &c_busy);
        assert(p_busy != NULL);

        int accepted = 0;
        for (int j = 0; j < 20; j++) {
            if (send_and_submit(p_busy, "BUSY") == 0) {
                accepted++;
            }
        }
        worker_pool_destroy(p_busy);
        assert(c_busy.handled_count <= accepted);
        pthread_mutex_destroy(&c_busy.mtx);
    }

    /* 3. Tạo và hủy pool lặp lại 1500 lần + kiểm tra không rò rỉ fd */
    int fd_before = count_open_fds();
    for (int cycle = 0; cycle < 1500; cycle++) {
        SharedCtx c2;
        pthread_mutex_init(&c2.mtx, NULL);
        c2.handled_count = 0;
        c2.sleep_us = 0;

        WorkerPool *p2 = worker_pool_create(4, 16, normal_handler, &c2);
        assert(p2 != NULL);
        for (int j = 0; j < 8; j++) {
            assert(send_and_submit(p2, "PING") == 0);
        }
        worker_pool_destroy(p2);
        assert(c2.handled_count == 8);
        pthread_mutex_destroy(&c2.mtx);
    }
    int fd_after = count_open_fds();
    assert(fd_after == fd_before);

    printf("[PASS] test_advanced\n");
}

int main(void) {
    test_normal();
    test_boundary();
    test_advanced();
    printf("All worker_pool tests passed!\n");
    return 0;
}