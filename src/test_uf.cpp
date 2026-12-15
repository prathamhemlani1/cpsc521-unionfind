#include "uf_seq.hpp"
#include <cstdio>

int main() {
    SeqUF uf(7);

    for (uint32_t p : uf.parent) {
        std::printf("%u ", p);
    }
    std::printf("\n");

    for (uint32_t i = 0; i < 4; ++i) {
        uf.parent[i] = i + 1;
    }

    std::printf("before find: ");
    for (uint32_t p : uf.parent) {
        std::printf("%u ", p);
    }
    std::printf("\n");

    uint32_t r = uf.find(0);
    std::printf("find(0) = %u\n", r);

    std::printf("after find:  ");
    for (uint32_t p : uf.parent) {
        std::printf("%u ", p);
    }
    std::printf("\n");

    return 0;
}
