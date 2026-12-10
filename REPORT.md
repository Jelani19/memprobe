# memprobe: Measuring Memory Hierarchies Across Three Processor Architectures
# Empirical Memory Hierarchy Characterization Across Heterogeneous Microarchitectures

Joshua Gordon · CS 321 · Fall 2026 · https://github.com/Jelani19/memprobe

## 1. What I measured and how

Modern superscalar processors bridge the multi-order-of-magnitude performance discrepancy between instruction execution units and off-chip main memory through deeply nested, hierarchical caching subsystems. This report presents an empirical characterization of memory hierarchy geometry and access latencies across three distinct target platforms: an enterprise `x86_64` cloud server (Intel Xeon Platinum 8573C), an enterprise ARM64 cloud server (ARM Neoverse-N2), and a consumer-derived ARM64 virtualized Unix host (Apple Silicon).

The experimental harness, implemented in `memprobe`, executes two foundational benchmark routines designed to probe distinct physical attributes of the memory hierarchy:

- **Cache Line Stride Sweep (`line`):** A fixed working-set buffer (268,435,456 bytes / 256 MiB, guaranteed to exceed on-chip cache capacities) is traversed using variable stride granularities across powers of two: 8, 16, 32, 64, 128, 256, 512, and 1,024 bytes. By sweeping the access stride across a constant total traversal count, this probe measures how memory subsystem performance responds to spatial locality degradation, pinpointing the hardware cache line allocation boundary and prefetch trigger thresholds recorded in `line.csv`.
- **Working-Set Hierarchy Sweep (`levels`):** Evaluates access latency across 60 logarithmically spaced buffer capacities ranging from 1,024 bytes (1 KiB) up to 268,435,456 bytes (256 MiB). This logarithmic ramp isolates capacity boundaries (knees) corresponding to level-1 data (L1d), level-2 (L2), and level-3 (L3) caches, culminating in off-chip dynamic random-access memory (DRAM) saturation, as committed to `levels.csv`.

### Defeating Speculative and Parallel Execution via Sattolo Pointer Chasing

Accurate measurement of raw nanosecond-scale hardware access latency requires that every memory load operation be executed strictly sequentially. Modern high-performance cores incorporate deep out-of-order execution windows, aggressive speculative load pipelines, and sophisticated hardware prefetchers (stream, spatial, and stride engines). If memory accesses follow a predictable linear or strided sequence, prefetch logic initiates spatial buffer requests cycles in advance, masking cache miss penalties and reporting synthetic throughput rather than physical access latency.

To eliminate spatial and temporal predictability, `memprobe` constructs a randomized pointer chain within the allocated array using Sattolo's algorithm (Sattolo, 1986). Sattolo's algorithm is an unbiased variation of the Fisher-Yates shuffle that generates a cyclic permutation consisting of exactly one single cycle of length $N$ covering all $N$ elements. By enforcing the loop invariant $0 \le j < i$ for an array shrinking from index $N - 1$ down to $1$, the algorithm guarantees that no sub-cycles or fixed points ($j \ne i$) are formed. Every allocated node points to exactly one unvisited node, forming an unbroken Hamiltonian cycle that traverses all $N$ memory offsets before returning to the origin.

At runtime, the benchmarking kernel dereferences this cyclic graph via a single-pointer traversal loop:

```c
void *curr = base_ptr;
for (size_t i = 0; i < iterations; i++) {
    curr = *(void **)curr;
    asm volatile("" : "+r"(curr) :: "memory");
}




