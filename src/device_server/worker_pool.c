#include "../../include/worker_pool.h"

#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

struct WorkerPool{
    pthread_t *threads;
    int num_threads;
    
    int *queue;
    int max_queue;
    int front;
    int rear;
    int size;

    int stopped;
    worker_client_handler_fn handler;
    void *userdata;
    pthread_mutex_t lock;
    pthread_cond_t cond;
};

static void push_fd(WorkerPool *pool, int client_fd){
    pool->queue[pool->rear] = client_fd;
    pool->rear = (pool->rear + 1) % pool->max_queue;
    pool->size++;
}

static int pop_fd(WorkerPool *pool){
    int fd = pool->queue[pool->front];
    pool->front = (pool->front + 1) % pool->max_queue;
    pool->size--;
    return fd;
}

static void *worker_loop(void *arg){
    WorkerPool *pool = (WorkerPool*)arg;
    while(1){
        pthread_mutex_lock(&pool->lock);
        while(pool->size == 0 && pool->stopped == 0){
            pthread_cond_wait(&pool->cond, &pool->lock);
        }
        if(pool->stopped == 1 && pool->size == 0){
            pthread_mutex_unlock(&pool->lock);
            break;
        }
        int client_fd = pop_fd(pool);
        pthread_mutex_unlock(&pool->lock);
        if(client_fd >= 0 && pool->handler != NULL){
            pool->handler(client_fd, pool->userdata);
        }
    }
    return NULL;
}

int worker_pool_submit(WorkerPool *pool, int client_fd){
    if(pool == NULL || client_fd < 0) return -1;
    pthread_mutex_lock(&pool->lock);
    if(pool->stopped == 1 || pool->size >= pool->max_queue){
        pthread_mutex_unlock(&pool->lock);
        return -1;
    }
    push_fd(pool, client_fd);
    pthread_cond_signal(&pool->cond);
    pthread_mutex_unlock(&pool->lock);
    return 0;
}

void worker_pool_destroy(WorkerPool *pool){
    if(pool == NULL) return;
    pthread_mutex_lock(&pool->lock);
    pool->stopped = 1;
    pthread_cond_broadcast(&pool->cond);
    pthread_mutex_unlock(&pool->lock);

    for(int i = 0; i < pool->num_threads; i++){
        pthread_join(pool->threads[i], NULL);
    }
    pthread_cond_destroy(&pool->cond);
    pthread_mutex_destroy(&pool->lock);
    free(pool->threads);
    pool->threads = NULL;
    free(pool->queue);
    pool->queue = NULL;
    free(pool);
    pool = NULL;
}

WorkerPool *worker_pool_create(size_t num_threads, size_t queue_size, worker_client_handler_fn handler, void *userdata){
    if(num_threads == 0 || queue_size == 0 || handler == NULL) return NULL;
    WorkerPool *pool = calloc(1, sizeof(WorkerPool));
    if(!pool) return NULL;
    pool->num_threads = (int)num_threads;
    pool->max_queue = (int)queue_size;
    pool->handler = handler;
    pool->userdata = userdata;
    pool->threads = calloc(num_threads, sizeof(pthread_t));
    pool->queue = calloc(queue_size, sizeof(int));
    if(pool->threads == NULL || pool->queue == NULL){
        free(pool->threads);
        pool->threads = NULL;
        free(pool->queue);
        pool->queue = NULL;
        free(pool);
        pool = NULL;
        return NULL;
    }
    pthread_mutex_init(&pool->lock, NULL);
    pthread_cond_init(&pool->cond, NULL);

    int created = 0;
    for(int i = 0; i < pool->num_threads; i++){
        if(pthread_create(&pool->threads[i], NULL, worker_loop, pool) != 0){
            break;
        }
        created++;
    }
    if(created < pool->num_threads){
        pool->num_threads = created;
        worker_pool_destroy(pool);
        return NULL;
    }
    return pool;
}