#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_rw()
{
    readers=$1
    writers=$2
    operations=$3
    seed=$4
    expected=$((writers * operations))

    if ! ./minios sync rw \
        -r "$readers" -w "$writers" -n "$operations" \
        --seed "$seed" \
        >"$work_dir/output" 2>"$work_dir/error"; then
        cat "$work_dir/error" >&2
        echo "FAIL: reader-writer execution" >&2
        exit 1
    fi

    if [ -s "$work_dir/error" ]; then
        cat "$work_dir/error" >&2
        echo "FAIL: unexpected error output" >&2
        exit 1
    fi

    if ! awk -v readers="$readers" -v writers="$writers" \
        -v operations="$operations" '
        /^\[/ {
            id = $2

            if ($3 == "read" && $4 == "start") {
                if (writing != "" || reading[id]) bad = 1
                reading[id] = 1
                active_readers++
            } else if ($3 == "read" && $4 == "end") {
                if (!reading[id] || writing != "") bad = 1
                reading[id] = 0
                active_readers--
                reads[id]++
            } else if ($3 == "write" && $4 == "start") {
                if (writing != "" || active_readers != 0) bad = 1
                writing = id
            } else if ($3 == "write" && $4 == "end") {
                if (writing != id || active_readers != 0) bad = 1
                writing = ""
                writes[id]++
            } else {
                bad = 1
            }

            if (active_readers < 0 || active_readers > readers) bad = 1
        }
        END {
            for (i = 1; i <= readers; i++)
                if (reads["R" i] != operations) bad = 1

            for (i = 1; i <= writers; i++)
                if (writes["W" i] != operations) bad = 1

            exit (bad || active_readers != 0 || writing != "")
        }
    ' "$work_dir/output"; then
        echo "FAIL: operation counts or overlapping access" >&2
        exit 1
    fi

    if ! grep -qx "Final value: $expected" "$work_dir/output" ||
       ! grep -qx "Expected value: $expected" "$work_dir/output" ||
       ! grep -qx 'VERIFIED: reader-writer invariants preserved' \
           "$work_dir/output"; then
        echo "FAIL: final verification" >&2
        exit 1
    fi

    echo "PASS: rw readers=$readers writers=$writers operations=$operations"
}

check_rw 3 2 5 1
check_rw 2 4 10 2
check_rw 1 1 10 3
check_rw 6 1 10 4

status=0

./minios sync rw -r 0 -w 1 -n 5 \
    >"$work_dir/output" 2>"$work_dir/error" || status=$?

if [ "$status" -ne 1 ] ||
   [ -s "$work_dir/output" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid reader count handling" >&2
    exit 1
fi

echo "PASS: invalid reader count rejected"