#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_pc()
{
    name=$1
    items=$2
    checksum=$3
    shift 3

    if ! ./minios sync pc "$@" >"$work_dir/output" 2>"$work_dir/error"; then
        cat "$work_dir/error" >&2
        echo "FAIL: $name" >&2
        exit 1
    fi

    if [ -s "$work_dir/error" ]; then
        cat "$work_dir/error" >&2
        echo "FAIL: $name produced an error" >&2
        exit 1
    fi

    printf 'Produced: %s\nConsumed: %s\nChecksum: %s\nVERIFIED: every item consumed exactly once\n' \
        "$items" "$items" "$checksum" >"$work_dir/expected"

    tail -n 4 "$work_dir/output" >"$work_dir/summary"

    if ! diff -u "$work_dir/expected" "$work_dir/summary"; then
        echo "FAIL: $name" >&2
        exit 1
    fi

    echo "PASS: $name"
}

check_pc "two producers and two consumers" 20 210 \
    -p 2 -c 2 -b 3 -n 20 --seed 1

check_pc "single-slot buffer" 50 1275 \
    -p 3 -c 2 -b 1 -n 50 --seed 2

check_pc "more consumers than items" 2 3 \
    -p 1 -c 4 -b 1 -n 2 --seed 3

check_pc "more producers than items" 2 3 \
    -p 4 -c 1 -b 5 -n 2 --seed 4

if ./minios sync pc -p 1 -c 1 -b 0 -n 10 \
    >"$work_dir/output" 2>"$work_dir/error"; then
    echo "FAIL: zero capacity was accepted" >&2
    exit 1
fi

if [ -s "$work_dir/output" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid input must produce one error line" >&2
    exit 1
fi

echo "PASS: zero capacity rejected"