#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_detect()
{
    name=$1
    input=$2

    if ! ./minios deadlock detect "$input" \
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
DEADLOCKED: T0 T1
TERMINATE T1; released: 0 1
Available: 0 1
NO DEADLOCK
Recovery steps: 1
EOF

check_detect "higher process number breaks tie" \
    tests/detect_example.txt

cat >"$work_dir/input" <<'EOF'
2 1
1
1
1
1
1
EOF

cat >"$work_dir/expected" <<'EOF'
NO DEADLOCK
Recovery steps: 0
EOF

check_detect "no deadlock" "$work_dir/input"

cat >"$work_dir/input" <<'EOF'
2 2
0 0
1 0
0 2
0 1
1 0
EOF

cat >"$work_dir/expected" <<'EOF'
DEADLOCKED: T0 T1
TERMINATE T0; released: 1 0
Available: 1 0
NO DEADLOCK
Recovery steps: 1
EOF

check_detect "fewest resources takes priority" "$work_dir/input"

cat >"$work_dir/input" <<'EOF'
4 4
0 0 0 0
1 0 0 0
0 1 0 0
0 0 1 0
0 0 0 1
0 1 0 0
1 0 0 0
0 0 0 1
0 0 1 0
EOF

cat >"$work_dir/expected" <<'EOF'
DEADLOCKED: T0 T1 T2 T3
TERMINATE T3; released: 0 0 0 1
Available: 0 0 0 1
DEADLOCKED: T0 T1
TERMINATE T1; released: 0 1 0 0
Available: 0 1 0 1
NO DEADLOCK
Recovery steps: 2
EOF

check_detect "multiple recovery steps" "$work_dir/input"

cat >"$work_dir/input" <<'EOF'
1 1
0
-1
0
EOF

status=0

./minios deadlock detect "$work_dir/input" \
    >"$work_dir/actual" 2>"$work_dir/error" || status=$?

if [ "$status" -ne 1 ] ||
   [ -s "$work_dir/actual" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid detection input handling" >&2
    exit 1
fi

echo "PASS: negative allocation rejected"