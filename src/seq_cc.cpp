#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "checker.hpp"
#include "graph.hpp"
#include "timer.hpp"
#include "uf_seq.hpp"

static void usage() {
    std::fprintf(stderr,
                 "usage: seq_cc gnm <n> <m> [seed]\n"
                 "       seq_cc grid <rows> <cols> [seed]\n");
    std::exit(1);
}

int main(int argc, char** argv) {
    if (argc < 4) usage();
    const char* kind = argv[1];
    uint64_t a = std::strtoull(argv[2], nullptr, 10);
    uint64_t b = std::strtoull(argv[3], nullptr, 10);
    uint64_t seed = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 1;

    // 1. Build the input (not timed as part of CC).
    Timer t;
    Graph g;
    if (std::strcmp(kind, "gnm") == 0) {
        g = gen_gnm((uint32_t)a, b, seed);
    } else if (std::strcmp(kind, "grid") == 0) {
        g = gen_grid((uint32_t)a, (uint32_t)b);
    } else {
        usage();
    }
    relabel(g, seed + 1000003);
    std::printf("graph: %s  n=%u  m=%zu  seed=%llu  (built in %.3f s)\n",
                kind, g.n, g.edges.size(), (unsigned long long)seed, t.seconds());

    t.reset();
    SeqUF uf(g.n);
    for (const Edge& e : g.edges) {
        uf.unite(e.u, e.v);
    }
    std::vector<uint32_t> label(g.n);
    for (uint32_t v = 0; v < g.n; ++v) {
        label[v] = uf.find(v);
    }
    double t_cc = t.seconds();
    std::printf("seq CC: %.3f s  (%.1f M edges/s)\n", t_cc, g.edges.size() / t_cc / 1e6);

    t.reset();
    std::vector<uint32_t> ref = bfs_labels(g);
    double t_bfs = t.seconds();
    bool ok = check_labels(label, ref);
    std::printf("BFS reference: %.3f s, %u components\n", t_bfs, count_components(ref));
    std::printf("CHECK %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
