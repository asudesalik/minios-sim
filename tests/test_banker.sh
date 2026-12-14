#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

./minios deadlock bank tests/banker_example.txt \
    >"$work_dir/output" 2>"$work_dir/error"

if [ -s "$work_dir/error" ]; then
    cat "$work_dir/error" >&2
    exit 1
fi

grep '^SAFE sequence:\|^REQ \|^Available:' \
    "$work_dir/output" >"$work_dir/actual"

cat >"$work_dir/expected" <<'EOF'
Available: 3 3 2
SAFE sequence: T1 T3 T0 T2 T4
REQ T1 1 0 2: GRANTED
Available: 2 3 0
SAFE sequence: T1 T3 T0 T2 T4
REQ T4 3 3 0: WAIT: resources not available
REQ T0 0 2 0: DENIED: unsafe state
EOF

diff -u "$work_dir/expected" "$work_dir/actual"
echo "PASS: banker example and request decisions"

cat >"$work_dir/requests.txt" <<'EOF'
1 1
3
2
0
REQ T0 3
REQ T0 2
REQ T0 1
EOF

./minios deadlock bank "$work_dir/requests.txt" \
    >"$work_dir/output" 2>"$work_dir/error"

test ! -s "$work_dir/error"
grep '^REQ ' "$work_dir/output" >"$work_dir/actual"

cat >"$work_dir/expected" <<'EOF'
REQ T0 3: DENIED: exceeds need
REQ T0 2: GRANTED
REQ T0 1: DENIED: exceeds need
EOF

diff -u "$work_dir/expected" "$work_dir/actual"
echo "PASS: banker need limits and state updates"

cat >"$work_dir/unsafe.txt" <<'EOF'
2 1
2
2
2
1
1
EOF

./minios deadlock bank "$work_dir/unsafe.txt" \
    >"$work_dir/output" 2>"$work_dir/error"

test ! -s "$work_dir/error"
grep -qx 'UNSAFE' "$work_dir/output"
echo "PASS: banker unsafe initial state"

cat >"$work_dir/invalid.txt" <<'EOF'
1 1
2
1
2
EOF

status=0

./minios deadlock bank "$work_dir/invalid.txt" \
    >"$work_dir/output" 2>"$work_dir/error" || status=$?

if [ "$status" -ne 1 ] ||
   [ -s "$work_dir/output" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid banker input handling" >&2
    exit 1
fi

echo "PASS: banker invalid allocation rejected"