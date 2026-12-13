#define _POSIX_C_SOURCE 200809L

#include "rw.h"
#include "csem.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    int readers;
    int writers;
    int operations;
    int active_readers;
    int active_writer;
    int waiting_readers;
    int waiting_writers;
    int max_readers;
    int completed;
    int failed;
    unsigned long long record;
    double longest_writer_wait;
    pthread_mutex_t mutex;
    csem_t reader_queue;
    csem_t writer_queue;
    struct timespec start;
} RwShared;

typedef struct {
    RwShared *shared;
    int id;
    unsigned int random_state;
} RwWorker;

static double rw_elapsed(const RwShared *shared)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (double)(now.tv_sec - shared->start.tv_sec)
         + (double)(now.tv_nsec - shared->start.tv_nsec)
         / 1000000000.0;
}

static void rw_pause(RwWorker *worker)
{
    worker->random_state = worker->random_state * 1664525u
                         + 1013904223u;

    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = 100000L
                  + (long)(worker->random_state % 1000u) * 1000L
    };

    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
    }
}
static void admit_waiting(RwShared *shared)
{
    assert(shared->active_readers >= 0);
    assert(shared->active_writer == 0 ||
           shared->active_writer == 1);
    assert(!shared->active_writer || shared->active_readers == 0);

    if (shared->failed || shared->active_writer) {
        return;
    }

    if (shared->waiting_writers > 0) {
        if (shared->active_readers == 0) {
            shared->waiting_writers--;
            shared->active_writer = 1;

            if (csem_post(&shared->writer_queue) != 0) {
                shared->failed = 1;
            }
        }

        return;
    }

    while (shared->waiting_readers > 0) {
        assert(shared->waiting_writers == 0);

        shared->waiting_readers--;
        shared->active_readers++;

        if (shared->active_readers > shared->max_readers) {
            shared->max_readers = shared->active_readers;
        }

        if (csem_post(&shared->reader_queue) != 0) {
            shared->failed = 1;
            return;
        }
    }
}

static void stop_rw(RwShared *shared)
{
    pthread_mutex_lock(&shared->mutex);
    shared->failed = 1;
    pthread_mutex_unlock(&shared->mutex);

    for (int i = 0; i < shared->readers; i++) {
        csem_post(&shared->reader_queue);
    }

    for (int i = 0; i < shared->writers; i++) {
        csem_post(&shared->writer_queue);
    }
}
static void *read_record(void *argument)
{
    RwWorker *worker = argument;
    RwShared *shared = worker->shared;

    for (int operation = 0; operation < shared->operations; operation++) {
        rw_pause(worker);

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        shared->waiting_readers++;
        admit_waiting(shared);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_wait(&shared->reader_queue) != 0) {
            stop_rw(shared);
            return NULL;
        }

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        assert(shared->active_writer == 0);
        assert(shared->active_readers > 0);

        unsigned long long value = shared->record;

        printf("[%.4f] R%d read start value=%llu (readers=%d)\n",
               rw_elapsed(shared), worker->id, value,
               shared->active_readers);

        pthread_mutex_unlock(&shared->mutex);

        rw_pause(worker);

        pthread_mutex_lock(&shared->mutex);

        assert(shared->active_writer == 0);
        assert(shared->active_readers > 0);
        assert(shared->record == value);

        printf("[%.4f] R%d read end value=%llu\n",
               rw_elapsed(shared), worker->id, value);

        shared->active_readers--;
        admit_waiting(shared);

        int failed = shared->failed;
        pthread_mutex_unlock(&shared->mutex);

        if (failed) {
            return NULL;
        }
    }

    pthread_mutex_lock(&shared->mutex);
    shared->completed++;
    pthread_mutex_unlock(&shared->mutex);

    return NULL;
}
static void *write_record(void *argument)
{
    RwWorker *worker = argument;
    RwShared *shared = worker->shared;

    for (int operation = 0; operation < shared->operations; operation++) {
        rw_pause(worker);

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        double wait_start = rw_elapsed(shared);

        shared->waiting_writers++;
        admit_waiting(shared);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_wait(&shared->writer_queue) != 0) {
            stop_rw(shared);
            return NULL;
        }

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        assert(shared->active_writer == 1);
        assert(shared->active_readers == 0);

        double waited = rw_elapsed(shared) - wait_start;

        if (waited > shared->longest_writer_wait) {
            shared->longest_writer_wait = waited;
        }

        printf("[%.4f] W%d write start\n",
               rw_elapsed(shared), worker->id);

        pthread_mutex_unlock(&shared->mutex);

        rw_pause(worker);

        pthread_mutex_lock(&shared->mutex);

        assert(shared->active_writer == 1);
        assert(shared->active_readers == 0);

        shared->record++;

        printf("[%.4f] W%d write end value=%llu\n",
               rw_elapsed(shared), worker->id, shared->record);

        shared->active_writer = 0;
        admit_waiting(shared);

        int failed = shared->failed;
        pthread_mutex_unlock(&shared->mutex);

        if (failed) {
            return NULL;
        }
    }

    pthread_mutex_lock(&shared->mutex);
    shared->completed++;
    pthread_mutex_unlock(&shared->mutex);

    return NULL;
}
static int prepare_rw(RwShared *shared)
{
    if (pthread_mutex_init(&shared->mutex, NULL) != 0) {
        return 1;
    }

    if (csem_init(&shared->reader_queue, 0) != 0) {
        pthread_mutex_destroy(&shared->mutex);
        return 1;
    }

    if (csem_init(&shared->writer_queue, 0) != 0) {
        csem_destroy(&shared->reader_queue);
        pthread_mutex_destroy(&shared->mutex);
        return 1;
    }

    if (clock_gettime(CLOCK_MONOTONIC, &shared->start) != 0) {
        csem_destroy(&shared->writer_queue);
        csem_destroy(&shared->reader_queue);
        pthread_mutex_destroy(&shared->mutex);
        return 1;
    }

    return 0;
}

static int monitor_rw(RwShared *shared)
{
    for (;;) {
        pthread_mutex_lock(&shared->mutex);

        int failed = shared->failed;
        int finished =
            shared->completed == shared->readers + shared->writers;
        int timed_out = rw_elapsed(shared) >= 20.0;

        pthread_mutex_unlock(&shared->mutex);

        if (failed) {
            stop_rw(shared);
            fprintf(stderr, "error: reader-writer simulation stopped\n");
            return 1;
        }

        if (finished) {
            return 0;
        }

        if (timed_out) {
            stop_rw(shared);
            fprintf(stderr, "error: reader-writer time limit exceeded\n");
            return 1;
        }

        struct timespec delay = {
            .tv_sec = 0,
            .tv_nsec = 1000000L
        };

        while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
        }
    }
}

static void destroy_rw(RwShared *shared)
{
    csem_destroy(&shared->writer_queue);
    csem_destroy(&shared->reader_queue);
    pthread_mutex_destroy(&shared->mutex);
}
int run_rw(int readers, int writers, int operations,
           unsigned int seed)
{
    if (readers < 1 || readers > 62 ||
        writers < 1 || writers > 62 ||
        readers + writers > 63 ||
        operations < 1 || operations > 10000) {
        fprintf(stderr, "error: invalid reader-writer limits\n");
        return 1;
    }

    RwShared shared = {
        .readers = readers,
        .writers = writers,
        .operations = operations
    };

    if (prepare_rw(&shared) != 0) {
        fprintf(stderr, "error: reader-writer initialization failed\n");
        return 1;
    }

    pthread_t threads[63];
    RwWorker workers[63];
    int created = 0;
    int result = 0;
    int total = readers + writers;

    for (int i = 0; i < total; i++) {
        int is_writer = i < writers;

        workers[i] = (RwWorker) {
            .shared = &shared,
            .id = is_writer ? i + 1 : i - writers + 1,
            .random_state = seed + (unsigned int)i + 1u
        };

        void *(*action)(void *) =
            is_writer ? write_record : read_record;

        if (pthread_create(&threads[i], NULL, action,
                           &workers[i]) != 0) {
            fprintf(stderr, "error: reader-writer thread creation failed\n");
            stop_rw(&shared);
            result = 1;
            break;
        }

        created++;
    }

    if (result == 0) {
        result = monitor_rw(&shared);
    }

    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }

    unsigned long long expected =
        (unsigned long long)writers * (unsigned int)operations;

    if (result == 0) {
        int verified =
            !shared.failed &&
            shared.completed == total &&
            shared.record == expected &&
            shared.active_readers == 0 &&
            shared.active_writer == 0 &&
            shared.waiting_readers == 0 &&
            shared.waiting_writers == 0 &&
            shared.max_readers >= 1 &&
            shared.max_readers <= readers;

        if (!verified) {
            fprintf(stderr, "error: reader-writer verification failed\n");
            result = 1;
        } else {
            printf("Final value: %llu\n", shared.record);
            printf("Expected value: %llu\n", expected);
            printf("Max simultaneous readers: %d\n", shared.max_readers);
            printf("Longest writer wait: %.6f seconds\n",
                   shared.longest_writer_wait);
            printf("VERIFIED: reader-writer invariants preserved\n");
        }
    }

    destroy_rw(&shared);
    return result;
}