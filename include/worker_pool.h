#ifndef WORKER_POOL_H
#define WORKER_POOL_H

#include <stddef.h>

typedef void (*worker_client_handler_fn)(int client_fd, void *userdata);

typedef struct WorkerPool WorkerPool;

WorkerPool *worker_pool_create(size_t num_threads, size_t queue_size, worker_client_handler_fn handler, void *userdata);

int worker_pool_submit(WorkerPool *pool, int client_fd);

void worker_pool_destroy(WorkerPool *pool);

#endif