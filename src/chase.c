/* ===========================================================================
 *  chase.c  --  THE CORE OF THE PROJECT. THIS FILE IS YOURS TO WRITE.
 *
 *  Two functions. Everything else in the repository already works.
 * ======================================================================== */
#define _POSIX_C_SOURCE 199309L
#include "memprobe.h"
#include <stdlib.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
/* -----------------------------------------------------------------------
 *  TODO 1 -- build_chain
 *
 *  Turn `buf` into ONE cycle of pointers that visits all n_nodes exactly
 *  once, in RANDOM order. Node i lives at (char*)buf + i*stride.
 *  Each node stores the address of the next node.
 *
 *  WHY RANDOM: a sequential chain is a constant stride, which is exactly
 *  what a hardware prefetcher recognises. It will fetch ahead, hide the
 *  misses, and your latency curve will come out flat and useless.
 *
 *  WHY ONE CYCLE: several short cycles would revisit the same few lines
 *  forever. They stay in L1 no matter how big the buffer is, so every
 *  level looks like L1.
 *
 *  HOW: Sattolo's algorithm. Look it up, understand it, cite it in your
 *  README. It differs from Fisher-Yates by one character, and that one
 *  character is what guarantees a single cycle instead of a permutation.
 *
 *  RETURNS: a pointer to any node in the cycle (the starting point).
 * -------------------------------------------------------------------- */
void *build_chain(void *buf, size_t n_nodes, size_t stride) {
    if (!buf || n_nodes == 0) {
        return NULL;
    }

    char *base = (char *)buf;
    if (n_nodes == 1) {
        *(void **)base = base;
        return base;
    }

    size_t *idx = malloc(n_nodes * sizeof(size_t));
    if (!idx) {
        return NULL;
    }

    for (size_t i = 0; i < n_nodes; i++) {
        idx[i] = i;
    }

    /* Sattolo's algorithm: pick j strictly less than i so all nodes form 1 cycle */
    for (size_t i = n_nodes - 1; i > 0; i--) {
        size_t j = (size_t)rand() % i;
        size_t tmp = idx[i];
        idx[i] = idx[j];
        idx[j] = tmp;
    }

    /* Link idx[0] -> idx[1] -> ... -> idx[n_nodes - 1] -> idx[0] */
    for (size_t i = 0; i < n_nodes; i++) {
        void **curr = (void **)(base + idx[i] * stride);
        void *next = (void *)(base + idx[(i + 1) % n_nodes] * stride);
        *curr = next;
    }

    void *start = (void *)(base + idx[0] * stride);
    free(idx);
    return start;
}

/* -----------------------------------------------------------------------
 *  TODO 2 -- chase_ns_per_access
 *
 *  Walk the cycle n_accesses times and return nanoseconds per access.
 *
 *      while (n--) { p = *(void **)p; }
 *
 *  WHY THIS LOOP: each load depends on the previous one, so the CPU
 *  cannot overlap them. You measure true latency, not throughput.
 *
 *  THREE THINGS THAT WILL BITE YOU:
 *
 *  1. WARM UP. Touch every node once before timing, or your first pass
 *     measures page faults instead of cache misses.
 *
 *  2. STOP THE OPTIMISER. At -O2 a loop whose result is unused is dead
 *     code and will be deleted. You will then measure an empty loop and
 *     report an L1 latency of about 0.05 ns, which is impossible. Use:
 *
 *         __asm__ volatile("" : : "r"(p) : "memory");
 *
 *     after the loop, so the final pointer is considered "used".
 *     (The CI data check rejects anything under 0.2 ns for this reason.)
 *
 *  3. TAKE THE MINIMUM, NOT THE MEAN. Repeat the whole measurement at
 *     least 5 times and return the SMALLEST result. Interrupts and
 *     scheduling only ever ADD time, so the minimum is the closest you
 *     get to the true cost. An average measures the noise too.
 * -------------------------------------------------------------------- */
double chase_ns_per_access(void *start, size_t n_accesses) {
    if (!start || n_accesses == 0) {
        return 0.0;
    }

    /* 1. Warm up: walk one full cycle once before timing */
    void *w = start;
    do {
        w = *(void **)w;
    } while (w != start);
    __asm__ volatile("" : : "r"(w) : "memory");

    /* 2. Repeat at least 5 times and keep the minimum ns/access */
    const int trials = 7;
    double best_ns = 0.0;

    for (int t = 0; t < trials; t++) {
        void *p = start;
        size_t n = n_accesses;

        double t0 = now_sec();
        while (n--) {
            p = *(void **)p;
        }
        double t1 = now_sec();

        /* 3. Stop the compiler from optimizing away the pointer chase */
        __asm__ volatile("" : : "r"(p) : "memory");

        double ns = ((t1 - t0) * 1e9) / (double)n_accesses;
        if (t == 0 || ns < best_ns) {
            best_ns = ns;
        }
    }

    return best_ns;
}
