#ifndef QUEUE_H
#define QUEUE_H

#include "common.h"

int queue_init(line_queue_t *queue);
void queue_close(line_queue_t *queue);
void queue_destroy(line_queue_t *queue);
int queue_push(line_queue_t *queue, char *line, volatile sig_atomic_t *stop_flag);
int queue_pop(line_queue_t *queue, char **line, volatile sig_atomic_t *stop_flag);

#endif
