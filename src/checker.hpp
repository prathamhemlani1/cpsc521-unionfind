#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "graph.hpp"

inline std::vector<uint32_t> bfs_labels(const Graph& g) {
    const uint32_t n = g.n;
    std::vector<uint64_t> off(n + 1, 0);
    for (const Edge& e : g.edges) {
        off[e.u + 1]++;
        off[e.v + 1]++;
    }
    for (uint32_t v = 0; v < n; ++v) off[v + 1] += off[v];
    std::vector<uint32_t> adj(off[n]);
    std::vector<uint64_t> pos(off.begin(), off.end() - 1);
    for (const Edge& e : g.edges) {
        adj[pos[e.u]++] = e.v;
        adj[pos[e.v]++] = e.u;
    }

    const uint32_t UNSEEN = UINT32_MAX;
    std::vector<uint32_t> label(n, UNSEEN);
    std::vector<uint32_t> queue(n);
    for (uint32_t s = 0; s < n; ++s) {
        if (label[s] != UNSEEN) continue;
        uint32_t head = 0, tail = 0;
        queue[tail++] = s;
        label[s] = s;
        while (head < tail) {
            uint32_t x = queue[head++];
            for (uint64_t i = off[x]; i < off[x + 1]; ++i) {
                uint32_t y = adj[i];
                if (label[y] == UNSEEN) {
                    label[y] = s;
                    queue[tail++] = y;
                }
            }
        }
    }
    return label;
}

inline std::vector<uint32_t> canonical(const std::vector<uint32_t>& label) {
    const uint32_t n = (uint32_t)label.size();
    std::vector<uint32_t> min_of(n, UINT32_MAX);
    for (uint32_t v = 0; v < n; ++v) {
        uint32_t L = label[v];
        if (L >= n) {
            std::fprintf(stderr, "canonical: label %u of vertex %u is out of range\n", L, v);
            std::exit(1);
        }
        if (v < min_of[L]) min_of[L] = v;
    }
    std::vector<uint32_t> out(n);
    for (uint32_t v = 0; v < n; ++v) out[v] = min_of[label[v]];
    return out;
}


inline bool check_labels(const std::vector<uint32_t>& label,
                         const std::vector<uint32_t>& reference) {
    if (label.size() != reference.size()) {
        std::fprintf(stderr, "check: size %zu vs reference %zu\n", label.size(), reference.size());
        return false;
    }
    std::vector<uint32_t> c = canonical(label);
    for (size_t v = 0; v < c.size(); ++v) {
        if (c[v] != reference[v]) {
            std::fprintf(stderr, "check: vertex %zu has component %u, reference says %u\n",
                         v, c[v], reference[v]);
            return false;
        }
    }
    return true;
}


inline uint32_t count_components(const std::vector<uint32_t>& canon) {
    uint32_t k = 0;
    for (uint32_t v = 0; v < (uint32_t)canon.size(); ++v) {
        if (canon[v] == v) ++k;
    }
    return k;
}
