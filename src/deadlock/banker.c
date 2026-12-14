#include "banker.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BANK_MAX_PROCESSES 64
#define BANK_MAX_RESOURCES 64

typedef struct {
    int process_count;
    int resource_count;
    int total[BANK_MAX_RESOURCES];
    int available[BANK_MAX_RESOURCES];
    int maximum[BANK_MAX_PROCESSES][BANK_MAX_RESOURCES];
    int allocation[BANK_MAX_PROCESSES][BANK_MAX_RESOURCES];
    int need[BANK_MAX_PROCESSES][BANK_MAX_RESOURCES];
} BankState;

static int read_token(FILE *file, char *token, size_t capacity)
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

static int read_number(FILE *file, int *value)
{
    char token[64];

    if (read_token(file, token, sizeof(token)) != 1) {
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
static int read_bank_state(FILE *file, BankState *state)
{
    if (read_number(file, &state->process_count) != 0 ||
        read_number(file, &state->resource_count) != 0) {
        return 1;
    }

    if (state->process_count < 1 ||
        state->process_count > BANK_MAX_PROCESSES ||
        state->resource_count < 1 ||
        state->resource_count > BANK_MAX_RESOURCES) {
        return 1;
    }

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        if (read_number(file, &state->total[resource]) != 0) {
            return 1;
        }

        state->available[resource] = state->total[resource];
    }

    for (int process = 0;
         process < state->process_count; process++) {
        for (int resource = 0;
             resource < state->resource_count; resource++) {
            if (read_number(file,
                    &state->maximum[process][resource]) != 0) {
                return 1;
            }

            if (state->maximum[process][resource] >
                state->total[resource]) {
                return 1;
            }
        }
    }

    for (int process = 0;
         process < state->process_count; process++) {
        for (int resource = 0;
             resource < state->resource_count; resource++) {
            int amount;

            if (read_number(file, &amount) != 0) {
                return 1;
            }

            if (amount > state->maximum[process][resource] ||
                amount > state->available[resource]) {
                return 1;
            }

            state->allocation[process][resource] = amount;
            state->available[resource] -= amount;
            state->need[process][resource] =
                state->maximum[process][resource] - amount;
        }
    }

    return 0;
}
static int find_safe_sequence(const BankState *state, int *sequence)
{
    int work[BANK_MAX_RESOURCES];
    int finished[BANK_MAX_PROCESSES] = {0};
    int completed = 0;

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        work[resource] = state->available[resource];
    }

    while (completed < state->process_count) {
        int selected = -1;

        for (int process = 0;
             process < state->process_count; process++) {
            if (finished[process]) {
                continue;
            }

            int can_finish = 1;

            for (int resource = 0;
                 resource < state->resource_count; resource++) {
                if (state->need[process][resource] > work[resource]) {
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
            return 0;
        }

        for (int resource = 0;
             resource < state->resource_count; resource++) {
            work[resource] += state->allocation[selected][resource];
        }

        finished[selected] = 1;
        sequence[completed++] = selected;
    }

    return 1;
}
static void print_bank_vector(const char *name,
                              const int *values, int count)
{
    printf("%s:", name);

    for (int i = 0; i < count; i++) {
        printf(" %d", values[i]);
    }

    printf("\n");
}

static void print_bank_matrix(
    const char *name,
    const int values[BANK_MAX_PROCESSES][BANK_MAX_RESOURCES],
    int processes, int resources)
{
    printf("%s:\n", name);

    for (int process = 0; process < processes; process++) {
        printf("T%d:", process);

        for (int resource = 0; resource < resources; resource++) {
            printf(" %d", values[process][resource]);
        }

        printf("\n");
    }
}

static void print_bank_state(const BankState *state)
{
    print_bank_vector("Total", state->total,
                      state->resource_count);

    print_bank_vector("Available", state->available,
                      state->resource_count);

    print_bank_matrix("Max", state->maximum,
                      state->process_count, state->resource_count);

    print_bank_matrix("Allocation", state->allocation,
                      state->process_count, state->resource_count);

    print_bank_matrix("Need", state->need,
                      state->process_count, state->resource_count);
}

static void print_bank_safety(const BankState *state)
{
    int sequence[BANK_MAX_PROCESSES];

    if (!find_safe_sequence(state, sequence)) {
        printf("UNSAFE\n");
        return;
    }

    printf("SAFE sequence:");

    for (int i = 0; i < state->process_count; i++) {
        printf(" T%d", sequence[i]);
    }

    printf("\n");
}
static void evaluate_request(BankState *state, int process,
                             const int *request)
{
    printf("REQ T%d", process);

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        printf(" %d", request[resource]);
    }

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        if (request[resource] > state->need[process][resource]) {
            printf(": DENIED: exceeds need\n");
            return;
        }
    }

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        if (request[resource] > state->available[resource]) {
            printf(": WAIT: resources not available\n");
            return;
        }
    }

    BankState trial = *state;

    for (int resource = 0;
         resource < state->resource_count; resource++) {
        trial.available[resource] -= request[resource];
        trial.allocation[process][resource] += request[resource];
        trial.need[process][resource] -= request[resource];
    }

    int sequence[BANK_MAX_PROCESSES];

    if (!find_safe_sequence(&trial, sequence)) {
        printf(": DENIED: unsafe state\n");
        return;
    }

    *state = trial;

    printf(": GRANTED\n");
    print_bank_vector("Available", state->available,
                      state->resource_count);
    print_bank_safety(state);
}
#define BANK_MAX_REQUESTS 1024

typedef struct {
    int process;
    int amounts[BANK_MAX_RESOURCES];
} BankRequest;

static int read_bank_requests(FILE *file, const BankState *state,
                              BankRequest *requests, int *count)
{
    char token[64];
    *count = 0;

    for (;;) {
        int result = read_token(file, token, sizeof(token));

        if (result == 0) {
            return 0;
        }

        if (result != 1 || strcmp(token, "REQ") != 0 ||
            *count >= BANK_MAX_REQUESTS) {
            return 1;
        }

        if (read_token(file, token, sizeof(token)) != 1 ||
            token[0] != 'T' ||
            !isdigit((unsigned char)token[1])) {
            return 1;
        }

        char *end;
        errno = 0;
        long process = strtol(token + 1, &end, 10);

        if (errno != 0 || *end != '\0' ||
            process < 0 || process >= state->process_count) {
            return 1;
        }

        requests[*count].process = (int)process;

        for (int resource = 0;
             resource < state->resource_count; resource++) {
            if (read_number(file,
                    &requests[*count].amounts[resource]) != 0) {
                return 1;
            }
        }

        (*count)++;
    }
}
int run_banker(const char *path)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        fprintf(stderr, "error: cannot open banker input\n");
        return 1;
    }

    BankState *state = calloc(1, sizeof(*state));
    BankRequest *requests =
        calloc(BANK_MAX_REQUESTS, sizeof(*requests));

    if (state == NULL || requests == NULL) {
        fclose(file);
        free(state);
        free(requests);
        fprintf(stderr, "error: banker memory allocation failed\n");
        return 1;
    }

    int request_count = 0;
    int invalid = read_bank_state(file, state);

    if (!invalid) {
        invalid = read_bank_requests(file, state, requests,
                                     &request_count);
    }

    if (fclose(file) != 0) {
        invalid = 1;
    }

    if (invalid) {
        free(state);
        free(requests);
        fprintf(stderr, "error: invalid banker input\n");
        return 1;
    }

    print_bank_state(state);
    print_bank_safety(state);

    for (int i = 0; i < request_count; i++) {
        evaluate_request(state, requests[i].process,
                         requests[i].amounts);
    }

    free(requests);
    free(state);

    return 0;
}