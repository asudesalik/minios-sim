#define _POSIX_C_SOURCE 200809L

#include "philo.h"
#include "csem.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    int count;
    int meals;
    int strategy;
    int stop;
    int completed;
    int *owners;
    int *waiting;
    int *eaten;
    double *longest_wait;
    pthread_mutex_t *forks;
    pthread_mutex_t mutex;
    csem_t waiter;
    struct timespec start;
    double last_progress;
} PhiloShared;

typedef struct {
    PhiloShared *shared;
    int id;
    unsigned int random_state;
} PhiloWorker;

static double philo_elapsed(const PhiloShared *shared)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (double)(now.tv_sec - shared->start.tv_sec)
         + (double)(now.tv_nsec - shared->start.tv_nsec)
         / 1000000000.0;
}

static void philo_pause(long nanoseconds)
{
    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = nanoseconds
    };

    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
    }
}

static int philo_stopped(PhiloShared *shared)
{
    pthread_mutex_lock(&shared->mutex);
    int stopped = shared->stop;
    pthread_mutex_unlock(&shared->mutex);

    return stopped;
}

static void philo_stop(PhiloShared *shared)
{
    pthread_mutex_lock(&shared->mutex);
    int first_stop = !shared->stop;
    shared->stop = 1;
    pthread_mutex_unlock(&shared->mutex);

    if (first_stop) {
        for (int i = 0; i < shared->count; i++) {
            csem_post(&shared->waiter);
        }
    }
}
static int take_fork(PhiloWorker *worker, int fork_id)
{
    PhiloShared *shared = worker->shared;

    pthread_mutex_lock(&shared->mutex);
    shared->waiting[worker->id] = fork_id;
    pthread_mutex_unlock(&shared->mutex);

    while (!philo_stopped(shared)) {
        int result = pthread_mutex_trylock(&shared->forks[fork_id]);

        if (result == 0) {
            pthread_mutex_lock(&shared->mutex);

            if (shared->stop) {
                shared->waiting[worker->id] = -1;
                pthread_mutex_unlock(&shared->forks[fork_id]);
                pthread_mutex_unlock(&shared->mutex);
                return 0;
            }

            shared->owners[fork_id] = worker->id;
            shared->waiting[worker->id] = -1;

            pthread_mutex_unlock(&shared->mutex);
            return 1;
        }

        if (result != EBUSY) {
            philo_stop(shared);
            break;
        }

        philo_pause(1000000L);
    }

    pthread_mutex_lock(&shared->mutex);
    shared->waiting[worker->id] = -1;
    pthread_mutex_unlock(&shared->mutex);

    return 0;
}

static void release_fork(PhiloWorker *worker, int fork_id)
{
    PhiloShared *shared = worker->shared;

    pthread_mutex_lock(&shared->mutex);

    shared->owners[fork_id] = -1;
    pthread_mutex_unlock(&shared->forks[fork_id]);

    pthread_mutex_unlock(&shared->mutex);
}

static void think(PhiloWorker *worker)
{
    worker->random_state = worker->random_state * 1664525u
                         + 1013904223u;

    long delay = 100000L
               + (long)(worker->random_state % 1000u) * 1000L;

    philo_pause(delay);
}
static void *dine(void *argument)
{
    PhiloWorker *worker = argument;
    PhiloShared *shared = worker->shared;

    int left = worker->id;
    int right = (worker->id + 1) % shared->count;

    for (int meal = 0; meal < shared->meals; meal++) {
        think(worker);

        if (philo_stopped(shared)) {
            return NULL;
        }

        double wait_start = philo_elapsed(shared);
        int has_permission = 0;

        if (shared->strategy == 2) {
            if (csem_wait(&shared->waiter) != 0) {
                philo_stop(shared);
                return NULL;
            }

            has_permission = 1;

            if (philo_stopped(shared)) {
                csem_post(&shared->waiter);
                return NULL;
            }
        }

        int first = left;
        int second = right;

        if (shared->strategy == 1 && first > second) {
            int temporary = first;
            first = second;
            second = temporary;
        }

        if (!take_fork(worker, first)) {
            if (has_permission) {
                csem_post(&shared->waiter);
            }

            return NULL;
        }

        if (shared->strategy == 0) {
            philo_pause(1000000L);
        }

        if (!take_fork(worker, second)) {
            release_fork(worker, first);

            if (has_permission) {
                csem_post(&shared->waiter);
            }

            return NULL;
        }

        double waited = philo_elapsed(shared) - wait_start;

        pthread_mutex_lock(&shared->mutex);

        if (waited > shared->longest_wait[worker->id]) {
            shared->longest_wait[worker->id] = waited;
        }

        pthread_mutex_unlock(&shared->mutex);

        philo_pause(1000000L);

        pthread_mutex_lock(&shared->mutex);

        if (!shared->stop) {
            shared->eaten[worker->id]++;
            shared->last_progress = philo_elapsed(shared);
        }

        pthread_mutex_unlock(&shared->mutex);

        release_fork(worker, second);
        release_fork(worker, first);

        if (has_permission) {
            if (csem_post(&shared->waiter) != 0) {
                philo_stop(shared);
                return NULL;
            }
        }

        if (philo_stopped(shared)) {
            return NULL;
        }
    }

    pthread_mutex_lock(&shared->mutex);
    shared->completed++;
    pthread_mutex_unlock(&shared->mutex);

    return NULL;
}
static int monitor_philosophers(PhiloShared *shared)
{
    for (;;) {
        pthread_mutex_lock(&shared->mutex);

        double now = philo_elapsed(shared);
        int finished = shared->completed == shared->count;
        int stopped = shared->stop;

        int suspected_deadlock =
            shared->strategy == 0 &&
            !finished &&
            !stopped &&
            now - shared->last_progress >= 2.0;

        int timed_out = !finished && !stopped && now >= 20.0;

        if (suspected_deadlock) {
            fprintf(stderr, "DEADLOCK suspected\n");

            for (int i = 0; i < shared->count; i++) {
                if (shared->owners[i] >= 0) {
                    fprintf(stderr, "Fork %d held by P%d\n",
                            i + 1, shared->owners[i] + 1);
                } else {
                    fprintf(stderr, "Fork %d is free\n", i + 1);
                }
            }

            for (int i = 0; i < shared->count; i++) {
                if (shared->waiting[i] >= 0) {
                    fprintf(stderr, "P%d waiting for fork %d\n",
                            i + 1, shared->waiting[i] + 1);
                } else {
                    fprintf(stderr, "P%d not waiting for a fork\n",
                            i + 1);
                }
            }
        }

        pthread_mutex_unlock(&shared->mutex);

        if (stopped) {
            fprintf(stderr, "error: philosopher simulation stopped\n");
            return 1;
        }

        if (finished) {
            return 0;
        }

        if (suspected_deadlock) {
            philo_stop(shared);
            return 2;
        }

        if (timed_out) {
            philo_stop(shared);
            fprintf(stderr, "error: philosopher time limit exceeded\n");
            return 1;
        }

        philo_pause(1000000L);
    }
}
static void free_philo_arrays(PhiloShared *shared)
{
    free(shared->owners);
    free(shared->waiting);
    free(shared->eaten);
    free(shared->longest_wait);
    free(shared->forks);
}

static int prepare_philosophers(PhiloShared *shared)
{
    size_t count = (size_t)shared->count;

    shared->owners = calloc(count, sizeof(int));
    shared->waiting = calloc(count, sizeof(int));
    shared->eaten = calloc(count, sizeof(int));
    shared->longest_wait = calloc(count, sizeof(double));
    shared->forks = calloc(count, sizeof(pthread_mutex_t));

    if (shared->owners == NULL || shared->waiting == NULL ||
        shared->eaten == NULL || shared->longest_wait == NULL ||
        shared->forks == NULL) {
        free_philo_arrays(shared);
        return 1;
    }

    for (int i = 0; i < shared->count; i++) {
        shared->owners[i] = -1;
        shared->waiting[i] = -1;
    }

    if (pthread_mutex_init(&shared->mutex, NULL) != 0) {
        free_philo_arrays(shared);
        return 1;
    }

    if (csem_init(&shared->waiter,
                  (unsigned int)(shared->count - 1)) != 0) {
        pthread_mutex_destroy(&shared->mutex);
        free_philo_arrays(shared);
        return 1;
    }

    int initialized = 0;

    for (int i = 0; i < shared->count; i++) {
        if (pthread_mutex_init(&shared->forks[i], NULL) != 0) {
            break;
        }

        initialized++;
    }

    if (initialized != shared->count ||
        clock_gettime(CLOCK_MONOTONIC, &shared->start) != 0) {
        for (int i = 0; i < initialized; i++) {
            pthread_mutex_destroy(&shared->forks[i]);
        }

        csem_destroy(&shared->waiter);
        pthread_mutex_destroy(&shared->mutex);
        free_philo_arrays(shared);
        return 1;
    }

    return 0;
}

static void destroy_philosophers(PhiloShared *shared)
{
    for (int i = 0; i < shared->count; i++) {
        pthread_mutex_destroy(&shared->forks[i]);
    }

    csem_destroy(&shared->waiter);
    pthread_mutex_destroy(&shared->mutex);
    free_philo_arrays(shared);
}
typedef struct {
    PhiloShared *shared;
    int result;
} PhiloWatchdog;

static void *watchdog_action(void *argument)
{
    PhiloWatchdog *watchdog = argument;

    watchdog->result = monitor_philosophers(watchdog->shared);

    return NULL;
}

int run_philo(int philosophers, int meals,

              const char *strategy, unsigned int seed)
{
    if (philosophers < 2 || philosophers > 62 ||
        meals < 1 || meals > 10000 || strategy == NULL) {
        fprintf(stderr, "error: invalid philosopher options\n");
        return 1;
    }

    int strategy_id;

    if (strcmp(strategy, "naive") == 0) {
        strategy_id = 0;
    } else if (strcmp(strategy, "ordered") == 0) {
        strategy_id = 1;
    } else if (strcmp(strategy, "waiter") == 0) {
        strategy_id = 2;
    } else {
        fprintf(stderr, "error: unknown philosopher strategy\n");
        return 1;
    }

    PhiloShared shared = {
        .count = philosophers,
        .meals = meals,
        .strategy = strategy_id
    };

    if (prepare_philosophers(&shared) != 0) {
        fprintf(stderr, "error: philosopher initialization failed\n");
        return 1;
    }

    pthread_t threads[63];
    PhiloWorker workers[63];
    int created = 0;
    int result = 0;

    for (int i = 0; i < philosophers; i++) {
        workers[i] = (PhiloWorker) {
            .shared = &shared,
            .id = i,
            .random_state = seed + (unsigned int)i + 1u
        };

        if (pthread_create(&threads[i], NULL, dine, &workers[i]) != 0) {
            fprintf(stderr, "error: philosopher thread creation failed\n");
            philo_stop(&shared);
            result = 1;
            break;
        }

        created++;
    }

        if (result == 0) {
        pthread_t watchdog_thread;
        PhiloWatchdog watchdog = {
            .shared = &shared,
            .result = 0
        };

        if (pthread_create(&watchdog_thread, NULL,
                           watchdog_action, &watchdog) != 0) {
            fprintf(stderr, "error: watchdog thread creation failed\n");
            philo_stop(&shared);
            result = 1;
        } else {
            pthread_join(watchdog_thread, NULL);
            result = watchdog.result;
        }
    }

    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }

    if (result == 0) {
        for (int i = 0; i < philosophers; i++) {
            if (shared.eaten[i] != meals) {
                result = 1;
            }
        }

        if (result != 0) {
            fprintf(stderr, "error: philosopher meal verification failed\n");
        } else {
            printf("Strategy: %s\n", strategy);
            printf("Philosopher Meals Longest_wait_seconds\n");

            for (int i = 0; i < philosophers; i++) {
                printf("P%d %d %.6f\n", i + 1, shared.eaten[i],
                       shared.longest_wait[i]);
            }

            printf("VERIFIED: every philosopher completed all meals\n");
        }
    }

    destroy_philosophers(&shared);
    return result;
}