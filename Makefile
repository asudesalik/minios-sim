CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pthread

.PHONY: all clean test asan tsan

all: minios

minios: src/main.c src/sched/input.c src/sched/policies.c src/sched/input.h src/sched/process.h src/sched/policies.h src/sched/scheduler.h src/sched/scheduler.c src/sync/race.c src/sync/race.h src/sync/csem.c src/sync/csem.h src/sync/pc.c src/sync/pc.h src/sync/philo.c src/sync/philo.h src/sync/rw.c src/sync/rw.h src/deadlock/banker.c src/deadlock/banker.h src/deadlock/detect.c src/deadlock/detect.h src/variant.c src/variant.h src/sync/smokers.c src/sync/smokers.h
	$(CC) $(CFLAGS) src/main.c src/sched/input.c src/sched/policies.c src/sched/scheduler.c src/sync/race.c src/sync/csem.c src/sync/pc.c src/sync/philo.c src/sync/rw.c src/deadlock/banker.c src/deadlock/detect.c src/variant.c src/sync/smokers.c -o minios
	
clean:
	rm -f minios
test: minios
	sh tests/run_tests.sh
	sh tests/test_pc.sh
	sh tests/test_philo.sh
	sh tests/test_banker.sh
	sh tests/test_detect.sh
	sh tests/test_variant.sh
	sh tests/test_smokers.sh
	sh tests/test_unassigned.sh
asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -pthread -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer"

tsan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -pthread -g -O1 -fsanitize=thread"