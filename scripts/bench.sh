#!/usr/bin/env bash
# Benchmark sweep: graphs x backends x thread counts x Find variants.
# Each (graph, backend, threads) is one process running every Find variant
# REPS times; the sequential SeqUF baseline runs once per graph.
# Results: one CSV row per timed run in results/bench_<stamp>.csv
# (plot with scripts/plot.py). Run it inside tmux on thetis.
#
#   scripts/bench.sh                     # full sweep (~30-60 min on thetis)
#   QUICK=1 scripts/bench.sh             # small graphs, ~1 min smoke test
#   THREADS="1 16 64" BACKENDS=omp REPS=3 scripts/bench.sh
#   FIND=halve,improved scripts/bench.sh # base vs the improved compaction
set -eu
cd "$(dirname "$0")/.."

STAMP=$(date +%Y%m%d_%H%M)
OUT=${OUT:-results/bench_${STAMP}.csv}
LOG=${OUT%.csv}.log
THREADS=${THREADS:-"1 2 4 8 16 24 32 48 64"}
REPS=${REPS:-5}
BACKENDS=${BACKENDS:-"omp parlay"}
FIND=${FIND:-all}           # e.g. FIND=halve,improved to compare just those two

if [ "${QUICK:-0}" = "1" ]; then
  GRAPHS=("gnm 1000000 5000000" "rmat 20 5000000" "grid 1000 1000" "tree 1000000 0")
  THREADS=${THREADS_QUICK:-"1 2 4"}
  REPS=3
else
  GRAPHS=(
    "gnm 10000000 50000000"   # random: 10M vertices, 50M edges
    "rmat 24 50000000"        # power-law: 16.8M vertices, 50M edges, hot roots
    "grid 4000 4000"          # 16M vertices, 32M edges, long paths
    "tree 10000000 0"         # 10M vertices, every edge a bridge
  )
fi

make -s
mkdir -p results

# Record the machine and the code version next to the results.
{
  echo "date: $(date)"; echo "host: $(hostname)"; echo "git: $(git rev-parse --short HEAD)"
  echo "uptime: $(uptime)"; echo "threads: $THREADS  reps: $REPS  backends: $BACKENDS  find: $FIND"
  echo "graphs:"; printf '  %s\n' "${GRAPHS[@]}"
  echo; lscpu; echo; lscpu -e 2>/dev/null || true; echo; free -g 2>/dev/null || true
} > "${OUT%.csv}_machine.txt"

echo "backend,threads,graph,n,m,seed,algo,rep,seconds,ok" > "$OUT"
echo "Writing $OUT (progress below, details in $LOG)"

first_backend=$(echo $BACKENDS | awk '{print $1}')
for g in "${GRAPHS[@]}"; do
  for be in $BACKENDS; do
    if [ "$be" = "omp" ]; then
      BIN=bin/par_cc
    else
      BIN=bin/par_cc_parlay
      if [ ! -x "$BIN" ]; then echo "skip parlay: $BIN not built (clone third_party/parlaylib)"; continue; fi
    fi
    for T in $THREADS; do
      extra=""
      if [ "$T" = "$(echo $THREADS | awk '{print $1}')" ] && [ "$be" = "$first_backend" ]; then
        extra="--seq"
      fi
      echo "$(date +%H:%M:%S)  [$g]  $be  threads=$T $extra"
      # OpenMP threads are pinned in order (OMP_PLACES=threads, close). thetis
      # numbers CPUs alternating between sockets and puts hyperthread twins at
      # 32-63, so threads 1-32 get 32 distinct cores on both sockets and
      # 33-64 share cores (see the lscpu -e table in the _machine.txt file).
      OMP_NUM_THREADS=$T OMP_PLACES=threads OMP_PROC_BIND=close PARLAY_NUM_THREADS=$T \
        $BIN $g --find $FIND --reps $REPS $extra >> "$OUT" 2>> "$LOG"
    done
  done
done
echo "Done: $(($(wc -l < "$OUT") - 1)) timed runs in $OUT"
