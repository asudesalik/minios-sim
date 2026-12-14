#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_unassigned()
{
    name=$1
    shift
    status=0

    ./minios sync "$name" "$@" \
        >"$work_dir/output" 2>"$work_dir/error" || status=$?

    printf 'not implemented\n' >"$work_dir/expected"

    if [ "$status" -ne 1 ] || [ -s "$work_dir/output" ]; then
        echo "FAIL: unassigned $name handling" >&2
        exit 1
    fi

    diff -u "$work_dir/expected" "$work_dir/error"
    echo "PASS: unassigned $name rejected"
}

check_unassigned rw -r 3 -w 2 -n 5
check_unassigned barber -c 3 -n 5