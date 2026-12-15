#pragma once
#include <cstdint>
#include <vector>

struct SeqUF {
    std::vector<uint32_t> parent;

    SeqUF(uint32_t n) : parent(n) {
        for (uint32_t i = 0; i < n; ++i) {
            parent[i] = i;
        }
    }
    
    uint32_t find(uint32_t x) {
        uint32_t u = x;
        while (true) {
            uint32_t v = parent[u];
            uint32_t w = parent[v];
            if (v == w) {
                return v;
            }
            parent[u] = w;
            u = w;
        }
    } 

    bool unite(uint32_t x, uint32_t y) {
        uint32_t u = find(x);
        uint32_t v = find(y);
        if (u == v) {
            return true;
        }
        if (u < v) {
            parent[u] = v;
        }
        else {
            parent[v] = u;
        }
        return false;
    }
};