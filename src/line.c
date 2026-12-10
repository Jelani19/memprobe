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
#define _POSIX_C_SOURCE 200809L
#include "memprobe.h"
#include <stdlib.h>

#define LINE_BUF_BYTES (256u * 1024u * 1024u) /* 256 MiB: larger than LLC */
#define LINE_MIN_ACCESSES 2000000u

int cmd_line(const char *csv_path) {
    FILE *csv = open_csv(csv_path, "stride_bytes,ns_per_access,reps");
    if (csv_path && !csv) {
        return 1;
    }

    size_t buf_size = LINE_BUF_BYTES;
    void *buf = NULL;
    if (posix_memalign(&buf, 4096, buf_size) != 0 || !buf) {
        if (csv) {
            fclose(csv);
        }
        return 1;
    }

    for (size_t stride = 4; stride <= 1024; stride <<= 1) {
        size_t n_nodes = buf_size / stride;
        if (n_nodes < 2) {
            continue;
        }

        void *start = build_chain(buf, n_nodes, stride);
        if (!start) {
            free(buf);
            if (csv) {
                fclose(csv);
            }
            return 1;
        }

        size_t reps = n_nodes * 4;
        if (reps < LINE_MIN_ACCESSES) {
            reps = LINE_MIN_ACCESSES;
        }

        double ns = chase_ns_per_access(start, reps);
        printf("%zu,%.4f,%zu\n", stride, ns, reps);
        if (csv) {
            fprintf(csv, "%zu,%.4f,%zu\n", stride, ns, reps);
        }
    }

    free(buf);
    if (csv) {
        fclose(csv);
    }
    return 0;
}
