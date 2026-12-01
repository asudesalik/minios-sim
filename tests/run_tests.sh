set -eu

test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM

passed=0
failed=0

check()
{
    name=$1
    expected=$2
    shift 2

    if "$@" > "$test_dir/actual" 2> "$test_dir/errors"; then
        if diff -u "$expected" "$test_dir/actual"; then
            echo "PASS: $name"
            passed=$((passed + 1))
        else
            echo "FAIL: $name"
            failed=$((failed + 1))
        fi
    else
        echo "FAIL: $name"
        cat "$test_dir/errors"
        failed=$((failed + 1))
    fi
}

check "Round Robin quantum 2" tests/rr_q2.expected \
    ./minios sched -a rr -q 2 --csv tests/sched_rr.txt

check "FCFS with IO" tests/fcfs_io.expected \
    ./minios sched -a fcfs --csv tests/sched_io.txt

check "Priority with aging" tests/priority_aging.expected \
    ./minios sched -a prio --aging 2 --csv tests/sched_aging.txt

check "SRTF with IO" tests/srtf_io.expected \
    ./minios sched -a srtf --csv tests/sched_io.txt

echo "Passed: $passed, Failed: $failed"
test "$failed" -eq 0