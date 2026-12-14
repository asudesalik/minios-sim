#define _POSIX_C_SOURCE 200809L

#include "smokers.h"
#include "csem.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>

typedef struct {
    int rounds;
    int current_round;
    int table_first;
    int table_second;
    int selected;
    int consumed;
    int counts[3];
    int finished;
    int failed;
    pthread_mutex_t mutex;
    csem_t ready[3];
    csem_t agent_ready;
    struct timespec start;
} SmokersShared;

typedef struct {
    SmokersShared *shared;
    int id;
    unsigned int random_state;
} SmokerWorker;

static const char *ingredient_name(int ingredient)
{
    const char *names[] = {"tobacco", "paper", "matches"};

    return names[ingredient];
}

static double smokers_elapsed(const SmokersShared *shared)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (double)(now.tv_sec - shared->start.tv_sec)
         + (double)(now.tv_nsec - shared->start.tv_nsec)
         / 1000000000.0;
}

static unsigned int smokers_random(unsigned int *state,
                                    unsigned int limit)
{
    *state = *state * 1664525u + 1013904223u;

    return (*state >> 16) % limit;
}

static void smokers_pause(unsigned int *state)
{
    struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = 100000L
                  + (long)smokers_random(state, 1000u) * 1000L
    };

    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
    }
}
static void stop_smokers(SmokersShared *shared)
{
    pthread_mutex_lock(&shared->mutex);
    shared->failed = 1;
    shared->finished = 1;
    pthread_mutex_unlock(&shared->mutex);

    for (int i = 0; i < 3; i++) {
        csem_post(&shared->ready[i]);
    }

    csem_post(&shared->agent_ready);
}

static void *smoker_action(void *argument)
{
    SmokerWorker *worker = argument;
    SmokersShared *shared = worker->shared;

    for (;;) {
        if (csem_wait(&shared->ready[worker->id]) != 0) {
            stop_smokers(shared);
            return NULL;
        }

        pthread_mutex_lock(&shared->mutex);

        if (shared->finished || shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        assert(shared->selected == worker->id);
        assert(shared->table_first >= 0 && shared->table_first < 3);
        assert(shared->table_second >= 0 && shared->table_second < 3);
        assert(shared->table_first != shared->table_second);
        assert(shared->table_first != worker->id);
        assert(shared->table_second != worker->id);
        assert(shared->current_round == shared->consumed + 1);

        int round = shared->current_round;

        printf("[%.4f] S%d start round %d (owns=%s)\n",
               smokers_elapsed(shared), worker->id + 1,
               round, ingredient_name(worker->id));

        pthread_mutex_unlock(&shared->mutex);

        smokers_pause(&worker->random_state);

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        assert(shared->selected == worker->id);
        assert(shared->current_round == round);

        shared->consumed++;
        shared->counts[worker->id]++;
        shared->table_first = -1;
        shared->table_second = -1;
        shared->selected = -1;

        assert(shared->consumed <= shared->rounds);

        printf("[%.4f] S%d finished round %d\n",
               smokers_elapsed(shared), worker->id + 1, round);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_post(&shared->agent_ready) != 0) {
            stop_smokers(shared);
            return NULL;
        }
    }
}
static void *agent_action(void *argument)
{
    SmokerWorker *worker = argument;
    SmokersShared *shared = worker->shared;

    for (int round = 1; round <= shared->rounds; round++) {
        if (csem_wait(&shared->agent_ready) != 0) {
            stop_smokers(shared);
            return NULL;
        }

        smokers_pause(&worker->random_state);

        pthread_mutex_lock(&shared->mutex);

        if (shared->failed) {
            pthread_mutex_unlock(&shared->mutex);
            return NULL;
        }

        assert(shared->table_first == -1);
        assert(shared->table_second == -1);
        assert(shared->selected == -1);
        assert(shared->consumed == round - 1);

        int first = (int)smokers_random(&worker->random_state, 3u);
        int second =
            (first + 1 + (int)smokers_random(
                &worker->random_state, 2u)) % 3;
        int selected = 3 - first - second;

        assert(first != second);
        assert(selected >= 0 && selected < 3);
        assert(selected != first && selected != second);

        shared->current_round = round;
        shared->table_first = first;
        shared->table_second = second;
        shared->selected = selected;

        printf("[%.4f] Agent round %d puts %s + %s; selects S%d\n",
               smokers_elapsed(shared), round,
               ingredient_name(first), ingredient_name(second),
               selected + 1);

        pthread_mutex_unlock(&shared->mutex);

        if (csem_post(&shared->ready[selected]) != 0) {
            stop_smokers(shared);
            return NULL;
        }
    }

    if (csem_wait(&shared->agent_ready) != 0) {
        stop_smokers(shared);
        return NULL;
    }

    pthread_mutex_lock(&shared->mutex);

    if (shared->failed) {
        pthread_mutex_unlock(&shared->mutex);
        return NULL;
    }

    assert(shared->consumed == shared->rounds);
    assert(shared->selected == -1);

    shared->finished = 1;

    pthread_mutex_unlock(&shared->mutex);

    for (int i = 0; i < 3; i++) {
        if (csem_post(&shared->ready[i]) != 0) {
            stop_smokers(shared);
            return NULL;
        }
    }

    return NULL;
}static int prepare_smokers(SmokersShared *shared)
{
    if (pthread_mutex_init(&shared->mutex, NULL) != 0) {
        return 1;
    }

    if (csem_init(&shared->agent_ready, 1) != 0) {
        pthread_mutex_destroy(&shared->mutex);
        return 1;
    }

    int initialized = 0;

    for (int i = 0; i < 3; i++) {
        if (csem_init(&shared->ready[i], 0) != 0) {
            break;
        }

        initialized++;
    }

    if (initialized != 3 ||
        clock_gettime(CLOCK_MONOTONIC, &shared->start) != 0) {
        for (int i = 0; i < initialized; i++) {
            csem_destroy(&shared->ready[i]);
        }

        csem_destroy(&shared->agent_ready);
        pthread_mutex_destroy(&shared->mutex);
        return 1;
    }

    return 0;
}

static int monitor_smokers(SmokersShared *shared)
{
    for (;;) {
        pthread_mutex_lock(&shared->mutex);

        int failed = shared->failed;
        int finished = shared->finished;
        int timed_out = smokers_elapsed(shared) >= 20.0;

        pthread_mutex_unlock(&shared->mutex);

        if (failed || (!finished && timed_out)) {
            stop_smokers(shared);
            fprintf(stderr, "error: smokers simulation failed or timed out\n");
            return 1;
        }

        if (finished) {
            return 0;
        }

        struct timespec delay = {
            .tv_sec = 0,
            .tv_nsec = 1000000L
        };

        while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
        }
    }
}

static void destroy_smokers(SmokersShared *shared)
{
    for (int i = 0; i < 3; i++) {
        csem_destroy(&shared->ready[i]);
    }

    csem_destroy(&shared->agent_ready);
    pthread_mutex_destroy(&shared->mutex);
}
int run_smokers(int rounds, unsigned int seed)
{
    if (rounds < 1 || rounds > 10000) {
        fprintf(stderr, "error: smokers rounds must be 1..10000\n");
        return 1;
    }

    SmokersShared shared = {
        .rounds = rounds,
        .table_first = -1,
        .table_second = -1,
        .selected = -1
    };

    if (prepare_smokers(&shared) != 0) {
        fprintf(stderr, "error: smokers initialization failed\n");
        return 1;
    }

    pthread_t threads[4];
    SmokerWorker workers[4];
    int created = 0;
    int result = 0;

    for (int i = 0; i < 4; i++) {
        workers[i] = (SmokerWorker) {
            .shared = &shared,
            .id = i,
            .random_state = seed + (unsigned int)i + 1u
        };

        void *(*action)(void *) =
            i == 3 ? agent_action : smoker_action;

        if (pthread_create(&threads[i], NULL, action,
                           &workers[i]) != 0) {
            fprintf(stderr, "error: smokers thread creation failed\n");
            stop_smokers(&shared);
            result = 1;
            break;
        }

        created++;
    }

    if (result == 0) {
        result = monitor_smokers(&shared);
    }

    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }

    if (result == 0) {
        int total = shared.counts[0]
                  + shared.counts[1]
                  + shared.counts[2];

        int verified =
            !shared.failed &&
            shared.finished &&
            shared.current_round == rounds &&
            shared.consumed == rounds &&
            total == rounds &&
            shared.table_first == -1 &&
            shared.table_second == -1 &&
            shared.selected == -1;

        if (!verified) {
            fprintf(stderr, "error: smokers verification failed\n");
            result = 1;
        } else {
            printf("Rounds: %d\n", rounds);
            printf("Completed: %d\n", shared.consumed);

            for (int i = 0; i < 3; i++) {
                printf("S%d owns %s: %d\n",
                       i + 1, ingredient_name(i), shared.counts[i]);
            }

            printf("VERIFIED: correct smoker completed every round\n");
        }
    }

    destroy_smokers(&shared);
    return result;
}