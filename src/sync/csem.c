#include "csem.h"
#include <errno.h>
#include <limits.h>

int csem_init(csem_t *sem, unsigned int value)
{
    int result = pthread_mutex_init(&sem->mutex, NULL);

    if (result != 0) {
        return result;
    }

    result = pthread_cond_init(&sem->condition, NULL);

    if (result != 0) {
        pthread_mutex_destroy(&sem->mutex);
        return result;
    }

    sem->count = value;
    return 0;
}

int csem_wait(csem_t *sem)
{
    int result = pthread_mutex_lock(&sem->mutex);

    if (result != 0) {
        return result;
    }

    while (sem->count == 0) {
        result = pthread_cond_wait(&sem->condition, &sem->mutex);

        if (result != 0) {
            pthread_mutex_unlock(&sem->mutex);
            return result;
        }
    }

    sem->count--;
    return pthread_mutex_unlock(&sem->mutex);
}

int csem_post(csem_t *sem)
{
    int result = pthread_mutex_lock(&sem->mutex);

    if (result != 0) {
        return result;
    }

    if (sem->count == UINT_MAX) {
        pthread_mutex_unlock(&sem->mutex);
        return EOVERFLOW;
    }

    sem->count++;

    result = pthread_cond_signal(&sem->condition);
    int unlock_result = pthread_mutex_unlock(&sem->mutex);

    return result != 0 ? result : unlock_result;
}

int csem_destroy(csem_t *sem)
{
    int result = pthread_cond_destroy(&sem->condition);

    if (result != 0) {
        return result;
    }

    return pthread_mutex_destroy(&sem->mutex);
}