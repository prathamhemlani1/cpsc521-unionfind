#pragma once
// One parallel-for, two backends:
//   default         OpenMP  (threads: OMP_NUM_THREADS)
//   -DUSE_PARLAY    ParlayLib work-stealing scheduler (threads: PARLAY_NUM_THREADS)
#include <cstddef>

#ifdef USE_PARLAY
#include <parlay/parallel.h>

inline const char* backend_name() { return "parlay"; }
inline int num_workers() { return (int)parlay::num_workers(); }

template <class F>
inline void par_for(size_t n, F f) {
    parlay::parallel_for(0, n, f);
}

#else
#include <omp.h>

inline const char* backend_name() { return "omp"; }
inline int num_workers() { return omp_get_max_threads(); }

template <class F>
inline void par_for(size_t n, F f) {
    // static: each thread gets one contiguous block of iterations.
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < n; ++i) {
        f(i);
    }
}
#endif
