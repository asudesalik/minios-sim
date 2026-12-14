#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sched/input.h"
#include "sched/policies.h"
#include "sync/race.h"
#include "sync/pc.h"
#include "sync/philo.h"
#include "sync/rw.h"
#include "deadlock/banker.h"
#include "deadlock/detect.h"
#include "variant.h"
#include "sync/smokers.h"

int main(int argc, char *argv[])
{
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        (strcmp(argv[2], "rw") == 0 ||
         strcmp(argv[2], "barber") == 0)) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        strcmp(argv[2], "smokers") == 0) {
        int rounds = 0;
        unsigned int seed = 1;
        int seed_given = 0;

        for (int i = 3; i < argc; i++) {
            int is_rounds = strcmp(argv[i], "-n") == 0;
            int is_seed = strcmp(argv[i], "--seed") == 0;

            if (!is_rounds && !is_seed) {
                fprintf(stderr, "error: unknown smokers option\n");
                return 1;
            }

            if (i + 1 >= argc ||
                (is_rounds && rounds != 0) ||
                (is_seed && seed_given)) {
                fprintf(stderr, "error: missing or repeated smokers option\n");
                return 1;
            }

            char *end;
            const char *text = argv[++i];
            errno = 0;
            unsigned long value = strtoul(text, &end, 10);

            if (errno != 0 || end == text || *end != '\0' ||
                text[0] == '-' ||
                (is_seed && value > UINT_MAX) ||
                (is_rounds && (value == 0 || value > 10000))) {
                fprintf(stderr, "error: invalid smokers option value\n");
                return 1;
            }

            if (is_seed) {
                seed = (unsigned int)value;
                seed_given = 1;
            } else {
                rounds = (int)value;
            }
        }

        return run_smokers(rounds, seed);
    }
        if (argc >= 2 && strcmp(argv[1], "variant") == 0) {
        if (argc != 3 && argc != 4) {
            fprintf(stderr,
                    "error: usage: ./minios variant N [--workload|--refs]\n");
            return 1;
        }

        return run_variant(argv[2], argc == 4 ? argv[3] : NULL);
    }
                if (argc >= 2 && strcmp(argv[1], "deadlock") == 0) {
                    if (argc == 4 && strcmp(argv[2], "bank") == 0) {
                        return run_banker(argv[3]);
        }

        if (argc == 4 && strcmp(argv[2], "detect") == 0) {
            return run_detect(argv[3]);
        }

        fprintf(stderr,
                "error: usage: ./minios deadlock bank|detect FILE\n");
        return 1;
    }
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        strcmp(argv[2], "rw") == 0) {
        int readers = 0;
        int writers = 0;
        int operations = 0;
        unsigned int seed = 1;
        int seed_given = 0;

        for (int i = 3; i < argc; i++) {
            int *target = NULL;
            int is_seed = strcmp(argv[i], "--seed") == 0;

            if (strcmp(argv[i], "-r") == 0) {
                target = &readers;
            } else if (strcmp(argv[i], "-w") == 0) {
                target = &writers;
            } else if (strcmp(argv[i], "-n") == 0) {
                target = &operations;
            } else if (!is_seed) {
                fprintf(stderr, "error: unknown reader-writer option\n");
                return 1;
            }

            if (i + 1 >= argc ||
                (is_seed && seed_given) ||
                (target != NULL && *target != 0)) {
                fprintf(stderr, "error: missing or repeated reader-writer option\n");
                return 1;
            }

            char *end;
            const char *text = argv[++i];
            errno = 0;
            unsigned long value = strtoul(text, &end, 10);

            if (errno != 0 || end == text || *end != '\0' ||
                text[0] == '-' ||
                (is_seed && value > UINT_MAX) ||
                (!is_seed && (value == 0 || value > INT_MAX))) {
                fprintf(stderr, "error: invalid reader-writer option value\n");
                return 1;
            }

            if (is_seed) {
                seed = (unsigned int)value;
                seed_given = 1;
            } else {
                *target = (int)value;
            }
        }

        return run_rw(readers, writers, operations, seed);
    }
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        strcmp(argv[2], "philo") == 0) {
        int philosophers = 0;
        int meals = 0;
        const char *strategy = NULL;
        unsigned int seed = 1;
        int seed_given = 0;

        for (int i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--strategy") == 0) {
                if (strategy != NULL || i + 1 >= argc) {
                    fprintf(stderr, "error: missing or repeated strategy\n");
                    return 1;
                }

                strategy = argv[++i];
                continue;
            }

            int *target = NULL;
            int is_seed = strcmp(argv[i], "--seed") == 0;

            if (strcmp(argv[i], "-n") == 0) {
                target = &philosophers;
            } else if (strcmp(argv[i], "-m") == 0) {
                target = &meals;
            } else if (!is_seed) {
                fprintf(stderr, "error: unknown philosopher option\n");
                return 1;
            }

            if (i + 1 >= argc ||
                (is_seed && seed_given) ||
                (target != NULL && *target != 0)) {
                fprintf(stderr, "error: missing or repeated philosopher option\n");
                return 1;
            }

            char *end;
            const char *text = argv[++i];
            errno = 0;
            unsigned long value = strtoul(text, &end, 10);

            if (errno != 0 || end == text || *end != '\0' ||
                text[0] == '-' ||
                (is_seed && value > UINT_MAX) ||
                (!is_seed && (value == 0 || value > INT_MAX))) {
                fprintf(stderr, "error: invalid philosopher option value\n");
                return 1;
            }

            if (is_seed) {
                seed = (unsigned int)value;
                seed_given = 1;
            } else {
                *target = (int)value;
            }
        }

        return run_philo(philosophers, meals, strategy, seed);
    }
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        strcmp(argv[2], "pc") == 0) {
        int producers = 0;
        int consumers = 0;
        int capacity = 0;
        int items = 0;
        unsigned int seed = 1;
        int seed_given = 0;

        for (int i = 3; i < argc; i++) {
            int *target = NULL;
            int is_seed = strcmp(argv[i], "--seed") == 0;

            if (strcmp(argv[i], "-p") == 0) {
                target = &producers;
            } else if (strcmp(argv[i], "-c") == 0) {
                target = &consumers;
            } else if (strcmp(argv[i], "-b") == 0) {
                target = &capacity;
            } else if (strcmp(argv[i], "-n") == 0) {
                target = &items;
            } else if (!is_seed) {
                fprintf(stderr, "error: unknown pc option\n");
                return 1;
            }

            if (i + 1 >= argc ||
                (is_seed && seed_given) ||
                (target != NULL && *target != 0)) {
                fprintf(stderr, "error: missing or repeated pc option\n");
                return 1;
            }

            char *end;
            const char *text = argv[++i];
            errno = 0;
            unsigned long value = strtoul(text, &end, 10);

            if (errno != 0 || end == text || *end != '\0' ||
                text[0] == '-' ||
                (is_seed && value > UINT_MAX) ||
                (!is_seed && (value == 0 || value > INT_MAX))) {
                fprintf(stderr, "error: invalid pc option value\n");
                return 1;
            }

            if (is_seed) {
                seed = (unsigned int)value;
                seed_given = 1;
            } else {
                *target = (int)value;
            }
        }

        return run_pc(producers, consumers, capacity, items, seed);
    }
        if (argc >= 3 && strcmp(argv[1], "sync") == 0 &&
        strcmp(argv[2], "race") == 0) {
        int thread_count = 0;
        long increments = 0;
        int unsafe = 0;

        for (int i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--unsafe") == 0 && !unsafe) {
                unsafe = 1;
            } else if ((strcmp(argv[i], "-t") == 0 ||
                        strcmp(argv[i], "-n") == 0) &&
                       i + 1 < argc) {
                int is_threads = strcmp(argv[i], "-t") == 0;
                char *end;
                errno = 0;
                long value = strtol(argv[++i], &end, 10);

                if (errno != 0 || end == argv[i] || *end != '\0' ||
                    value < 1 ||
                    (is_threads && (value > 63 || thread_count != 0)) ||
                    (!is_threads && increments != 0)) {
                    fprintf(stderr, "error: invalid race option value\n");
                    return 1;
                }

                if (is_threads) {
                    thread_count = (int)value;
                } else {
                    increments = value;
                }
            } else {
                fprintf(stderr, "error: invalid race option\n");
                return 1;
            }
        }

        return run_race(thread_count, increments, unsafe);
    }
    if (argc < 4 || strcmp(argv[1], "sched") != 0) {
        fprintf(stderr, "error: usage: ./minios sched -a ALGORITHM [--aging N] FILE\n");
        return 1;
    }

    SchedulerOptions options = {
        .quantum = 4,
        .switch_cost = 0,
        .aging = 0,
        .trace = 0,
        .csv = 0
    };

    const SchedulerPolicy *policy = NULL;

    for (int i = 2; i < argc - 1; i++) {
        if (strcmp(argv[i], "-a") == 0 && i + 1 < argc - 1) {
            if (policy != NULL) {
                fprintf(stderr, "error: repeated algorithm option\n");
                return 1;
            }

            i++;

            if (strcmp(argv[i], "fcfs") == 0) {
                policy = &FCFS_POLICY;
            } else if (strcmp(argv[i], "sjf") == 0) {
                policy = &SJF_POLICY;
            } else if (strcmp(argv[i], "srtf") == 0) {
                policy = &SRTF_POLICY;
            } else if (strcmp(argv[i], "prio") == 0) {
            policy = &PRIORITY_POLICY;
            } else if (strcmp(argv[i], "rr") == 0) {
            policy = &RR_POLICY;
            } else {
                fprintf(stderr, "error: unknown scheduling algorithm\n");
                return 1;
            }
            } else if (strcmp(argv[i], "--compare") == 0) {
    options.compare = 1;
            } else if (strcmp(argv[i], "--csv") == 0) {
                options.csv = 1;
            } else if (strcmp(argv[i], "--trace") == 0) {
                    options.trace = 1;
                    } else if (strcmp(argv[i], "-c") == 0 &&
           i + 1 < argc - 1) {
    char *end;
    i++;
    errno = 0;
    long value = strtol(argv[i], &end, 10);

    if (errno != 0 || end == argv[i] || *end != '\0' ||
        value < 0 || value > INT_MAX) {
        fprintf(stderr, "error: invalid context switch cost\n");
        return 1;
    }

    options.switch_cost = (int)value;
            } else if (strcmp(argv[i], "-q") == 0 &&
           i + 1 < argc - 1) {
    char *end;
    i++;
    errno = 0;
    long value = strtol(argv[i], &end, 10);

    if (errno != 0 || end == argv[i] || *end != '\0' ||
        value <= 0 || value > INT_MAX) {
        fprintf(stderr, "error: invalid quantum\n");
        return 1;
    }

    options.quantum = (int)value;

        } else if (strcmp(argv[i], "--aging") == 0 &&
                   i + 1 < argc - 1) {
            char *end;
            i++;
            errno = 0;
            long value = strtol(argv[i], &end, 10);

            if (errno != 0 || end == argv[i] || *end != '\0' ||
                value <= 0 || value > INT_MAX || options.aging != 0) {
                fprintf(stderr, "error: invalid aging interval\n");
                return 1;
            }

            options.aging = (int)value;
        } else {
            fprintf(stderr, "error: invalid scheduling option\n");
            return 1;
        }
    }

    if ((!options.compare && policy == NULL) ||
    (options.compare &&
     (policy != NULL || options.csv || options.trace || options.aging > 0)) ||
    (options.aging > 0 && policy != &PRIORITY_POLICY)) {
        fprintf(stderr, "error: select an algorithm; aging requires prio\n");
        return 1;
    }
    if (options.compare) {
    const SchedulerPolicy *policies[] = {
        &FCFS_POLICY,
        &SJF_POLICY,
        &SRTF_POLICY,
        &PRIORITY_POLICY,
        &RR_POLICY
    };

    printf("Algorithm Turnaround Waiting Response CPU%% Throughput Switches\n");

    for (size_t i = 0; i < 5; i++) {
        Process *items = NULL;
        size_t item_count = 0;

        if (read_process_file(argv[argc - 1], &items, &item_count) != 0) {
            return 1;
        }

        int status = run_scheduler(items, item_count, policies[i], &options);
        free_processes(items, item_count);

        if (status != 0) {
            return status;
        }
    }

    return 0;
}
    Process *processes = NULL;
    size_t count = 0;

    if (read_process_file(argv[argc - 1], &processes, &count) != 0) {
        return 1;
    }

    int result = run_scheduler(processes, count, policy, &options);

    free_processes(processes, count);
    return result;
}