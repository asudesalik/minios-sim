#include "variant.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t generator_state;

static void gen_seed(uint32_t seed)
{
    generator_state = seed & 0x7fffffffu;
}

static uint32_t gen_next(uint32_t limit)
{
    generator_state =
        (generator_state * 1103515245u + 12345u) & 0x7fffffffu;

    return (generator_state >> 16) % limit;
}

static int parse_student_number(const char *text,
                                uint32_t *seed, unsigned int *variant)
{
    if (text == NULL || *text == '\0') {
        return 1;
    }

    uint32_t seed_value = 0;
    unsigned int remainder = 0;

    for (const char *position = text; *position != '\0'; position++) {
        if (*position < '0' || *position > '9') {
            return 1;
        }

        unsigned int digit = (unsigned int)(*position - '0');

        remainder = (remainder * 10u + digit) % 36u;
        seed_value = (uint32_t)(
            ((uint64_t)seed_value * 10u + digit) & 0x7fffffffu);
    }

    *seed = seed_value;
    *variant = remainder;

    return 0;
}
static void print_variant_picks(unsigned int variant)
{
    const char *schedulers[] = {"hrrn", "lottery", "mlfq"};
    const char *synchronization[] = {"rw", "barber", "smokers"};
    const char *allocators[] = {"next", "buddy"};
    const char *replacements[] = {"clock", "lfu"};

    printf("v = %u\n", variant);
    printf("scheduler: %s\n", schedulers[variant % 3u]);
    printf("sync: %s\n", synchronization[(variant / 3u) % 3u]);
    printf("allocator: %s\n", allocators[(variant / 9u) % 2u]);
    printf("replacement: %s\n",
           replacements[(variant / 18u) % 2u]);
}

static void print_variant_workload(uint32_t seed)
{
    gen_seed(seed);
    unsigned int arrival = 0;

    for (unsigned int process = 1; process <= 8; process++) {
        arrival += gen_next(4);
        unsigned int priority = gen_next(5);
        unsigned int count = 1u + 2u * gen_next(3);

        printf("P%u %u %u", process, arrival, priority);

        for (unsigned int burst = 0; burst < count; burst++) {
            unsigned int length = 1u + gen_next(8);
            printf(" %u", length);
        }

        printf("\n");
    }
}

static void print_variant_refs(uint32_t seed)
{
    gen_seed(seed);

    for (int i = 0; i < 30; i++) {
        unsigned int page = gen_next(8);

        printf("%s%u", i == 0 ? "" : " ", page);
    }

    printf("\n");
}
int run_variant(const char *student_number, const char *mode)
{
    uint32_t seed;
    unsigned int variant;

    if (parse_student_number(student_number, &seed, &variant) != 0) {
        fprintf(stderr, "error: student number must contain only digits\n");
        return 1;
    }

    if (mode == NULL) {
        print_variant_picks(variant);
    } else if (strcmp(mode, "--workload") == 0) {
        print_variant_workload(seed);
    } else if (strcmp(mode, "--refs") == 0) {
        print_variant_refs(seed);
    } else {
        fprintf(stderr, "error: unknown variant option\n");
        return 1;
    }

    return 0;
}