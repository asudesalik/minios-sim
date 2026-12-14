#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_variant()
{
    name=$1
    shift

    if ! ./minios variant "$@" \
        >"$work_dir/actual" 2>"$work_dir/error"; then
        cat "$work_dir/error" >&2
        echo "FAIL: $name" >&2
        exit 1
    fi

    if [ -s "$work_dir/error" ]; then
        cat "$work_dir/error" >&2
        exit 1
    fi

    diff -u "$work_dir/expected" "$work_dir/actual"
    echo "PASS: $name"
}

cat >"$work_dir/expected" <<'EOF'
v = 6
scheduler: hrrn
sync: smokers
allocator: next
replacement: clock
EOF

check_variant "student variant assignments" 230704026

cat >"$work_dir/expected" <<'EOF'
v = 27
scheduler: hrrn
sync: rw
allocator: buddy
replacement: lfu
EOF

check_variant "instructor variant assignments" 220201047

cat >"$work_dir/expected" <<'EOF'
P1 0 4 3
P2 2 0 5 6 7
P3 2 3 6 3 4
P4 4 2 4
P5 5 0 3 8 7 4 4
P6 6 4 5
P7 7 0 1 2 7
P8 9 4 2 5 7 3 2
EOF

check_variant "instructor workload" 220201047 --workload

cat >"$work_dir/expected" <<'EOF'
4 6 7 2 2 1 4 4 5 6 4 2 2 5 2 3 6 0 0 3 5 1 0 2 7 6 3 3 1 3
EOF

check_variant "instructor reference string" 220201047 --refs

cat >"$work_dir/expected" <<'EOF'
P1 1 1 7
P2 1 1 4
P3 1 4 5 1 1 2 1
P4 2 0 5
P5 2 1 3 7 3 1 7
P6 4 3 2 2 2
P7 5 3 2 3 1
P8 8 3 8
EOF

check_variant "student workload" 230704026 --workload

cat >"$work_dir/expected" <<'EOF'
1 6 3 6 0 2 3 3 0 1 4 4 0 0 1 0 1 4 5 4 0 3 0 2 6 2 0 6 6 2
EOF

check_variant "student reference string" 230704026 --refs

status=0

./minios variant 23abc \
    >"$work_dir/actual" 2>"$work_dir/error" || status=$?

if [ "$status" -ne 1 ] ||
   [ -s "$work_dir/actual" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid student number handling" >&2
    exit 1
fi

echo "PASS: invalid student number rejected"