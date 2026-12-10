#!/usr/bin/env bash
# evaluation_sweep.sh
# Re-runs the planted-ring evaluation with several generator seeds and settings.
# Synthetic files go to build/eval/ (ignored by git); data/ is never changed.
# Each run combines the REAL data with one set of PLANTED SYNTHETIC rings in
# memory only. Run from the project root after building build/ring_generator
# and build/evaluate (see README). Flagged groups are suspicious patterns,
# not proof of fraud.
set -e
EXE=""
[ -f build/evaluate.exe ] && EXE=".exe"
mkdir -p build/eval

run() {  # run <label> <generator options...>
    local label="$1"; shift
    for seed in 1 2 3 4 5 6 7 8 9 10; do
        ./build/ring_generator$EXE --input data/reviewshield_clean.csv \
            --out build/eval/rings.csv --truth build/eval/truth.csv --seed "$seed" "$@" 2>/dev/null
        ./build/evaluate$EXE planted data/reviewshield_clean.csv build/eval/rings.csv build/eval/truth.csv \
            | grep '^At threshold' | sed "s/^/$label seed $seed: /"
    done
}

run "default (6 h, 3-6 biz, 4-8 members)"
run "window 48 h" --window-hours 48
run "window 72 h" --window-hours 72
run "window 168 h" --window-hours 168
run "2 businesses" --min-biz 2 --max-biz 2
run "2-3 members" --min-members 2 --max-members 3
run "2-3 members, 2 biz" --min-members 2 --max-members 3 --min-biz 2 --max-biz 2
