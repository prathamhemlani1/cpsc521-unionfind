#!/usr/bin/env bash
set -u
BIN=${BIN:-bin/par_cc}
THREADS=${THREADS:-"1 2 4 8 16 32 64"}
SEEDS=${SEEDS:-"1 2 3 4 5"}
REPS=${REPS:-3}

GRAPHS=(
  "tree 1000 0"           # every edge is a bridge: a lost link changes the answer
  "tree 1000000 0"
  "star 100000 0"         # every edge hits one hub: maximum contention
  "gnm 100 100000"        # 100 vertices, 1000 edges each: extreme contention
  "gnm 10000 200000"
  "gnm 1000000 3000000"
  "grid 300 300"
  "grid 1000 1000"
  "rmat 16 500000"
)

pass=0; fail=0
for T in $THREADS; do
  for gr in "${GRAPHS[@]}"; do
    for s in $SEEDS; do
      out=$(OMP_NUM_THREADS=$T PARLAY_NUM_THREADS=$T $BIN $gr --seed $s --find all --reps $REPS --check 2>&1)
      if [ $? -eq 0 ]; then
        pass=$((pass+1))
      else
        fail=$((fail+1))
        echo "FAIL: threads=$T graph=[$gr] seed=$s"
        echo "$out" | grep -E "FAIL|check:" | head -5
      fi
    done
    echo "threads=$T graph=[$gr]: done ($pass pass, $fail fail so far)"
  done
done
echo "=============================="
echo "STRESS SUMMARY: $pass passed, $fail failed  (each = every Find variant x $REPS reps)"
[ $fail -eq 0 ]
