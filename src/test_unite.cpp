#include "uf_seq.hpp"
#include <cstdio>

int main() {
    SeqUF uf(7);

    // Each line: the call, what unite returned (1 = true, 0 = false).
    std::printf("unite(0,1) -> %d\n", uf.unite(0, 1));
    std::printf("unite(2,3) -> %d\n", uf.unite(2, 3));
    std::printf("unite(1,3) -> %d\n", uf.unite(1, 3));
    std::printf("unite(0,2) -> %d\n", uf.unite(0, 2));
    std::printf("unite(4,5) -> %d\n", uf.unite(4, 5));

    std::printf("parent: ");
    for (uint32_t p : uf.parent) {
        std::printf("%u ", p);
    }
    std::printf("\n");

    std::printf("roots:  ");
    for (uint32_t i = 0; i < 7; ++i) {
        std::printf("%u ", uf.find(i));
    }
    std::printf("\n");

    return 0;
}