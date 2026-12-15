#include <cstdio>
#include <omp.h>

int main() {
    std::printf("omp_get_max_threads() = %d\n", omp_get_max_threads());

    #pragma omp parallel
    {
        int id = omp_get_thread_num();
        int n = omp_get_num_threads();
        #pragma omp critical
        std::printf("hello from thread %d of %d\n", id, n);
    }
    return 0;
}