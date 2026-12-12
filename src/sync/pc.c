#define _POSIX_C_SOURCE 200809L

#include "pc.h"
#include "csem.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    int *buffer;
    unsigned char *seen;
    int capacity;
    int head;
    int tail;
    int count;
    int items;
    int next_item;
    int consumed;
    unsigned long long checksum;
    int failed;
    int worker_count;
    pthread_mutex_t mutex;
    csem_t empty;
    csem_t full;
    struct timespec start;
} PcShared;

typedef struct {
    PcShared *shared;
    int id;
    unsigned int random_state;
} PcWorker;

static void pause_worker(PcWorker *worker)
{
    worker->random_state = worker->random_state * 1664525u
                         + 1013904223u;

    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = (long)(worker->random_state % 100u) * 1000L
    };

    nanosleep(&delay, NULL);
}

static double elapsed_seconds(const PcShared *shared)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (double)(now.tv_sec - shared->start.tv_sec)
         + (double)(now.tv_nsec - shared->start.tv_nsec)
         / 1000000000.0;
}
static void stop_workers(PcShared *shared)
{
    pthread_mutex_lock(&shared->mutex);

    int first_failure = !shared->failed;
    shared->failed = 1;

    pthread_mutex_unlock(&shared->mutex);

    if (first_failure) {
        for (int i = 0; i < shared->worker_count; i++) {
            csem_post(&shared->empty);
            csem_post(&shared->full);
        }
    }
}

static void *produce(void *argument)
{
    PcWorker *worker = argument;
    PcShared *shared = worker->shared;

    for (;;) {
        pthread_mutex_lock(&shared->mutex);

        int finished = shared->failed ||
                       shared->next_item > shared->items;

        pthread_mutex_unlock(&shared->mutex);

        if (finished) {
            return NULL;
        }

        pause_worker(worker);

        if (csem_wait(&shared->empty) != 0) {
            stop_workers(shared);
            return NULL;
        }

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        if (elapsed_seconds(shared) >= 20.0) {
            pthread_mutex_unlock(&shared->mutex);
            stop_workers(shared);
            return NULL;
        }

        if (shared->next_item > shared->items) {
            pthread_mutex_unlock(&shared->mutex);
            csem_post(&shared->empty);
            return NULL;
        }

        assert(shared->count >= 0);
        assert(shared->count < shared->capacity);

        int item = shared->next_item++;

        shared->buffer[shared->tail] = item;
        shared->tail = (shared->tail + 1) % shared->capacity;
        shared->count++;

        assert(shared->count <= shared->capacity);

        printf("[%.4f] P%d put item %d (count=%d/%d)\n",
               elapsed_seconds(shared), worker->id, item,
               shared->count, shared->capacity);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_post(&shared->full) != 0) {
            stop_workers(shared);
            return NULL;
        }
    }
}
static void *consume(void *argument)
{
    PcWorker *worker = argument;
    PcShared *shared = worker->shared;

    for (;;) {
        pause_worker(worker);

        if (csem_wait(&shared->full) != 0) {
            stop_workers(shared);
            return NULL;
        }

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        if (elapsed_seconds(shared) >= 20.0) {
            pthread_mutex_unlock(&shared->mutex);
            stop_workers(shared);
            return NULL;
        }

        assert(shared->count > 0);
        assert(shared->count <= shared->capacity);

        int item = shared->buffer[shared->head];

        shared->head = (shared->head + 1) % shared->capacity;
        shared->count--;

        assert(shared->count >= 0);

        if (item == 0) {
            pthread_mutex_unlock(&shared->mutex);
            csem_post(&shared->empty);
            return NULL;
        }

        if (item < 1 || item > shared->items ||
            shared->seen[item] != 0) {
            pthread_mutex_unlock(&shared->mutex);
            stop_workers(shared);
            return NULL;
        }

        shared->seen[item] = 1;
        shared->consumed++;
        shared->checksum += (unsigned int)item;

        printf("[%.4f] C%d got item %d (count=%d/%d)\n",
               elapsed_seconds(shared), worker->id, item,
               shared->count, shared->capacity);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_post(&shared->empty) != 0) {
            stop_workers(shared);
            return NULL;
        }
    }
}
static int prepare_pc(PcShared *shared)
{
    shared->buffer = calloc((size_t)shared->capacity, sizeof(int));
    shared->seen = calloc((size_t)shared->items + 1,
                          sizeof(unsigned char));

    if (shared->buffer == NULL || shared->seen == NULL) {
        free(shared->buffer);
        free(shared->seen);
        return 1;
    }

    if (pthread_mutex_init(&shared->mutex, NULL) != 0) {
        free(shared->buffer);
        free(shared->seen);
        return 1;
    }

    if (csem_init(&shared->empty,
                  (unsigned int)shared->capacity) != 0) {
        pthread_mutex_destroy(&shared->mutex);
        free(shared->buffer);
        free(shared->seen);
        return 1;
    }

    if (csem_init(&shared->full, 0) != 0) {
        csem_destroy(&shared->empty);
        pthread_mutex_destroy(&shared->mutex);
        free(shared->buffer);
        free(shared->seen);
        return 1;
    }

    if (clock_gettime(CLOCK_MONOTONIC, &shared->start) != 0) {
        csem_destroy(&shared->full);
        csem_destroy(&shared->empty);
        pthread_mutex_destroy(&shared->mutex);
        free(shared->buffer);
        free(shared->seen);
        return 1;
    }

    return 0;
}

static int send_finish(PcShared *shared)
{
    if (csem_wait(&shared->empty) != 0) {
        stop_workers(shared);
        return 1;
    }

    pthread_mutex_lock(&shared->mutex);

    if (shared->failed) {
        pthread_mutex_unlock(&shared->mutex);
        return 1;
    }

    assert(shared->count >= 0);
    assert(shared->count < shared->capacity);

    shared->buffer[shared->tail] = 0;
    shared->tail = (shared->tail + 1) % shared->capacity;
    shared->count++;

    pthread_mutex_unlock(&shared->mutex);

    if (csem_post(&shared->full) != 0) {
        stop_workers(shared);
        return 1;
    }

    return 0;
}
int run_pc(int producers, int consumers, int capacity,
           int items, unsigned int seed)
{
    if (producers < 1 || producers > 62 ||
        consumers < 1 || consumers > 62 ||
        producers + consumers > 63 ||
        capacity < 1 || capacity > 100000 ||
        items < 1 || items > 100000) {
        fprintf(stderr, "error: invalid producer-consumer limits\n");
        return 1;
    }

    PcShared shared = {
        .capacity = capacity,
        .items = items,
        .next_item = 1,
        .worker_count = producers + consumers
    };

    if (prepare_pc(&shared) != 0) {
        fprintf(stderr, "error: producer-consumer initialization failed\n");
        return 1;
    }

    pthread_t producer_threads[63];
    pthread_t consumer_threads[63];
    PcWorker producer_workers[63];
    PcWorker consumer_workers[63];

    int producers_created = 0;
    int consumers_created = 0;
    int creation_failed = 0;

    for (int i = 0; i < consumers; i++) {
        consumer_workers[i] = (PcWorker) {
            .shared = &shared,
            .id = i + 1,
            .random_state = seed + (unsigned int)i + 1u
        };

        if (pthread_create(&consumer_threads[i], NULL, consume,
                           &consumer_workers[i]) != 0) {
            creation_failed = 1;
            break;
        }

        consumers_created++;
    }

    if (!creation_failed) {
        for (int i = 0; i < producers; i++) {
            producer_workers[i] = (PcWorker) {
                .shared = &shared,
                .id = i + 1,
                .random_state = seed + (unsigned int)consumers
                             + (unsigned int)i + 1u
            };

            if (pthread_create(&producer_threads[i], NULL, produce,
                               &producer_workers[i]) != 0) {
                creation_failed = 1;
                break;
            }

            producers_created++;
        }
    }

    if (creation_failed) {
        stop_workers(&shared);
    }

    for (int i = 0; i < producers_created; i++) {
        pthread_join(producer_threads[i], NULL);
    }

    if (!creation_failed) {
        for (int i = 0; i < consumers_created; i++) {
            if (send_finish(&shared) != 0) {
                break;
            }
        }
    }

    for (int i = 0; i < consumers_created; i++) {
        pthread_join(consumer_threads[i], NULL);
    }

    unsigned long long expected_checksum =
        (unsigned long long)items * ((unsigned long long)items + 1u) / 2u;

    int verified = !shared.failed &&
                   shared.consumed == items &&
                   shared.checksum == expected_checksum &&
                   shared.count == 0 &&
                   shared.next_item == items + 1;

    for (int item = 1; item <= items; item++) {
        if (shared.seen[item] != 1) {
            verified = 0;
        }
    }

    csem_destroy(&shared.full);
    csem_destroy(&shared.empty);
    pthread_mutex_destroy(&shared.mutex);

    free(shared.buffer);
    free(shared.seen);

    if (!verified) {
        fprintf(stderr, "error: producer-consumer verification failed\n");
        return 1;
    }

    printf("Produced: %d\n", items);
    printf("Consumed: %d\n", shared.consumed);
    printf("Checksum: %llu\n", shared.checksum);
    printf("VERIFIED: every item consumed exactly once\n");

    return 0;
}