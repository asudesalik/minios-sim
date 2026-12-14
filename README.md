# MiniOS-Sim

Individual operating systems course project written in C11.

## Student

- Student number: 230704026
- Personal variant: 6
- Variant assignments: hrrn, smokers, next, clock
- Current scope: Milestone 2, Modules B and C, with Module A retained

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
- Thirty-seven automated regression checks across scheduling, synchronization, deadlocks and variant generation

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
## Milestone 2

Module B uses real POSIX threads. Module C simulates resource allocation;
it does not terminate real operating system processes.

### Synchronization commands

```sh
./minios sync race -t 4 -n 100000
./minios sync race -t 4 -n 100000 --unsafe
./minios sync pc -p 2 -c 2 -b 3 -n 20 --seed 1
./minios sync philo -n 5 -m 3 --strategy ordered --seed 1
./minios sync philo -n 5 -m 3 --strategy waiter --seed 1
./minios sync philo -n 5 -m 3 --strategy naive --seed 1
./minios sync smokers -n 100 --seed 2
```

The counting semaphore in src/sync/csem.c uses a pthread mutex and
condition variable. Producer-consumer, waiter and smokers use this type.

The unsafe counter intentionally contains a data race. Safe counter
operations use a mutex. Five measurements of each mode and an explanation
of lost updates are recorded in docs/race_results.md.

Producer-consumer uses a bounded circular buffer. It verifies that every
item from 1 to N is consumed exactly once, checks the checksum and asserts
buffer bounds. Zero-valued termination markers are not counted as items.

Philosophers support naive, ordered and waiter strategies. A dedicated
watchdog thread detects two seconds without meal completion in naive
mode, prints ownership and waiting information, and returns exit code 2.
Naive may also complete without deadlock, depending on thread scheduling.
Safe strategies print each philosopher's meal count and longest wait.

The assigned synchronization variant is smokers. Each round the agent
places two different ingredients and wakes the worker holding the missing
ingredient. The agent waits for completion before starting the next round.
Assertions check ingredient selection, round order and totals.

The unassigned synchronization commands rw and barber print
"not implemented" to stderr and return exit code 1.

```sh
./minios sync rw -r 3 -w 2 -n 5 --seed 1
```

### Deadlock commands and input

```sh
./minios deadlock bank tests/banker_example.txt
./minios deadlock detect tests/detect_example.txt
```

Banker input contains, in order:

1. Process count and resource type count.
2. Total resource vector.
3. Max matrix, one row per process.
4. Allocation matrix, one row per process.
5. Optional requests such as REQ T1 1 0 2.

Processes are numbered T0 through T(n-1). Requests are processed against
the current state. Only granted requests change the state. The safety
algorithm repeatedly selects the lowest-numbered eligible process.

Detection input contains process and resource type counts, followed by
Available, Allocation and Request, in that order. Recovery chooses the
deadlocked process holding the fewest total resources; ties choose the
higher process number. Detection repeats after each termination.

Both input formats accept whitespace-separated values and comment lines
starting with #. Malformed input produces one stderr error line and exit
code 1. An unsafe Banker state is a valid analysis result.

### Personal variant

```sh
./minios variant 230704026
./minios variant 230704026 --workload
./minios variant 230704026 --refs
```

230704026 mod 36 = 6. Assignments are hrrn, smokers, next and clock.
The variant generator follows the specified recurrence and call order.
Tests include the instructor's reference case and this student's outputs.
The extra scheduler, allocator and replacement algorithms belong to the
final milestone; the assigned synchronization problem belongs to M2.

### Limits

At most 64 threads are live, including the main thread and watchdog.
Race accepts 1..63 workers. Producer-consumer and rw accept at most
63 workers in total. Philosophers accept 2..62 philosophers.

Producer-consumer accepts capacity and item count from 1 to 100000.
Philosopher meals and rw operations are limited to 1..10000.
Smokers accepts 1..10000 rounds. Thread experiments use a 20-second
time budget and return an error if they cannot finish within that budget.

Banker and detection accept up to 64 processes and 64 resource types.
Banker accepts up to 1024 requests. Resource values must fit in int,
and aggregate resources must remain representable.

### Validation tools

```sh
make test
make tsan
make asan
```

Sanitizer targets rebuild the executable. Run commands or tests afterward
to perform runtime checks. Rebuild normally using make clean followed by
make when changing back from a sanitizer build.

On 14 December 2026, Ubuntu 24.04 Docker validation completed the
40 regression checks with ThreadSanitizer and halt_on_error=1.
The safe counter also completed under ThreadSanitizer with the expected
total. These checks do not include the intentionally unsafe counter.

The 40 regression checks also completed with AddressSanitizer and
UndefinedBehaviorSanitizer before the dedicated-watchdog adjustment.
The final watchdog revision was subsequently checked with ThreadSanitizer.

The macOS ThreadSanitizer executable crashed even for the thread-free
variant command. This was not counted as a successful sanitizer check;
runtime validation was performed in Ubuntu instead.

## Experiment notes

- [Counter measurements](docs/race_results.md)
- [M2 experiment discussion](docs/m2_notes.md)