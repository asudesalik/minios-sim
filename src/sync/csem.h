#ifndef CSEM_H
#define CSEM_H

#include <pthread.h>

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    unsigned int count;
} csem_t;

int csem_init(csem_t *sem, unsigned int value);
int csem_wait(csem_t *sem);
int csem_post(csem_t *sem);
int csem_destroy(csem_t *sem);

#endif