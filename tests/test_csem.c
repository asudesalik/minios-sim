#include "../src/sync/csem.h"
#include <pthread.h>
#include <stdio.h>

static csem_t sem;
static int counter = 0;

static void *increment(void *argument)
{
    (void)argument;

    for (int i = 0; i < 10000; i++) {
        if (csem_wait(&sem) != 0) {
            return (void *)1;
        }

        counter++;

        if (csem_post(&sem) != 0) {
            return (void *)1;
        }
    }

    return NULL;
}

int main(void)
{
    pthread_t threads[4];
    int created = 0;
    int failed = 0;

    if (csem_init(&sem, 1) != 0) {
        fprintf(stderr, "error: semaphore initialization failed\n");
        return 1;
    }

    for (int i = 0; i < 4; i++) {
        if (pthread_create(&threads[i], NULL, increment, NULL) != 0) {
            failed = 1;
            break;
        }

        created++;
    }

    for (int i = 0; i < created; i++) {
        void *result;

        if (pthread_join(threads[i], &result) != 0) {
            fprintf(stderr, "error: thread join failed\n");
            return 1;
        }

        if (result != NULL) {
            failed = 1;
        }
    }

    if (csem_destroy(&sem) != 0) {
        failed = 1;
    }

    if (failed || counter != 40000) {
        fprintf(stderr, "error: semaphore test failed\n");
        return 1;
    }

    printf("PASS: semaphore protected counter = %d\n", counter);
    return 0;
}