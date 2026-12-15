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


inline Graph gen_tree(uint32_t n, uint64_t seed) {
    Graph g;
    g.n = n;
    g.edges.reserve(n);
    std::mt19937_64 rng(seed);
    for (uint32_t i = 1; i < n; ++i) {
        std::uniform_int_distribution<uint32_t> pick(0, i - 1);
        g.edges.push_back({i, pick(rng)});
    }
    std::shuffle(g.edges.begin(), g.edges.end(), rng);
    return g;
}


inline Graph gen_star(uint32_t n) {
    Graph g;
    g.n = n;
    g.edges.reserve(n);
    for (uint32_t i = 1; i < n; ++i) g.edges.push_back({0, i});
    return g;
}


inline Graph gen_rmat(uint32_t scale, uint64_t m, uint64_t seed,
                      double a = 0.57, double b = 0.19, double c = 0.19) {
    Graph g;
    g.n = 1u << scale;
    g.edges.resize(m);
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> unif(0.0, 1.0);
    for (uint64_t i = 0; i < m; ++i) {
        uint32_t u = 0, v = 0;
        for (uint32_t bit = 0; bit < scale; ++bit) {
            double r = unif(rng);
            u <<= 1;
            v <<= 1;
            if (r < a) {
                // top-left: neither bit set
            } else if (r < a + b) {
                v |= 1;
            } else if (r < a + b + c) {
                u |= 1;
            } else {
                u |= 1;
                v |= 1;
            }
        }
        g.edges[i] = {u, v};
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
