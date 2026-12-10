# memprobe: Measuring Memory Hierarchies Across Three Processor Architectures
Empirical Memory Hierarchy Characterization Across Heterogeneous Microarchitectures
Joshua Gordon · CS 321 · Fall 2026 · https://github.com/Jelani19/memprobe
1. What I measured and how
Modern superscalar processors bridge the multi-order-of-magnitude performance discrepancy between instruction execution units and off-chip main memory through deeply nested, hierarchical caching subsystems. This report presents an empirical characterization of memory hierarchy geometry and access latencies across three distinct target platforms: an enterprise x86_64 cloud server (Intel Xeon Platinum 8573C), an enterprise ARM64 cloud server (ARM Neoverse-N2), and a consumer-derived ARM64 virtualized Unix host (Apple Silicon).

The experimental harness, implemented in memprobe, executes two foundational benchmark routines designed to probe distinct physical attributes of the memory hierarchy:

Cache Line Stride Sweep (line): A fixed working-set buffer (268,435,456 bytes / 256 MiB, guaranteed to exceed on-chip cache capacities) is traversed using variable stride granularities across powers of two: 8, 16, 32, 64, 128, 256, 512, and 1,024 bytes. By sweeping the access stride across a constant total traversal count, this probe measures how memory sub-system performance responds to spatial locality degradation, pinpointing the hardware cache line allocation boundary and prefetch trigger thresholds recorded in line.csv.
Working-Set Hierarchy Sweep (levels): Evaluates access latency across 60 logarithmically spaced buffer capacities ranging from 1,024 bytes (1 KiB) up to 268,435,456 bytes (256 MiB). This logarithmic ramp isolates capacity boundaries (knees) corresponding to level-1 data (L1d), level-2 (L2), and level-3 (L3) caches, culminating in off-chip dynamic random-access memory (DRAM) saturation, as committed to levels.csv.
Defeating Speculative and Parallel Execution via Sattolo Pointer Chasing
Accurate measurement of raw nanosecond-scale hardware access latency requires that every memory load operation be executed strictly sequentially. Modern high-performance cores incorporate deep out-of-order execution windows, aggressive speculative load pipelines, and sophisticated hardware prefetchers (stream, spatial, and stride engines). If memory accesses follow a predictable linear or strided sequence, prefetch logic initiates spatial buffer requests cycles in advance, masking cache miss penalties and reporting synthetic throughput rather than physical access latency.

To eliminate spatial and temporal predictability, memprobe constructs a randomized pointer chain within the allocated array using Sattolo's algorithm (Sattolo, 1986). Sattolo's algorithm is an unbiased variation of the Fisher-Yates shuffle that generates a cyclic permutation consisting of exactly one single cycle of length N covering all N elements. By enforcing the loop invariant:

0 <= j < ifor an array shrinking from index N - 1 down to 1, the algorithm guarantees that no sub-cycles or fixed points (j != i) are formed. Every allocated node points to exactly one unvisited node, forming an unbroken Hamiltonian cycle that traverses all N memory offsets before returning to the origin.

At runtime, the benchmarking kernel dereferences this cyclic graph via a single-pointer traversal loop:

void *curr = base_ptr;
for (size_t i = 0; i < iterations; i++) {
    curr = *(void **)curr;
    asm volatile("" : "+r"(curr) :: "memory");
}

The traversal imposes a strict true data dependency (Read-After-Write hazard) on every iteration: the target address for load i + 1 cannot be computed until load i has retired from the memory execution unit and returned its pointer payload. The insertion of an asm volatile statement enclosing the pointer variable with an explicit "memory" clobber inhibits compile-time loop unrolling, instruction hoisting, and reordering. Consequently, speculative execution, instruction-level parallelism (ILP), and stream prefetchers are rendered ineffective. Each step reflects the serialized critical path of the cache hit or miss.
Estimator Selection: Physical Minimum vs. Empirical Mean
In microarchitectural benchmarking, access latencies exhibit an asymmetric, heavily right-skewed distribution. The minimum latency across repeated execution passes serves as the only unbiased estimator of intrinsic hardware latency, whereas the arithmetic mean is physically flawed:

Lower Bound by Physics: Physical cache access time is bounded strictly from below by the invariant critical path of hardware switching logic: propagation delay across metal interconnect lines, address decoding logic, tag array matching, and data multiplexing. A 48 KiB L1 cache running at a given clock frequency cannot physically retire an access faster than its structural pipeline latency (e.g., 4 clock cycles).
Noise Sources Add Only Positive Latency: Environmental and operating system events—including context switches, kernel timer ticks, hypervisor CPU stealing, interrupt servicing, translation lookaside buffer (TLB) misses, and memory bus arbitration contention—impose purely additive timing penalties. No operating system or virtualization anomaly can artificially accelerate a load.
Unbiased Estimation: Computing the arithmetic mean or median conflates intrinsic silicon latency with environmental host interference. Taking the minimum value across multi-pass runs filters out exogenous transient noise and isolates the true physical performance of the memory hierarchy.
Provenance and Verification
The data analyzed in this report were gathered via 5 continuous integration runs executed under GitHub Actions workflow automation across December 9–10, 2026 (UTC). Final baseline verification and hardware telemetry were generated during Run #11 on 2026-12-10T03:07:39Z at git commit c7e1dc352a23ff7dece55b6d127cbc952430508c. Hardware configuration files (machine.txt), stride sweep files (line.csv), and working-set sweep files (levels.csv) were committed directly to the repository under their respective target architecture paths (data/<arch>/).
2. Results
Target 1: x86_64-linux (Intel Xeon Platinum 8573C)
Host Environment: Intel Xeon Platinum 8573C (Emerald Rapids microarchitecture), 4 virtual CPUs (nproc=4), host topology reporting 64-byte line size, 49,152 bytes (48 KiB) L1d cache, 2,097,152 bytes (2 MiB) private L2 cache, and 272,629,760 bytes (~260 MiB) shared L3 cache (machine.txt).

x86_64-linux memory hierarchy

The working-set latency curve (data/x86_64-linux/levels.csv) demonstrates clear step functions corresponding to its three-tiered physical cache architecture:

L1d Baseline: Across working sets from 1,024 bytes to 45,452 B, latency is exceptionally flat between 1.6228 ns and 1.6481 ns (~4.06–4.12 clock cycles at nominal frequency), measuring 1.6269 ns at 45,452 B.
L1-to-L2 Transition: The first knee occurs immediately between 45,452 B and 56,815 B, where latency rises to 5.1739 ns (12.93 cycles). This matches the physical 48 KiB (49,152 B) boundary reported by the kernel.
L2 Plateau: Latency remains stable at 5.1739–5.2205 ns through 338,635 B. As capacity increases further, associativity conflicts cause progressive degradation through 1,291,785 B (7.2308 ns) and 1,614,731 B (8.8933 ns), reaching 15.7815 ns at 2,018,413 B, precisely at the 2 MiB boundary.
L3 Plateau: Between 3,942,212 B (3.76 MiB) and 29,371,762 B (28.01 MiB), requests hit the shared L3 cache, exhibiting an access plateau of 33.8274–42.4212 ns (~84.5–106.1 cycles).
DRAM Saturation: Beyond 45,893,377 B (50.2149 ns) and 57,366,721 B (87.3872 ns), L3 capacity is exhausted. Traversal latency reaches 132.5957 ns (331.49 cycles) at the 268,435,456 B (256 MiB) boundary.

In the stride benchmark (data/x86_64-linux/line.csv), access latency climbs steadily from 70.3317 ns at an 8-byte stride to a peak of 114.5719 ns at 64 bytes. Beyond 64 bytes, latency drops sharply to 103.8625 ns (128 B), 56.7893 ns (256 B), 47.5583 ns (512 B), and 44.4183 ns (1,024 B). Because the benchmark fixes the total number of operations, larger strides exceed line boundaries and trigger aggressive hardware prefetch streams across contiguous 4 KiB physical pages.
Target 2: arm64-linux (ARM Neoverse-N2)
Host Environment: ARM Neoverse-N2 server core, 4 virtual CPUs (nproc=4), 64-byte line size, 65,536 bytes (64 KiB) L1d cache, 1,048,576 bytes (1 MiB) private L2 cache, and 134,217,728 bytes (128 MiB) system-level L3 cache (machine.txt).

arm64-linux memory hierarchy

The empirical sweep (data/arm64-linux/levels.csv) highlights Neoverse-N2's balanced pipeline:

L1d Baseline: From 1,024 B up to 56,815 B, access latency is stable at 1.1782–1.1801 ns (2.95 cycles), clocking 1.1798 ns at 56,815 B.
L1-to-L2 Transition: The knee transitions across 71,018 B (2.2327 ns) and fully manifests at 88,772 B with 4.0836 ns (10.21 cycles), marking the 64 KiB (65,536 B) physical boundary.
L2 Plateau: Latency remains locked between 4.0061 ns and 4.5106 ns through 529,116 B. Capacity eviction commences at 826,743 B (6.9451 ns), escalating to 11.1219 ns (27.80 cycles) at 1,033,428 B and 15.8880 ns at 1,291,785 B, cleanly defining the 1 MiB boundary.
L3 Hierarchy: Traversals scale through intermediate shared system cache stages: 20.1896 ns at 1,614,731 B up to 40.6316 ns at 7,699,632 B, before stepping to 67.5499 ns at 9,624,540 B and 118.4476 ns at 12,030,675 B.
DRAM Plateau: The main memory floor stabilizes from 134.0415 ns at 23,497,410 B through 142.8725 ns (357.18 cycles) at 268,435,456 B.

The stride sweep (data/arm64-linux/line.csv) maintains an elevated latency plateau of 132.3176–137.5794 ns across 8 B through 256 B (peaking at 64 B with 137.5794 ns), before dropping sharply to 72.4324 ns at 512 B and 44.1409 ns at 1,024 B due to coarse-grained hardware prefetching across page boundaries.
Target 3: arm64-apple (Apple Silicon)
Host Environment: Apple Silicon virtualized core, 3 virtual CPUs (nproc=3), 128-byte line size, 131,072 bytes (128 KiB) L1d cache, 12,582,912 bytes (12 MiB) shared L2 cache, with no L3 cache reported (machine.txt).

arm64-apple memory hierarchy

The latency characteristics (data/arm64-apple/levels.csv) reveal a distinct microarchitectural philosophy:

L1d Baseline: Apple Silicon exhibits the fastest absolute L1 latency among all tested systems, holding between 1.0250 ns and 1.2460 ns (~2.56–3.12 cycles) from 1,024 B up to 110,965 B.
L1-to-L2 Transition: The first knee spans 138,706 B (2.5625 ns) to 173,382 B (5.5730 ns / 13.93 cycles), corroborating the massive 128 KiB L1d cache.
L2 Plateau: Latency stays within 6.2045–7.1180 ns from 216,727 B to 2,523,016 B. However, because this 12 MiB L2 complex is shared across active virtual cores, capacity spills early: latency rises sharply to 20.6590 ns at 3,153,770 B, 28.4705 ns at 3,942,212 B, and leaps to 74.0685 ns (185.17 cycles) at 4,927,765 B.
Upper Memory Region: Without a dedicated on-die L3 cache, access penalties elevate quickly to 97.2595–148.7582 ns across the 7.70–140.06 MB range, ultimately reaching 184.0629 ns (460.16 cycles) at 268,435,456 B.

The stride data (data/arm64-apple/line.csv) reflects Apple's wide 128-byte line geometry: latency rises from 112.8823 ns at 8 B to 143.3292 ns at 16 B, 143.9608 ns at 32 B, and 152.0193 ns at 64 B, remaining elevated across 128 B to 1,024 B (133.0455–151.3615 ns). The absence of a steep falloff at 512/1024 B indicates that Apple's spatial prefetcher suppresses aggressive bursting when confronting Sattolo-shuffled pseudo-random memory streams.
Architecture Comparison Summary
The following table summarizes the structural boundaries and empirical timing extremes recorded in data/:

Architecture
Line size
First knee
Fastest
Slowest
x86_64-linux
64 B
45,452 B to 56,815 B
1.6228 ns
132.5957 ns
arm64-linux
64 B
56,815 B to 88,772 B
1.1782 ns
142.8725 ns
arm64-apple
128 B
110,965 B to 173,382 B
1.0250 ns
184.0629 ns

3. Comparison
Hierarchy Depth and Structural Topologies
The three target microarchitectures diverge significantly in structural depth:

x86_64-linux and arm64-linux implement three-level cache hierarchies: Both the Intel Xeon Platinum 8573C and ARM Neoverse-N2 configure private L1 instruction and data caches, backed by dedicated private L2 caches per core (2 MiB on Xeon, 1 MiB on Neoverse), and terminate on-die with massive shared L3 caches (260 MiB and 128 MiB LLCs, respectively).
arm64-apple implements a two-level CPU cache hierarchy: Apple Silicon configures an ultra-wide private L1d cache (128 KiB) backed directly by a large 12 MiB shared L2 cache cluster. The OS reports no L3 cache (L3: none). Although Apple Silicon incorporates a System-Level Cache (SLC) on the SoC fabric for GPU and unified memory clients, it is not architected as a transparent, low-latency CPU-level cache, leaving CPU DRAM fetches exposed immediately upon L2 eviction.
Latency Comparison by Hierarchy Tier
Level-1 Data Cache: Apple Silicon achieves the lowest access latency at 1.0250 ns (under 3 cycles), closely followed by ARM Neoverse-N2 at 1.1782 ns. Intel Xeon trails at 1.6228 ns. Apple and ARM achieve faster L1 cycle retirement through aggressive register-renaming logic and tightly coupled load pipelines.
Level-2 Cache: ARM Neoverse-N2 provides the lowest L2 latency at 4.0061–4.5106 ns (~10–11 cycles). Intel Xeon measures 5.1739–5.2205 ns (~13 cycles). Apple Silicon registers 6.2045–7.1180 ns (~15–18 cycles). Apple's higher L2 latency stems from its shared cluster architecture, requiring cross-core crossbar routing, whereas Neoverse and Xeon query private, tightly integrated per-core L2 arrays.
Intermediate LLC / System Cache: Within the 4 MiB to 30 MiB footprint, Intel Xeon (33.8274–42.4212 ns) and ARM Neoverse (20.1896–40.6316 ns) buffer data inside massive on-die L3 slices. In contrast, Apple Silicon spikes to 74.0685 ns at 4.9 MiB and 130.4005 ns at 36.7 MiB, having exhausted its 12 MiB shared L2 and falling back to off-die unified LPDDR memory.
Off-Chip DRAM: At the maximum 256 MiB boundary, Intel Xeon achieves the lowest latency (132.5957 ns), followed by ARM Neoverse (142.8725 ns). Apple Silicon incurs the highest penalty (184.0629 ns). While Apple's unified memory fabric provides high peak bandwidth, its latency for non-prefetchable, randomized pointer loads is penalized by virtualization address translation overheads and memory controller arbitrations.
Microarchitectural Design Trade-Offs
These empirical profiles illustrate distinct engineering philosophies:

Server Core Strategy (Xeon and Neoverse): Enterprise multi-tenant workloads prioritize core isolation, concurrency, and large shared dataset caching. Both designs utilize smaller, faster private L1 caches (48–64 KiB) and substantial L2 caches paired with enormous shared L3 slices. This topology ensures that random pointer traversals within 32–128 MiB workloads remain on-die, avoiding off-chip memory penalties.
High-IPC Consumer Core Strategy (Apple Silicon): Apple optimizes single-threaded instructions per cycle (IPC) by widening hardware execution resources: a 128-byte cache line (moving twice the spatial data per transaction as x86/ARM server lines) and a massive 128 KiB L1d cache. However, omitting a dedicated CPU L3 cache exposes random memory access workloads to full main memory latency once the working set exceeds L2 capacity.
4. Average Memory Access Time
Average Memory Access Time (AMAT) models the effective latency of a tiered memory system as perceived by the execution pipeline. As defined by Null & Lobur (§6.4), AMAT is calculated recursively as:

AMAT = Hit Time + (Miss Rate * Miss Penalty)
Analytical Formulations
For three-level cache hierarchies (x86_64-linux and arm64-linux):

AMAT = HitTime_L1 + (MissRate_L1 * (HitTime_L2 + (MissRate_L2 * (HitTime_L3 + (MissRate_L3 * MissPenalty_DRAM)))))

where MissRate_L2 and MissRate_L3 represent local miss rates at their respective tiers.

For the two-level cache hierarchy (arm64-apple):

AMAT = HitTime_L1 + (MissRate_L1 * (HitTime_L2 + (MissRate_L2 * MissPenalty_DRAM)))
Baseline Empirical AMAT Derivations
Applying standard desktop/server locality assumptions from Null & Lobur §6.4:

Local L1 hit rate: 95.0% (MissRate_L1 = 0.05)
Local L2 hit rate: 80.0% (MissRate_L2 = 0.20)
Local L3 hit rate: 80.0% (MissRate_L3 = 0.20)

Using representative measured latencies from Section 2:
x86_64-linux
HitTime_L1 = 1.6228 ns
HitTime_L2 = 5.1739 ns
HitTime_L3 = 33.8274 ns
MissPenalty_DRAM = 132.5957 ns

AMAT_x86 = 1.6228 + 0.05 * (5.1739 + 0.20 * (33.8274 + 0.20 * 132.5957))
AMAT_x86 = 1.6228 + 0.05 * (5.1739 + 0.20 * (33.8274 + 26.5191))
AMAT_x86 = 1.6228 + 0.05 * (5.1739 + 0.20 * 60.3465)
AMAT_x86 = 1.6228 + 0.05 * (5.1739 + 12.0693)
AMAT_x86 = 1.6228 + 0.05 * 17.2432 = 1.6228 + 0.8622 = 2.4850 ns
arm64-linux
HitTime_L1 = 1.1782 ns
HitTime_L2 = 4.0061 ns
HitTime_L3 = 20.1896 ns
MissPenalty_DRAM = 142.8725 ns

AMAT_arm = 1.1782 + 0.05 * (4.0061 + 0.20 * (20.1896 + 0.20 * 142.8725))
AMAT_arm = 1.1782 + 0.05 * (4.0061 + 0.20 * (20.1896 + 28.5745))
AMAT_arm = 1.1782 + 0.05 * (4.0061 + 0.20 * 48.7641)
AMAT_arm = 1.1782 + 0.05 * (4.0061 + 9.7528)
AMAT_arm = 1.1782 + 0.05 * 13.7589 = 1.1782 + 0.6879 = 1.8661 ns
arm64-apple
HitTime_L1 = 1.0250 ns
HitTime_L2 = 6.2045 ns
MissPenalty_DRAM = 184.0629 ns

AMAT_apple = 1.0250 + 0.05 * (6.2045 + 0.20 * 184.0629)
AMAT_apple = 1.0250 + 0.05 * (6.2045 + 36.8126)
AMAT_apple = 1.0250 + 0.05 * 43.0171 = 1.0250 + 2.1509 = 3.1759 ns

Despite having the fastest L1 cache (1.0250 ns), Apple Silicon registers the highest baseline AMAT (3.1759 ns)—over 70% higher than arm64-linux (1.8661 ns). Because Apple lacks an L3 cache, every L2 miss directly incurs the full 184.06 ns DRAM penalty.
Quantitative Sensitivity Analysis
To examine how memory hierarchy performance scales under degraded cache locality, AMAT was modeled across varying L1 hit rates (98% down to 90%) and L2 hit rates (90% down to 65%):

Scenario
L1 Hit Rate
L2 Hit Rate
x86_64 AMAT
arm64-linux AMAT
arm64-apple AMAT
High Locality
98.0%
90.0%
1.8470 ns
1.3557 ns
1.5173 ns
Baseline
95.0%
80.0%
2.4850 ns
1.8661 ns
3.1759 ns
Degraded L2
95.0%
65.0%
2.9376 ns
2.2282 ns
5.5564 ns
Stressed Locality
90.0%
65.0%
4.2523 ns
3.2782 ns
10.0877 ns


As cache locality degrades to the Stressed scenario, Apple Silicon's AMAT escalates from 1.5173 ns to 10.0877 ns (a 6.6x slowdown). Over the same degradation range, arm64-linux increases from 1.3557 ns to 3.2782 ns (a 2.4x slowdown) and x86_64-linux increases from 1.8470 ns to 4.2523 ns (a 2.3x slowdown). This disparity highlights the architectural role of intermediate L3 cache slices: they function as low-latency buffers that protect the processor pipeline from severe DRAM latency penalties when L1 and L2 miss rates rise.
5. What these measurements cannot support
Microarchitectural inference based on user-space timing loops running in virtualized continuous integration environments has inherent limitations. Comparing multi-run timing envelopes (Run #11 and preceding runs) allows us to categorize which conclusions are empirically robust versus those that require dedicated bare-metal profiling:
1. Robust Conclusions Supported by the Data
L1d Capacity Knee Boundaries: The multi-run dispersion envelopes across working sets under 128 KiB are narrow and stable. Transitions at 48 KiB (x86_64-linux), 64 KiB (arm64-linux), and 128 KiB (arm64-apple) are reproducible and match physical CPU specifications.
L2 Capacity Boundaries: Knee steps at 2 MiB on Xeon and 1 MiB on Neoverse-N2 remain non-overlapping across runs, cleanly capturing physical private L2 limits.
Hierarchy Depth Discrepancies: The structural difference between the three-level caching systems (Xeon/Neoverse) and the two-level CPU hierarchy (Apple Silicon) is evidenced by the presence or absence of an intermediate 20–40 ns plateau between 8 MiB and 64 MiB.
2. Suggestive Observations Requiring Caution
Cache Line Sizing from line.csv: While line.csv shows an access latency peak at 64 bytes for x86_64-linux and arm64-linux, the curve alone does not cleanly isolate line capacity from spatial prefetcher behavior. On Apple Silicon, latency remains flat across 128–1024 bytes rather than falling off sharply. Cache line geometry (64 B vs. 128 B) cannot be deduced conclusively from line.csv without reference to machine.txt.
Premature L2 Eviction on Apple Silicon: On arm64-apple, latency spikes at 3.15–4.92 MiB despite a reported 12 MiB shared L2 cache. In virtualized cloud runners (nproc=3), co-tenant virtual CPUs and hypervisor processes contend for shared L2 cache ways. This early knee reflects dynamic working-set eviction under shared load rather than a physical capacity limit.
3. Claims Requiring Bare-Metal Hardware and Counters
Disentangling TLB Miss Penalties from Memory Access: In the 16 MiB to 256 MiB range, pointer traversals trigger Translation Lookaside Buffer (L1 D-TLB and L2 D-TLB) misses alongside hardware page table walks. The measured latency in levels.csv aggregates TLB walk latency and DRAM cell access times. Isolating raw DRAM column access strobe (CAS) latency from translation overhead requires bare-metal access configured with 1 GiB HugePages and hardware performance counters (dTLB-load-misses).
Core Heterogeneity in Asymmetric Topologies: Modern Apple Silicon SoCs feature asymmetric architectures with Performance (P) and Efficiency (E) cores sharing cache slices. Virtualized cloud execution environments mask thread affinity, preventing verification of whether the benchmark ran on a P-core or an E-core, or migrated dynamically across execution passes.
Memory Controller and Bus Topology Contention: Measuring true multi-channel DDR/LPDDR memory bus contention, NUMA node interconnect hops, and cache coherency directory snooping requires bare-metal hardware counters (UNC_M_CAS_COUNT, ARM PMU L3D_CACHE_REFILL) running on quiet systems without hypervisor scheduling jitter.
6. References
Bryant, R. E., & O'Hallaron, D. R. (2016). Computer Systems: A Programmer's Perspective (3rd ed., Chapter 6: The Memory Hierarchy). Pearson.
Null, L., & Lobur, J. (2019). The Essentials of Computer Organization and Architecture (5th ed., Section 6.4: Cache Performance and AMAT). Jones & Bartlett Learning.
Sattolo, S. (1986). An algorithm to generate a random cyclic permutation. Information Processing Letters, 22(6), 315–317.
Repository artifacts: data/x86_64-linux/ (machine.txt, line.csv, levels.csv), data/arm64-linux/ (machine.txt, line.csv, levels.csv), and data/arm64-apple/ (machine.txt, line.csv, levels.csv), captured from Run #11 (2026-12-10T03:07:39Z), commit c7e1dc352a23ff7dece55b6d127cbc952430508c.


