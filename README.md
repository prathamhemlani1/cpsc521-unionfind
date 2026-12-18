# Concurrent union-find for parallel connected components

A C++17 implementation of Jayanti and Tarjan's randomized concurrent union-find
(*A Randomized Concurrent Algorithm for Disjoint Set Union*, PODC 2016), used to
compute connected components of large graphs in parallel. CPSC 521 course project.

- Every update is a single CAS on a parent pointer (randomized linking needs no rank field).
- Vertices are randomly relabelled, so "link the smaller ID under the larger" is an integer compare.
- Find has four swappable compaction variants, including an improved one (below).
- Two parallel backends: OpenMP and ParlayLib's work-stealing scheduler.
- Every result can be checked against an independent BFS.

## Requirements

- g++ with C++17 and OpenMP (tested with g++ 13.3 on Ubuntu 24.04)
- Optional: [ParlayLib](https://github.com/cmuparlay/parlaylib) for the work-stealing backend
- Optional: Python 3 with pandas and matplotlib, for the plots

## Build

```bash
git clone --depth 1 https://github.com/cmuparlay/parlaylib.git third_party/parlaylib   # optional
make
```

`make` compiles every `src/<name>.cpp` into `bin/<name>`. If `third_party/parlaylib` exists,
it also builds `bin/par_cc_parlay` (the same driver on ParlayLib). `make clean` removes `bin/`.

## Layout

| File | Contents |
|---|---|
| `src/uf_seq.hpp` | `SeqUF`: sequential union-find, randomized linking + path halving (the baseline) |
| `src/uf_conc.hpp` | `ConcUF`: the concurrent union-find (atomic parents, CAS `unite`, `same_set`, Find variants) |
| `src/parallel.hpp` | `par_for` over OpenMP or ParlayLib (`-DUSE_PARLAY`) |
| `src/graph.hpp` | Edge lists, generators (G(n, m), grid, R-MAT, random tree, star), random relabel |
| `src/checker.hpp` | BFS reference labels, canonical labels, the comparison |
| `src/seq_cc.cpp` | Sequential connected components, checked against BFS |
| `src/par_cc.cpp` | Parallel connected components: timing, CSV output, optional checking |
| `src/test_uf.cpp`, `src/test_unite.cpp` | Small hand-checked tests of `SeqUF` |
| `scripts/stress.sh` | Correctness stress test |
| `scripts/bench.sh` | Benchmark sweep |
| `scripts/plot.py` | Plots and summary table from a benchmark CSV |
| `results/` | Benchmark CSVs, logs, machine info and plots |

## Find variants

All variants walk from x to the root and return the root. They differ only in how they
shorten the path along the way. Every write is a CAS that moves a node's parent to one of
its ancestors, which is what keeps them all correct (paper, Lemma 1).

| `--find` | Variant | Writes per Find |
|---|---|---|
| `none` | No compaction (paper Alg. 1): read-only walk | 0 |
| `split` | Splitting (Alg. 4): every node on the path is pointed at its grandparent | one per node |
| `halve` | Halving (Alg. 5): every other node is pointed at its grandparent | one per two nodes |
| `improved` | Slow/fast pointers: a fast pointer climbs two levels per step to find the root while a slow pointer climbs one, so the slow pointer ends about halfway up; one CAS then points it straight at the root | at most 1 |

## Running

Thread count: `OMP_NUM_THREADS` for `bin/par_cc`, `PARLAY_NUM_THREADS` for `bin/par_cc_parlay`.

```bash
# Sequential baseline on a random graph (1M vertices, 5M edges), checked against BFS
./bin/seq_cc gnm 1000000 5000000

# Parallel, 64 threads, all Find variants, plus the sequential baseline, with checking
OMP_NUM_THREADS=64 ./bin/par_cc gnm 1000000 5000000 --find all --seq --check --reps 3
```

`par_cc <graph> <a> <b> [options]`

| Graph | `a` | `b` |
|---|---|---|
| `gnm` | vertices | edges |
| `grid` | rows | columns |
| `rmat` | scale (2^scale vertices) | edges |
| `tree` | vertices | ignored (0) |
| `star` | vertices | ignored (0) |

Options: `--seed S`, `--find NAME[,NAME...]` (`none`, `split`, `halve`, `improved`, `all`),
`--reps R`, `--seq` (also time `SeqUF`), `--check` (compare with BFS and test `same_set`),
`--header` (print the CSV header). Timings go to stdout as CSV
(`backend,threads,graph,n,m,seed,algo,rep,seconds,ok`); notes go to stderr.
Graph generation and union-find construction are not timed. The timed part is the
parallel `unite` over all edges followed by a parallel `find` for every vertex's label.

## Correctness testing

```bash
scripts/stress.sh                          # threads 1..64 x 9 graphs x 5 seeds x every Find variant
THREADS="1 2 8" SEEDS="1 2" scripts/stress.sh
BIN=bin/par_cc_parlay scripts/stress.sh    # the ParlayLib build
```

Every run is compared with BFS. Random trees and stars are included on purpose: in dense
graphs, a link lost to a race is usually repaired by another edge, so the final answer is
still right and the bug goes unnoticed. In a tree or a star every edge is a bridge, so a single
lost link changes the components. A deliberately broken version (plain store instead of CAS)
passed every random-graph and R-MAT test and failed on trees and stars.

## Benchmarks and plots

```bash
tmux new -s bench                           # the full sweep takes about an hour
scripts/bench.sh                            # all Find variants
FIND=none,halve,improved scripts/bench.sh   # just these
QUICK=1 scripts/bench.sh                    # small graphs, about a minute
python3 scripts/plot.py results/bench_<stamp>.csv
```

The sweep runs 4 graphs (G(n, m) with 10M vertices and 50M edges; R-MAT with 16.8M vertices
and 50M edges; a 4000 × 4000 grid; a random tree with 10M vertices) × both backends ×
{1, 2, 4, 8, 16, 24, 32, 48, 64} threads × the chosen variants × 5 repetitions, plus 5 runs of
the sequential baseline per graph. Each run writes `results/bench_<stamp>.csv`, a `.log`,
and `_machine.txt` (CPU layout, memory, git revision). `plot.py` writes `_speedup.png`,
`_time.png`, `_summary.csv` (medians), and `_improved_vs_halving.png` when both were run.

OpenMP threads are pinned in order (`OMP_PLACES=threads OMP_PROC_BIND=close`); ParlayLib's
are not. On the test machine, CPU numbers alternate between the two sockets and CPUs 32–63
are hyperthread twins of 0–31, so both sockets are in use from 2 threads, and above 32
threads, threads share physical cores.

## Results

Machine: `thetis.students.cs.ubc.ca`, 2 × Intel Xeon E5-2698 v3 (2 sockets × 16 cores ×
2 hyperthreads = 64 threads), 188 GB RAM. Medians of 5 runs, Dec 18 sweep
(`results/bench_20261218_0020*`).

Speedup over the sequential `SeqUF` at 64 threads:

| Graph | Backend | No compaction | Halving | Improved |
|---|---|---|---|---|
| 2D grid | OpenMP | 20.3× | 8.9× | **21.6×** |
| 2D grid | ParlayLib | 26.9× | 18.8× | **29.3×** |
| Random tree | OpenMP | 10.9× | **11.9×** | 10.8× |
| Random tree | ParlayLib | 16.9× | **18.2×** | 15.8× |
| R-MAT | OpenMP | 7.7× | 7.8× | **7.9×** |
| R-MAT | ParlayLib | **9.8×** | 9.5× | 8.2× |
| G(n, m) | OpenMP | **7.0×** | 6.4× | 6.7× |
| G(n, m) | ParlayLib | **11.2×** | 7.7× | 7.6× |

Variation between repetitions is about 8–11% of the median (the machine is shared), and
results also vary between sweeps run on different days, so differences of a few percent
are not meaningful.

Plots: `results/bench_20261218_0020_speedup.png`, `_time.png`, `_improved_vs_halving.png`
(and the earlier all-variants sweep, `results/bench_20261215_0238_*`).
