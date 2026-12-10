/* ===========================================================================
 *  levels.c -- cache capacities and latencies.  YOU IMPLEMENT cmd_levels.
 *
 *  IDEA: fix the node spacing at one cache line. Sweep the WORKING SET from
 *  about 1 KiB up to 256 MiB, multiplying by 1.25 each step (doubling is too
 *  coarse to locate a 32 KiB L1). Plot ns per access against working set.
 *
 *  WHAT YOU EXPECT TO SEE: flat PLATEAUS where the working set still fits in
 *  a level, separated by KNEES where it stops fitting. Plateau height is
 *  that level's latency; knee position is roughly that level's capacity.
 *
 *  A REAL HIERARCHY SPANS A LARGE RANGE -- roughly 1 ns in L1 up to 80-100 ns
 *  in DRAM. If your fastest and slowest differ by less than about 3x, the
 *  prefetcher is still winning and your chain is probably not random.
 *
 *  WRITE:  working_set_bytes,ns_per_access,cycles_per_access,reps
 *  (cycles = ns * assumed_GHz; state the frequency you assumed in REPORT.md)
 * ======================================================================== */
#include "memprobe.h"
#include <stdio.h>
#include <stdlib.h>

#define LEVELS_MIN_WS 1024u
#define LEVELS_MAX_WS (256u * 1024u * 1024u)
#define LEVELS_STRIDE 64u
#define LEVELS_MIN_ACCESSES 2000000u
#define LEVELS_MAX_ACCESSES 16000000u
#define ASSUMED_GHZ 2.5

int cmd_levels(const char *csv_path) {
    FILE *csv = open_csv(csv_path,
        "working_set_bytes,ns_per_access,cycles_per_access,reps");
    if (csv_path && !csv) {
        return 1;
    }

    void *buf = alloc_aligned(4096, LEVELS_MAX_WS);
    if (!buf) {
        if (csv) fclose(csv);
        return 1;
    }

    for (size_t ws = LEVELS_MIN_WS; ws <= LEVELS_MAX_WS; ) {
        size_t n_nodes = ws / LEVELS_STRIDE;
        if (n_nodes >= 2) {
            void *start = build_chain(buf, n_nodes, LEVELS_STRIDE);
            if (!start) {
                free_aligned(buf);
                if (csv) fclose(csv);
                return 1;
            }

            size_t reps = n_nodes * 8;
            if (reps < LEVELS_MIN_ACCESSES) {
                reps = LEVELS_MIN_ACCESSES;
            } else if (reps > LEVELS_MAX_ACCESSES) {
                reps = LEVELS_MAX_ACCESSES;
            }

            double ns = chase_ns_per_access(start, reps);
            double cycles = ns * ASSUMED_GHZ;

            printf("%zu,%.4f,%.4f,%zu\n", ws, ns, cycles, reps);
            if (csv) {
                fprintf(csv, "%zu,%.4f,%.4f,%zu\n", ws, ns, cycles, reps);
            }
        }

        if (ws == LEVELS_MAX_WS) {
            break;
        }
        size_t next_ws = ws + (ws / 4);
        if (next_ws <= ws) {
            next_ws = ws + 1;
        }
        if (next_ws > LEVELS_MAX_WS) {
            next_ws = LEVELS_MAX_WS;
        }
        ws = next_ws;
    }

    free_aligned(buf);
    if (csv) fclose(csv);
    return 0;
}
