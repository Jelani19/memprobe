/* ===========================================================================
 *  line.c -- cache line size by stride sweep.   YOU IMPLEMENT cmd_line.
 *
 *  IDEA: allocate a buffer bigger than the last-level cache. Chase it with
 *  node spacing (stride) of 4, 8, 16 ... 1024 bytes. While the stride is
 *  SMALLER than a cache line, several nodes share one line and one miss, so
 *  the cost per access is low. Once the stride reaches the line size, every
 *  access needs its own line. The curve flattens there.
 *
 *  WHAT YOU EXPECT TO SEE: a rise that levels off at 64 bytes on x86-64 and
 *  on most Arm server parts, and at 128 bytes on Apple Silicon. Do not
 *  assume -- measure it, then compare with what `memprobe verify` reports.
 *
 *  WRITE one CSV row per stride:   stride_bytes,ns_per_access,reps
 * ======================================================================== */
#include "memprobe.h"
#include <stdio.h>
#include <stdlib.h>

#define LINE_BUF_BYTES (64u * 1024u * 1024u)
#define LINE_MIN_ACCESSES 2000000u

int cmd_line(const char *csv_path) {
    FILE *csv = open_csv(csv_path, "stride_bytes,ns_per_access,reps");
    if (csv_path && !csv) {
        return 1;
    }

    size_t buf_size = LINE_BUF_BYTES;
    void *buf = alloc_aligned(4096, buf_size);
    if (!buf) {
        fprintf(stderr, "cmd_line: alloc_aligned failed\n");
        fflush(stderr);
        if (csv) {
            fclose(csv);
        }
        return 1;
    }

    for (size_t stride = 4; stride <= 1024; stride <<= 1) {
        /* Uncomment the next line to test if stride < sizeof(void *) causes the segfault:
         * if (stride < sizeof(void *)) continue;
         */
        if (buf_size <= sizeof(void *)) {
            continue;
        }

        size_t n_nodes = (buf_size - sizeof(void *)) / stride + 1;
        if (n_nodes < 2) {
            continue;
        }

        fprintf(stderr, "cmd_line: stride=%zu n_nodes=%zu -> build_chain\n", stride, n_nodes);
        fflush(stderr);

        void *start = build_chain(buf, n_nodes, stride);
        if (!start) {
            fprintf(stderr, "cmd_line: build_chain returned NULL at stride=%zu\n", stride);
            fflush(stderr);
            free_aligned(buf);
            if (csv) {
                fclose(csv);
            }
            return 1;
        }

        fprintf(stderr, "cmd_line: stride=%zu -> chase_ns_per_access\n", stride);
        fflush(stderr);

        size_t reps = n_nodes * 4;
        if (reps < LINE_MIN_ACCESSES) {
            reps = LINE_MIN_ACCESSES;
        }

        double ns = chase_ns_per_access(start, reps);

        fprintf(stderr, "cmd_line: stride=%zu -> done (%.4f ns)\n", stride, ns);
        fflush(stderr);

        printf("%zu,%.4f,%zu\n", stride, ns, reps);
        if (csv) {
            fprintf(csv, "%zu,%.4f,%zu\n", stride, ns, reps);
        }
    }

    free_aligned(buf);
    if (csv) {
        fclose(csv);
    }
    return 0;
}
