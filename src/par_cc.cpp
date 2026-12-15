// Parallel connected components with the Jayanti-Tarjan union-find.
//
// Usage:
//   par_cc <gnm|grid|rmat> <a> <b> [options]
//       gnm:  a = n vertices,  b = m edges
//       grid: a = rows,        b = cols
//       rmat: a = scale (n = 2^scale), b = m edges
//       tree: a = n (random tree, n-1 edges),  b ignored (pass 0)
//       star: a = n (all edges touch vertex 0), b ignored (pass 0)
//   options:
//       --seed S                     graph + relabel seed (default 1)
//       --find NAME[,NAME...]        none|split|halve|improved|all (default halve)
//       --reps R                     timed repetitions per variant (default 1)
//       --seq                        also time the sequential SeqUF baseline
//       --check                      check every run against BFS
//       --header                     print the CSV header line first
//
// Threads: OMP_NUM_THREADS (bin/par_cc) or PARLAY_NUM_THREADS (bin/par_cc_parlay).
// Output: CSV rows on stdout (one per run), human-readable notes on stderr.
//   backend,threads,graph,n,m,seed,algo,rep,seconds,ok
//   algo = seq | none | split | halve | improved;  ok = 1 pass, 0 fail, -1 not checked
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "checker.hpp"
#include "graph.hpp"
#include "parallel.hpp"
#include "timer.hpp"
#include "uf_conc.hpp"
#include "uf_seq.hpp"

static void usage() {
    std::fprintf(stderr,
        "usage: par_cc <gnm|grid|rmat|tree|star> <a> <b> [--seed S] [--find none|split|halve|improved|all or a,b,...]\n"
        "              [--reps R] [--seq] [--check] [--header]\n");
    std::exit(2);
}

int main(int argc, char** argv) {
    if (argc < 4) usage();
    std::string kind = argv[1];
    uint64_t a = std::strtoull(argv[2], nullptr, 10);
    uint64_t b = std::strtoull(argv[3], nullptr, 10);

    uint64_t seed = 1;
    std::string find_arg = "halve";
    int reps = 1;
    bool do_seq = false, do_check = false, header = false;
    for (int i = 4; i < argc; ++i) {
        std::string opt = argv[i];
        if (opt == "--seed" && i + 1 < argc)      seed = std::strtoull(argv[++i], nullptr, 10);
        else if (opt == "--find" && i + 1 < argc) find_arg = argv[++i];
        else if (opt == "--reps" && i + 1 < argc) reps = std::atoi(argv[++i]);
        else if (opt == "--seq")                  do_seq = true;
        else if (opt == "--check")                do_check = true;
        else if (opt == "--header")               header = true;
        else usage();
    }

    // --find takes one name, a comma-separated list (e.g. halve,improved), or all.
    std::vector<FindKind> kinds;
    const FindKind every[] = {FindKind::None, FindKind::Splitting, FindKind::Halving, FindKind::Improved};
    std::string list = find_arg + ",";
    for (size_t start = 0, comma; (comma = list.find(',', start)) != std::string::npos; start = comma + 1) {
        std::string name = list.substr(start, comma - start);
        bool known = false;
        for (FindKind k : every) {
            if (name == "all" || name == find_kind_name(k)) {
                kinds.push_back(k);
                known = true;
            }
        }
        if (!known) usage();
    }
    if (kinds.empty()) usage();

    // ---- Build the input (untimed) ----
    Timer t;
    Graph g;
    if (kind == "gnm")       g = gen_gnm((uint32_t)a, b, seed);
    else if (kind == "grid") g = gen_grid((uint32_t)a, (uint32_t)b);
    else if (kind == "rmat") g = gen_rmat((uint32_t)a, b, seed);
    else if (kind == "tree") g = gen_tree((uint32_t)a, seed);
    else if (kind == "star") g = gen_star((uint32_t)a);
    else usage();
    relabel(g, seed + 1000003);
    const uint32_t n = g.n;
    const size_t m = g.edges.size();
    const int threads = num_workers();
    std::fprintf(stderr, "graph %s n=%u m=%zu seed=%llu built in %.2f s | backend %s, %d threads\n",
                 kind.c_str(), n, m, (unsigned long long)seed, t.seconds(), backend_name(), threads);

    std::vector<uint32_t> ref;
    if (do_check) {
        t.reset();
        ref = bfs_labels(g);
        std::fprintf(stderr, "BFS reference: %u components (%.2f s)\n", count_components(ref), t.seconds());
    }

    if (header) std::printf("backend,threads,graph,n,m,seed,algo,rep,seconds,ok\n");
    bool all_ok = true;
    std::vector<uint32_t> label(n);

    auto report = [&](const char* algo, int rep, double secs) {
        int ok = -1;
        if (do_check) {
            ok = check_labels(label, ref) ? 1 : 0;
            if (!ok) all_ok = false;
        }
        std::printf("%s,%d,%s,%u,%zu,%llu,%s,%d,%.6f,%d\n", backend_name(), threads, kind.c_str(),
                    n, m, (unsigned long long)seed, algo, rep, secs, ok);
        std::fflush(stdout);
        std::fprintf(stderr, "  %-5s rep %d: %.4f s%s\n", algo, rep, secs,
                     ok == 1 ? "  PASS" : ok == 0 ? "  FAIL" : "");
    };

    // ---- Sequential baseline: SeqUF, one thread ----
    if (do_seq) {
        for (int r = 0; r < reps; ++r) {
            SeqUF uf(n);                       // construction not timed
            t.reset();
            for (size_t i = 0; i < m; ++i) uf.unite(g.edges[i].u, g.edges[i].v);
            for (uint32_t v = 0; v < n; ++v) label[v] = uf.find(v);
            report("seq", r, t.seconds());
        }
    }

    // ---- Parallel: ConcUF, one parallel Unite per edge, then parallel labelling ----
    for (FindKind k : kinds) {
        for (int r = 0; r < reps; ++r) {
            ConcUF uf(n, k);                   // construction not timed
            t.reset();
            par_for(m, [&](size_t i) {
                uf.unite(g.edges[i].u, g.edges[i].v);
            });
            par_for(n, [&](size_t v) {
                label[v] = uf.find((uint32_t)v);
            });
            report(find_kind_name(k), r, t.seconds());
            if (do_check) {
                // same_set on random pairs must agree with BFS.
                std::mt19937_64 rng(seed + 77 * r);
                std::uniform_int_distribution<uint32_t> pick(0, n - 1);
                for (int q = 0; q < 2000; ++q) {
                    uint32_t x = pick(rng), y = pick(rng);
                    if (uf.same_set(x, y) != (ref[x] == ref[y])) {
                        std::fprintf(stderr, "  same_set(%u,%u) disagrees with BFS  FAIL\n", x, y);
                        all_ok = false;
                        break;
                    }
                }
            }
        }
    }

    if (do_check) std::fprintf(stderr, "CHECK %s\n", all_ok ? "PASS" : "FAIL");
    return all_ok ? 0 : 1;
}
