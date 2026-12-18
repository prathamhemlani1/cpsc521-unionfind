#pragma once
// Jayanti & Tarjan (PODC 2016): randomized concurrent union-find.
//
// - One word per node: parent[x]. All updates are single CAS operations.
// - ID = index (vertices are randomly relabelled beforehand), so
//   "link the smaller ID under the larger" is an integer comparison.
// - unite / same_set follow the paper; find has three swappable
//   compaction variants (paper Algs 1, 4, 5). Add new variants (e.g. the
//   improvement) as a new FindKind value plus one case in find().
// - Memory order: the default (sequentially consistent) everywhere.
#include <atomic>
#include <cstdint>
#include <vector>

enum class FindKind { None, Splitting, Halving, Improved };

inline const char* find_kind_name(FindKind k) {
    switch (k) {
        case FindKind::None:      return "none";
        case FindKind::Splitting: return "split";
        case FindKind::Halving:   return "halve";
        case FindKind::Improved:  return "improved";
    }
    return "?";
}

struct ConcUF {
    std::vector<std::atomic<uint32_t>> parent;
    FindKind kind;

    ConcUF(uint32_t n, FindKind k) : parent(n), kind(k) {
        for (uint32_t i = 0; i < n; ++i) {
            parent[i].store(i);
        }
    }

    // Root of x's tree. Linearization point: the read that sees a root.
    uint32_t find(uint32_t x) {
        switch (kind) {
            case FindKind::None:      return find_none(x);
            case FindKind::Splitting: return find_splitting(x);
            case FindKind::Halving:   return find_halving(x);
            case FindKind::Improved:  return find_improved(x);
        }
        return find_none(x);
    }

    // Paper convention: returns true if x and y were ALREADY in the same set,
    // false if this call merged two sets.
    bool unite(uint32_t x, uint32_t y) {
        uint32_t u = x;
        uint32_t v = y;
        while (true) {
            u = find(u);
            v = find(v);
            if (u < v) {
                uint32_t expected = u;            // u must still be a root
                if (parent[u].compare_exchange_strong(expected, v)) {
                    return false;                 // linked u under v
                }
            } else if (u == v) {
                return true;
            } else {
                uint32_t expected = v;
                if (parent[v].compare_exchange_strong(expected, u)) {
                    return false;                 // linked v under u
                }
            }
            // CAS failed: the root was linked by another thread. Retry from
            // the current u, v (they are ancestors of x, y, so no work is lost).
        }
    }

    // True if x and y are in the same set (paper's SameSet).
    bool same_set(uint32_t x, uint32_t y) {
        uint32_t u = x;
        uint32_t v = y;
        while (true) {
            u = find(u);
            v = find(v);
            if (u == v) return true;
            // Roots only ever stop being roots. If u is still a root now, then
            // when find(v) returned, u and v were two different roots.
            if (parent[u].load() == u) return false;
        }
    }

private:
    // Alg 1: no compaction, just walk up.
    uint32_t find_none(uint32_t x) {
        uint32_t u = x;
        while (true) {
            uint32_t v = parent[u].load();
            if (v == u) return u;
            u = v;
        }
    }

    // Alg 4: splitting. Point u at its grandparent, then step to the old parent.
    uint32_t find_splitting(uint32_t x) {
        uint32_t u = x;
        while (true) {
            uint32_t v = parent[u].load();
            uint32_t w = parent[v].load();
            if (v == w) return v;
            uint32_t expected = v;
            parent[u].compare_exchange_strong(expected, w);   // may fail; that's fine
            u = v;
        }
    }

    // Alg 5: halving. Point u at its grandparent, then jump to u's (new) parent.
    uint32_t find_halving(uint32_t x) {
        uint32_t u = x;
        while (true) {
            uint32_t v = parent[u].load();
            uint32_t w = parent[v].load();
            if (v == w) return v;
            uint32_t expected = v;
            parent[u].compare_exchange_strong(expected, w);   // may fail; that's fine
            u = parent[u].load();   // = w if our CAS won; else whatever replaced v
        }
    }

    // Improved compaction: slow/fast pointers, midpoint to root.
    // `fast` climbs two levels per step to find the root; `slow` climbs one
    // level per step, so when fast reaches the root, slow is about halfway up
    // the path. One CAS then points slow straight at the root, giving every
    // node below it a shortcut over the top half. One write per Find (halving
    // and splitting write on every step).
    // Safe by Lemma 1: IDs increase going up, so p < root means p is still
    // below root on slow's path, and p -> root moves slow to an ancestor.
    uint32_t find_improved(uint32_t x) {
        uint32_t slow = x;
        uint32_t fast = x;
        uint32_t root;
        while (true) {
            uint32_t v = parent[fast].load();
            uint32_t w = parent[v].load();
            if (v == w) {
                root = v;
                break;
            }
            fast = w;                        // two steps up
            slow = parent[slow].load();      // one step up
        }
        uint32_t p = parent[slow].load();
        if (p < root) {
            uint32_t expected = p;
            parent[slow].compare_exchange_strong(expected, root);  // may fail; that's fine
        }
        return root;
    }
};
