#include <stdlib.h>
#include "queue.h"

int queue_init(line_queue_t *queue)
{
    if (queue == NULL) {
        return -1;
    }

    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;
    queue->closed = 0;

    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&queue->not_empty, NULL) != 0) {
        pthread_mutex_destroy(&queue->mutex);
        return -1;
    }
    if (pthread_cond_init(&queue->not_full, NULL) != 0) {
        pthread_cond_destroy(&queue->not_empty);
        pthread_mutex_destroy(&queue->mutex);
        return -1;
    }

    return 0;
}

void queue_close(line_queue_t *queue)
{
    if (queue == NULL) {
        return;
    }

    pthread_mutex_lock(&queue->mutex);
    queue->closed = 1;
    pthread_cond_broadcast(&queue->not_empty);
    pthread_cond_broadcast(&queue->not_full);
    pthread_mutex_unlock(&queue->mutex);
}

void queue_destroy(line_queue_t *queue)
{
    int i;

    if (queue == NULL) {
        return;
    }

    for (i = 0; i < queue->count; i++) {
        int index = (queue->head + i) % QUEUE_CAPACITY;
        free(queue->items[index]);
        queue->items[index] = NULL;
    }

    pthread_cond_destroy(&queue->not_empty);
    pthread_cond_destroy(&queue->not_full);
    pthread_mutex_destroy(&queue->mutex);
}

int queue_push(line_queue_t *queue, char *line, volatile sig_atomic_t *stop_flag)
{
    if (queue == NULL || line == NULL) {
        return 0;
    }

    pthread_mutex_lock(&queue->mutex);
    while (!queue->closed && queue->count == QUEUE_CAPACITY && !(stop_flag && *stop_flag)) {
        pthread_cond_wait(&queue->not_full, &queue->mutex);
    }

    if (queue->closed || (stop_flag && *stop_flag)) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }

    queue->items[queue->tail] = line;
    queue->tail = (queue->tail + 1) % QUEUE_CAPACITY;
    queue->count++;

    pthread_cond_signal(&queue->not_empty);
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

int queue_pop(line_queue_t *queue, char **line, volatile sig_atomic_t *stop_flag)
{
    if (queue == NULL || line == NULL) {
        return 0;
    }

    pthread_mutex_lock(&queue->mutex);
    while (queue->count == 0 && !queue->closed && !(stop_flag && *stop_flag)) {
        pthread_cond_wait(&queue->not_empty, &queue->mutex);
    }

    if (queue->count == 0 && (queue->closed || (stop_flag && *stop_flag))) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }

    *line = queue->items[queue->head];
    queue->items[queue->head] = NULL;
    queue->head = (queue->head + 1) % QUEUE_CAPACITY;
    queue->count--;

    pthread_cond_signal(&queue->not_full);
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}
