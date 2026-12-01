#include <stdio.h>
#include "scheduler.h"

static void change_state(Process *process, ProcessState next,
                         int time, const SchedulerOptions *options)
{
    const char *names[] = {
        "NEW", "READY", "RUNNING", "WAITING", "TERMINATED"
    };

    if (options->trace && process->state != next) {
        fprintf(stderr, "t=%d P%d %s -> %s\n",
                time, process->pid,
                names[process->state], names[next]);
    }

    process->state = next;
}

static void admit_ready(Process *processes, size_t count,
                        int time, size_t *next_order,
                        const SchedulerOptions *options)
{
    while (1) {
        size_t selected = count;

        for (size_t i = 0; i < count; i++) {
            int arrived = processes[i].state == NEW &&
                          processes[i].arrival == time;

            int io_finished = processes[i].state == WAITING &&
                              processes[i].io_complete == time;

            if (!arrived && !io_finished) {
                continue;
            }

            if (selected == count ||
                processes[i].pid < processes[selected].pid) {
                selected = i;
            }
        }

        if (selected == count) {
            break;
        }

        change_state(&processes[selected], READY, time, options);
        processes[selected].ready_order = (*next_order)++;
    }
}
static int finish_cpu_burst(Process *process, int time,
                            const SchedulerOptions *options)
{
    if (process->current_burst + 1 == process->burst_count) {
        change_state(process, TERMINATED, time, options);
        process->completion = time;
        return 1;
    }

    change_state(process, WAITING, time, options);
    process->io_complete =
        time + process->bursts[process->current_burst + 1];

    process->current_burst += 2;
    process->remaining = process->bursts[process->current_burst];

    return 0;
}
int run_scheduler(Process *processes, size_t count,
                  const SchedulerPolicy *policy,
                  const SchedulerOptions *options)
{
    int time = 0;
    int quantum_used = 0;
    int switch_remaining = 0;
    size_t pending_process = count;
    size_t segment_process = count;
    int segment_start = 0;
    int segment_active = 0;
    int busy_ticks = 0;
    size_t last_process = count;
    int context_switches = 0;
    size_t completed = 0;
    size_t running = count;
    size_t next_order = 0;

    while (completed < count) {
        admit_ready(processes, count, time, &next_order, options);

        if (running != count && processes[running].remaining == 0) {
            completed += finish_cpu_burst(&processes[running], time, options);
            running = count;
        }

        if (completed == count) {
            break;
        }
        if (running != count &&
    policy->uses_quantum &&
    quantum_used >= options->quantum) {
    change_state(&processes[running], READY, time, options);
    processes[running].ready_order = next_order++;
    running = count;
}
        if (running != count && policy->should_preempt != NULL) {
    size_t candidate = policy->pick_next(processes, count);

    if (candidate != count &&
        policy->should_preempt(&processes[running],
                               &processes[candidate])) {
        change_state(&processes[running], READY, time, options);
        processes[running].ready_order = next_order++;
        running = count;
    }
}
                if (running == count) {
            if (pending_process == count) {
                pending_process = policy->pick_next(processes, count);

                if (pending_process != count &&
                    last_process != count &&
                    last_process != pending_process) {
                    context_switches++;
                    switch_remaining = options->switch_cost;
                }
            }

            if (pending_process != count && switch_remaining == 0) {
                running = pending_process;
                pending_process = count;
                last_process = running;

                change_state(&processes[running], RUNNING, time, options);
                quantum_used = 0;

                if (!processes[running].has_started) {
                    processes[running].first_dispatch = time;
                    processes[running].has_started = 1;
                }
            }
        }

        if (!options->csv && !options->compare && !segment_active) {
    printf("Gantt: | ");
    segment_process = running;
    segment_start = time;
    segment_active = 1;
} else if (!options->csv && !options->compare &&
           segment_process != running) {
    if (segment_process == count) {
        printf("IDLE %d-%d | ", segment_start, time);
    } else {
        printf("P%d %d-%d | ",
               processes[segment_process].pid, segment_start, time);
    }

    segment_process = running;
    segment_start = time;
}

if (running != count) {
    processes[running].remaining--;
    busy_ticks++;
    quantum_used++;
}
        for (size_t i = 0; i < count; i++) {
    if (processes[i].state == READY) {
        processes[i].waiting++;
        if (options->aging > 0 &&
    processes[i].waiting % options->aging == 0 &&
    processes[i].priority > 0) {
    processes[i].priority--;
}
    }
}
        if (switch_remaining > 0) {
    switch_remaining--;
}
        time++;
    }
            
    if (segment_active) {
    if (segment_process == count) {
        printf("IDLE %d-%d |\n", segment_start, time);
    } else {
        printf("P%d %d-%d |\n",
               processes[segment_process].pid, segment_start, time);
    }
}
    if (options->compare) {
    double turnaround_sum = 0;
    double waiting_sum = 0;
    double response_sum = 0;

    for (size_t i = 0; i < count; i++) {
        turnaround_sum += processes[i].completion - processes[i].arrival;
        waiting_sum += processes[i].waiting;
        response_sum += processes[i].first_dispatch - processes[i].arrival;
    }

    printf("%s %.2f %.2f %.2f %.2f %.2f %d\n",
           policy->name,
           turnaround_sum / count,
           waiting_sum / count,
           response_sum / count,
           time > 0 ? 100.0 * busy_ticks / time : 0.0,
           time > 0 ? 100.0 * count / time : 0.0,
           context_switches);

    return 0;
}
    if (options->csv) {
    printf("pid,arrival,completion,turnaround,waiting,response\n");

    int previous_pid = -1;

    for (size_t row = 0; row < count; row++) {
        size_t selected = count;

        for (size_t i = 0; i < count; i++) {
            if (processes[i].pid > previous_pid &&
                (selected == count ||
                 processes[i].pid < processes[selected].pid)) {
                selected = i;
            }
        }

        printf("P%d,%d,%d,%d,%d,%d\n",
               processes[selected].pid,
               processes[selected].arrival,
               processes[selected].completion,
               processes[selected].completion - processes[selected].arrival,
               processes[selected].waiting,
               processes[selected].first_dispatch - processes[selected].arrival);

        previous_pid = processes[selected].pid;
    }

    return 0;
}
    double total_turnaround = 0;
    double total_waiting = 0;
    double total_response = 0;
    
    printf("\nPID Arrival Completion Turnaround Waiting Response\n");

    for (size_t i = 0; i < count; i++) {
        int turnaround = processes[i].completion - processes[i].arrival;
        int response = processes[i].first_dispatch - processes[i].arrival;

        total_turnaround += turnaround;
        total_waiting += processes[i].waiting;
        total_response += response;

        printf("P%d %d %d %d %d %d\n",
               processes[i].pid,
               processes[i].arrival,
               processes[i].completion,
               turnaround,
               processes[i].waiting,
               response);
    }
    printf("\nAverage turnaround: %.2f\n", total_turnaround / count);
    printf("Average waiting: %.2f\n", total_waiting / count);
    printf("Average response: %.2f\n", total_response / count);
        printf("CPU utilization: %.2f%%\n",
           time > 0 ? 100.0 * busy_ticks / time : 0.0);

    printf("Throughput: %.2f processes per 100 ticks\n",
           time > 0 ? 100.0 * count / time : 0.0);
    printf("Context switches: %d\n", context_switches);
    return 0;
}