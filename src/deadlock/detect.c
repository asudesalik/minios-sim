#include "detect.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define DETECT_MAX_PROCESSES 64
#define DETECT_MAX_RESOURCES 64

typedef struct {
    int process_count;
    int resource_count;
    int available[DETECT_MAX_RESOURCES];
    int allocation[DETECT_MAX_PROCESSES][DETECT_MAX_RESOURCES];
    int request[DETECT_MAX_PROCESSES][DETECT_MAX_RESOURCES];
    int terminated[DETECT_MAX_PROCESSES];
} DetectState;

static int detect_token(FILE *file, char *token, size_t capacity)
{
    int character;

    for (;;) {
        character = fgetc(file);

        if (character == EOF) {
            return ferror(file) ? -1 : 0;
        }

        if (isspace((unsigned char)character)) {
            continue;
        }

        if (character == '#') {
            while ((character = fgetc(file)) != '\n' &&
                   character != EOF) {
            }

            continue;
        }

        break;
    }

    size_t length = 0;

    do {
        if (length + 1 >= capacity) {
            return -1;
        }

        token[length++] = (char)character;
        character = fgetc(file);
    } while (character != EOF &&
             !isspace((unsigned char)character));

    if (ferror(file)) {
        return -1;
    }

    token[length] = '\0';
    return 1;
}

static int detect_number(FILE *file, int *value)
{
    char token[64];

    if (detect_token(file, token, sizeof(token)) != 1) {
        return 1;
    }

    char *end;
    errno = 0;
    long number = strtol(token, &end, 10);

    if (errno != 0 || end == token || *end != '\0' ||
        number < 0 || number > INT_MAX) {
        return 1;
    }

    *value = (int)number;
    return 0;
}
static int read_detect_state(FILE *file, DetectState *state)
{
    if (detect_number(file, &state->process_count) != 0 ||
        detect_number(file, &state->resource_count) != 0) {
        return 1;
    }

    if (state->process_count < 1 ||
        state->process_count > DETECT_MAX_PROCESSES ||
        state->resource_count < 1 ||
        state->resource_count > DETECT_MAX_RESOURCES) {
        return 1;
    }

    int totals[DETECT_MAX_RESOURCES];

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        if (detect_number(file, &state->available[resource]) != 0) {
            return 1;
        }

        totals[resource] = state->available[resource];
    }

    for (int process = 0;
         process < state->process_count; process++) {
        for (int resource = 0;
             resource < state->resource_count; resource++) {
            int amount;

            if (detect_number(file, &amount) != 0 ||
                amount > INT_MAX - totals[resource]) {
                return 1;
            }

            state->allocation[process][resource] = amount;
            totals[resource] += amount;
        }
    }

    for (int process = 0;
         process < state->process_count; process++) {
        for (int resource = 0;
             resource < state->resource_count; resource++) {
            if (detect_number(file,
                    &state->request[process][resource]) != 0) {
                return 1;
            }
        }
    }

    char extra[64];

    if (detect_token(file, extra, sizeof(extra)) != 0) {
        return 1;
    }

    return 0;
}
static int find_deadlocked(const DetectState *state, int *deadlocked)
{
    int work[DETECT_MAX_RESOURCES];
    int finished[DETECT_MAX_PROCESSES] = {0};

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        work[resource] = state->available[resource];
    }

    for (int process = 0;
         process < state->process_count; process++) {
        int holds_resources = 0;

        for (int resource = 0;
             resource < state->resource_count; resource++) {
            if (state->allocation[process][resource] > 0) {
                holds_resources = 1;
                break;
            }
        }

        finished[process] =
            state->terminated[process] || !holds_resources;
    }

    for (;;) {
        int selected = -1;

        for (int process = 0;
             process < state->process_count; process++) {
            if (finished[process]) {
                continue;
            }

            int can_finish = 1;

            for (int resource = 0;
                 resource < state->resource_count; resource++) {
                if (state->request[process][resource] > work[resource]) {
                    can_finish = 0;
                    break;
                }
            }

            if (can_finish) {
                selected = process;
                break;
            }
        }

        if (selected == -1) {
            break;
        }

        for (int resource = 0;
             resource < state->resource_count; resource++) {
            work[resource] += state->allocation[selected][resource];
        }

        finished[selected] = 1;
    }

    int count = 0;

    for (int process = 0;
         process < state->process_count; process++) {
        deadlocked[process] = !finished[process];

        if (deadlocked[process]) {
            count++;
        }
    }

    return count;
}
static int select_victim(const DetectState *state,
                         const int *deadlocked)
{
    int selected = -1;
    unsigned long long smallest = 0;

    for (int process = 0;
         process < state->process_count; process++) {
        if (!deadlocked[process]) {
            continue;
        }

        unsigned long long held = 0;

        for (int resource = 0;
             resource < state->resource_count; resource++) {
            held += (unsigned int)state->allocation[process][resource];
        }

        if (selected == -1 || held < smallest ||
            (held == smallest && process > selected)) {
            selected = process;
            smallest = held;
        }
    }

    return selected;
}

static void recover_process(DetectState *state, int process)
{
    printf("TERMINATE T%d; released:", process);

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        int amount = state->allocation[process][resource];

        printf(" %d", amount);

        state->available[resource] += amount;
        state->allocation[process][resource] = 0;
        state->request[process][resource] = 0;
    }

    state->terminated[process] = 1;

    printf("\nAvailable:");

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        printf(" %d", state->available[resource]);
    }

    printf("\n");
}

static void print_deadlocked(const DetectState *state,
                             const int *deadlocked)
{
    printf("DEADLOCKED:");

    for (int process = 0;
         process < state->process_count; process++) {
        if (deadlocked[process]) {
            printf(" T%d", process);
        }
    }

    printf("\n");
}
int run_detect(const char *path)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        fprintf(stderr, "error: cannot open deadlock input\n");
        return 1;
    }

    DetectState *state = calloc(1, sizeof(*state));

    if (state == NULL) {
        fclose(file);
        fprintf(stderr, "error: deadlock memory allocation failed\n");
        return 1;
    }

    int invalid = read_detect_state(file, state);

    if (fclose(file) != 0) {
        invalid = 1;
    }

    if (invalid) {
        free(state);
        fprintf(stderr, "error: invalid deadlock input\n");
        return 1;
    }

    int deadlocked[DETECT_MAX_PROCESSES];
    int recovery_steps = 0;

    for (;;) {
        int count = find_deadlocked(state, deadlocked);

        if (count == 0) {
            printf("NO DEADLOCK\n");
            break;
        }

        print_deadlocked(state, deadlocked);

        int victim = select_victim(state, deadlocked);

        if (victim < 0 ||
            recovery_steps >= state->process_count) {
            free(state);
            fprintf(stderr, "error: deadlock recovery failed\n");
            return 1;
        }

        recover_process(state, victim);
        recovery_steps++;
    }

    printf("Recovery steps: %d\n", recovery_steps);

    free(state);
    return 0;
}