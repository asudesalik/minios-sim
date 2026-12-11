#define _POSIX_C_SOURCE 200809L

#include "race.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>

typedef struct {
    volatile unsigned long long counter;
    long increments;
    int unsafe;
    pthread_mutex_t mutex;
    struct timespec deadline;
} RaceShared;

typedef struct {
    RaceShared *shared;
    int failed;
} RaceWorker;

static void *increment_counter(void *argument)
{
    RaceWorker *worker = argument;
    RaceShared *shared = worker->shared;

    for (long i = 0; i < shared->increments; i++) {
        if (i % 1024 == 0) {
            struct timespec now;

            if (clock_gettime(CLOCK_MONOTONIC, &now) != 0 ||
                now.tv_sec > shared->deadline.tv_sec ||
                (now.tv_sec == shared->deadline.tv_sec &&
                 now.tv_nsec >= shared->deadline.tv_nsec)) {
                worker->failed = 1;
                return NULL;
            }
        }

        if (shared->unsafe) {
            shared->counter++;
        } else {
            pthread_mutex_lock(&shared->mutex);
            shared->counter++;
            pthread_mutex_unlock(&shared->mutex);
        }
    }

    return NULL;
}
int run_race(int thread_count, long increments, int unsafe)
{
    if (thread_count < 1 || thread_count > 63 || increments < 1) {
        fprintf(stderr, "error: threads must be 1..63 and increments positive\n");
        return 1;
    }

    unsigned long long expected = (unsigned long long)increments;

    if (expected > (~0ULL) / (unsigned int)thread_count) {
        fprintf(stderr, "error: counter total is too large\n");
        return 1;
    }

    expected *= (unsigned int)thread_count;

    RaceShared shared = {
        .counter = 0,
        .increments = increments,
        .unsafe = unsafe
    };

    if (pthread_mutex_init(&shared.mutex, NULL) != 0) {
        fprintf(stderr, "error: cannot initialize mutex\n");
        return 1;
    }

    struct timespec start;
    struct timespec finish;

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        pthread_mutex_destroy(&shared.mutex);
        fprintf(stderr, "error: cannot read clock\n");
        return 1;
    }

    shared.deadline = start;
    shared.deadline.tv_sec += 20;

    pthread_t threads[63];
    RaceWorker workers[63];
    int created = 0;
    int failed = 0;

    for (int i = 0; i < thread_count; i++) {
        workers[i].shared = &shared;
        workers[i].failed = 0;

        if (pthread_create(&threads[i], NULL, increment_counter,
                           &workers[i]) != 0) {
            failed = 1;
            break;
        }

        created++;
    }

    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);

        if (workers[i].failed) {
            failed = 1;
        }
    }

    int clock_failed = clock_gettime(CLOCK_MONOTONIC, &finish);
    pthread_mutex_destroy(&shared.mutex);

    if (failed || clock_failed != 0) {
        fprintf(stderr, "error: race experiment could not finish within limits\n");
        return 1;
    }

    double elapsed = (double)(finish.tv_sec - start.tv_sec)
                   + (double)(finish.tv_nsec - start.tv_nsec) / 1000000000.0;

    printf("Mode: %s\n", unsafe ? "unsafe" : "safe");
    printf("Expected: %llu\n", expected);
    printf("Actual: %llu\n", shared.counter);
    printf("Elapsed: %.6f seconds\n", elapsed);

    if (!unsafe && shared.counter != expected) {
        fprintf(stderr, "error: safe counter verification failed\n");
        return 1;
    }

    return 0;
}