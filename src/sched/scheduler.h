#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "process.h"

typedef struct {
    const char *name;
    size_t (*pick_next)(const Process *processes, size_t count);
    int (*should_preempt)(const Process *running, const Process *candidate);
    int uses_quantum;
} SchedulerPolicy;
typedef struct {
    int quantum;
    int switch_cost;
    int aging;
    int trace;
    int csv;
    int compare;
} SchedulerOptions;
int run_scheduler(Process *processes, size_t count,
                  const SchedulerPolicy *policy,
                  const SchedulerOptions *options);

#endif