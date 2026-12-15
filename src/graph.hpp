#pragma once
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <random>
#include <vector>

struct Edge {
    uint32_t u;
    uint32_t v;
};

struct Graph {
    uint32_t n = 0;            
    std::vector<Edge> edges;
};

inline Graph gen_gnm(uint32_t n, uint64_t m, uint64_t seed) {
    Graph g;
    g.n = n;
    g.edges.resize(m);
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<uint32_t> pick(0, n - 1);
    for (uint64_t i = 0; i < m; ++i) {
        g.edges[i].u = pick(rng);
        g.edges[i].v = pick(rng);
    }
    return g;
}

inline Graph gen_grid(uint32_t rows, uint32_t cols) {
    Graph g;
    g.n = rows * cols;
    g.edges.reserve(2ull * rows * cols);
    for (uint32_t r = 0; r < rows; ++r) {
        for (uint32_t c = 0; c < cols; ++c) {
            uint32_t id = r * cols + c;
            if (c + 1 < cols) g.edges.push_back({id, id + 1});
            if (r + 1 < rows) g.edges.push_back({id, id + cols});
        }
    }
    return g;
}

inline void relabel(Graph& g, uint64_t seed) {
    std::vector<uint32_t> perm(g.n);
    std::iota(perm.begin(), perm.end(), 0u);     
    std::mt19937_64 rng(seed);
    std::shuffle(perm.begin(), perm.end(), rng);
    for (Edge& e : g.edges) {
        e.u = perm[e.u];
        e.v = perm[e.v];
    }
}
