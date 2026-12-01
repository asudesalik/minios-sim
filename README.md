# MiniOS-Sim

Individual operating systems course project written in C11.

## Student

- Student number: 230704026
- Personal variant: 18
- Current scope: Milestone 1, Module A

## Implemented features

- FCFS
- Non-preemptive SJF
- Preemptive SRTF
- Preemptive priority scheduling with optional aging
- Round Robin with configurable quantum, default 4
- CPU and I/O bursts, process states and idle intervals
- Gantt chart, per-process metrics and summary statistics
- State transition tracing
- PID-sorted CSV output
- Comparison of all five algorithms
- Configurable context switch cost
- Four automated regression tests

All algorithms share one simulation loop and use separate scheduling policies.

## Build

```sh
make
```

## Input format

Each process occupies one line:

```text
P1 0 3 5 3 2
```

The fields are PID, arrival time, priority, then alternating CPU and I/O
bursts. Bursts start and end with CPU. Lower priority numbers mean higher
priority. Lines beginning with # are comments.

## Examples

```sh
./minios sched -a fcfs tests/sched_io.txt
./minios sched -a sjf tests/sched_io.txt
./minios sched -a srtf --trace tests/sched_io.txt
./minios sched -a prio --aging 2 tests/sched_aging.txt
./minios sched -a rr -q 2 tests/sched_rr.txt
./minios sched -a fcfs -c 1 tests/sched_rr.txt
./minios sched -a rr -q 2 --csv tests/sched_rr.txt
./minios sched --compare -q 2 tests/sched_rr.txt
```

The input file is the last command-line argument.
Trace output is written to standard error.
CSV output contains only the required header and process rows.

## Tests

```sh
make test
```

The tests compare program output with independently checked expected files
and report PASS or FAIL.

## Clean

```sh
make clean
```

## Platform validation

The project targets Ubuntu 24.04.
Local macOS builds and the four regression tests have passed.
Ubuntu 24.04 Docker validation passed on 1 December 2026.
The four regression tests passed in both the normal build and the
AddressSanitizer/UndefinedBehaviorSanitizer build.