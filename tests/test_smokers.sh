#!/bin/sh
set -eu

work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

check_smokers()
{
    rounds=$1
    seed=$2

    if ! ./minios sync smokers -n "$rounds" --seed "$seed" \
        >"$work_dir/output" 2>"$work_dir/error"; then
        cat "$work_dir/error" >&2
        echo "FAIL: smokers execution" >&2
        exit 1
    fi

    if [ -s "$work_dir/error" ]; then
        cat "$work_dir/error" >&2
        exit 1
    fi

    if ! awk -v rounds="$rounds" '
        BEGIN {
            ingredient["tobacco"] = 1
            ingredient["paper"] = 2
            ingredient["matches"] = 3

            owned["S1"] = "tobacco"
            owned["S2"] = "paper"
            owned["S3"] = "matches"
        }

        /^\[/ {
            if ($2 == "Agent") {
                first = $6
                second = $8
                sub(/;$/, "", second)

                if (stage != 0 || NF != 10 ||
                    $3 != "round" || $4 != completed + 1 ||
                    $5 != "puts" || $7 != "+" ||
                    $9 != "selects" ||
                    !(first in ingredient) ||
                    !(second in ingredient) ||
                    first == second) {
                    bad = 1
                }

                selected = $10
                expected = "S" (6 - ingredient[first] - ingredient[second])

                if (selected != expected) bad = 1

                stage = 1
            } else if ($3 == "start") {
                if (stage != 1 || NF != 6 ||
                    $2 != selected || $4 != "round" ||
                    $5 != completed + 1 ||
                    $6 != "(owns=" owned[selected] ")") {
                    bad = 1
                }

                stage = 2
            } else if ($3 == "finished") {
                if (stage != 2 || NF != 5 ||
                    $2 != selected || $4 != "round" ||
                    $5 != completed + 1) {
                    bad = 1
                }

                counts[$2]++
                completed++
                stage = 0
            } else {
                bad = 1
            }
        }

        /^S[123] owns / {
            id = $1

            if (NF != 4 || $3 != owned[id] ":" ||
                $4 != counts[id] + 0 || summaries[id]++) {
                bad = 1
            }

            summary_count++
        }

        END {
            exit (bad || stage != 0 ||
                  completed != rounds || summary_count != 3)
        }
    ' "$work_dir/output"; then
        echo "FAIL: smokers event verification" >&2
        exit 1
    fi

    grep -qx "Rounds: $rounds" "$work_dir/output"
    grep -qx "Completed: $rounds" "$work_dir/output"
    grep -qx 'VERIFIED: correct smoker completed every round' \
        "$work_dir/output"

    echo "PASS: smokers rounds=$rounds seed=$seed"
}

check_smokers 1 1
check_smokers 10 1
check_smokers 100 2
check_smokers 30 230704026

status=0

./minios sync smokers -n 0 \
    >"$work_dir/output" 2>"$work_dir/error" || status=$?

if [ "$status" -ne 1 ] ||
   [ -s "$work_dir/output" ] ||
   [ "$(wc -l < "$work_dir/error")" -ne 1 ]; then
    echo "FAIL: invalid smokers round count handling" >&2
    exit 1
fi

echo "PASS: zero rounds rejected"