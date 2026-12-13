#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_safe()
{
    strategy=$1
    philosophers=$2
    meals=$3

    if ! ./minios sync philo \
        -n "$philosophers" -m "$meals" \
        --strategy "$strategy" --seed 1 \
        >"$work_dir/output" 2>"$work_dir/error"; then
        cat "$work_dir/error" >&2
        echo "FAIL: $strategy" >&2
        exit 1
    fi

    if [ -s "$work_dir/error" ]; then
        cat "$work_dir/error" >&2
        echo "FAIL: $strategy produced an error" >&2
        exit 1
    fi

    if ! awk -v total="$philosophers" -v meals="$meals" '
        /^P[0-9]+ / {
            count++
            if ($1 != "P" count || NF != 3 ||
                $2 != meals || $3 < 0) {
                bad = 1
            }
        }
        END {
            exit (bad || count != total)
        }
    ' "$work_dir/output"; then
        echo "FAIL: $strategy meal counts" >&2
        exit 1
    fi

    if ! grep -qx \
        'VERIFIED: every philosopher completed all meals' \
        "$work_dir/output"; then
        echo "FAIL: $strategy verification missing" >&2
        exit 1
    fi

    echo "PASS: $strategy with $philosophers philosophers"
}

check_safe ordered 5 3
check_safe waiter 5 3
check_safe ordered 2 5
check_safe waiter 2 5

status=0

./minios sync philo -n 5 -m 3 --strategy naive --seed 1 \
    >"$work_dir/output" 2>"$work_dir/error" || status=$?

if [ "$status" -eq 2 ]; then
    if ! grep -qx 'DEADLOCK suspected' "$work_dir/error" ||
       ! grep -q '^Fork ' "$work_dir/error" ||
       ! grep -q 'waiting for fork' "$work_dir/error"; then
        echo "FAIL: naive deadlock details missing" >&2
        exit 1
    fi

    echo "PASS: naive watchdog detected suspected deadlock"
elif [ "$status" -eq 0 ]; then
    if [ -s "$work_dir/error" ] ||
       ! grep -qx \
        'VERIFIED: every philosopher completed all meals' \
        "$work_dir/output"; then
        echo "FAIL: naive completion" >&2
        exit 1
    fi

    echo "PASS: naive completed without deadlock in this run"
else
    cat "$work_dir/error" >&2
    echo "FAIL: naive unexpected exit code $status" >&2
    exit 1
fi