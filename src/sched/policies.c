#include "policies.h"

static size_t pick_fcfs(const Process *processes, size_t count)
{
    size_t selected = count;

    for (size_t i = 0; i < count; i++) {
        if (processes[i].state != READY) {
            continue;
        }

        if (selected == count ||
            processes[i].ready_order < processes[selected].ready_order ||
            (processes[i].ready_order == processes[selected].ready_order &&
             processes[i].pid < processes[selected].pid)) {
            selected = i;
        }
    }

    return selected;
}

const SchedulerPolicy FCFS_POLICY = {
    .name = "fcfs",
    .pick_next = pick_fcfs
};
static size_t pick_sjf(const Process *processes, size_t count)
{
    size_t selected = count;

    for (size_t i = 0; i < count; i++) {
        if (processes[i].state != READY) {
            continue;
        }

        if (selected == count ||
            processes[i].remaining < processes[selected].remaining ||
            (processes[i].remaining == processes[selected].remaining &&
             (processes[i].ready_order < processes[selected].ready_order ||
              (processes[i].ready_order == processes[selected].ready_order &&
               processes[i].pid < processes[selected].pid)))) {
            selected = i;
        }
    }

    return selected;
}

const SchedulerPolicy SJF_POLICY = {
    .name = "sjf",
    .pick_next = pick_sjf
};
static int preempt_srtf(const Process *running, const Process *candidate)
{
    if (candidate->remaining != running->remaining) {
        return candidate->remaining < running->remaining;
    }

    if (candidate->ready_order != running->ready_order) {
        return candidate->ready_order < running->ready_order;
    }

    return candidate->pid < running->pid;
}

const SchedulerPolicy SRTF_POLICY = {
    .name = "srtf",
    .pick_next = pick_sjf,
    .should_preempt = preempt_srtf
};
static size_t pick_priority(const Process *processes, size_t count)
{
    size_t selected = count;

    for (size_t i = 0; i < count; i++) {
        if (processes[i].state != READY) {
            continue;
        }

        if (selected == count ||
            processes[i].priority < processes[selected].priority ||
            (processes[i].priority == processes[selected].priority &&
             (processes[i].ready_order < processes[selected].ready_order ||
              (processes[i].ready_order == processes[selected].ready_order &&
               processes[i].pid < processes[selected].pid)))) {
            selected = i;
        }
    }

    return selected;
}

static int preempt_priority(const Process *running, const Process *candidate)
{
    if (candidate->priority != running->priority) {
        return candidate->priority < running->priority;
    }

    if (candidate->ready_order != running->ready_order) {
        return candidate->ready_order < running->ready_order;
    }

    return candidate->pid < running->pid;
}

const SchedulerPolicy PRIORITY_POLICY = {
    .name = "prio",
    .pick_next = pick_priority,
    .should_preempt = preempt_priority
};
const SchedulerPolicy RR_POLICY = {
    .name = "rr",
    .pick_next = pick_fcfs,
    .uses_quantum = 1
};