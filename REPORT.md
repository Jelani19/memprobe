# memprobe: Measuring Memory Hierarchies Across Three Processor Architectures
Joshua Gordon · CS 321 · Fall 2026 · https://github.com/Jelani19/memprobe

## 1. What I measured and how

I ran two pointer-chasing microbenchmarks (`line` and `levels`) from `memprobe` to isolate hardware cache geometry and access latency without help from out-of-order execution or hardware stream prefetchers:

- **Stride sweep (`line.csv`):** Traverses a fixed 268,435,456-byte (256 MiB) working set across power-of-two strides (`8`, `16`, `32`, `64`, `128`, `256`, `512`, and `1,024` bytes) to observe how spatial locality and cache-line fills affect per-access latency.
- **Working-set sweep (`levels.csv`):** Traverses 60 logarithmically spaced working sets from `1,024` bytes (1 KiB) up to `268,435,456` bytes (256 MiB) to identify L1d, L2, and L3 capacity knees and off-chip DRAM latency.

To defeat speculative loads, instruction-level parallelism (ILP), and hardware stride/stream prefetchers, the pointer array is shuffled using **Sattolo's algorithm** (`0 <= j < i`), which constructs a single Hamiltonian cycle of length $N$ visiting every node once before returning to the start. Each loop step (`curr = *(void **)curr;`) enforces a strict Read-After-Write data dependency, guarded by an `asm volatile("" : "+r"(curr) :: "memory")` barrier so the compiler cannot unroll, hoist, or eliminate loads.

I take the **minimum** latency across repetitions/runs rather than the arithmetic mean because physical cache latency is bounded below by the silicon critical path (tag lookup + array access), whereas OS context switches, hypervisor interrupts, and background contention only add positive latency spikes (creating a right-skewed distribution). In total, I collected **5 GitHub Actions workflow runs** across December 9–10, 2026 UTC, with the committed `data/<arch>/` baselines (`line.csv`, `levels.csv`, and `machine.txt`) recorded on **2026-12-10T03:07:39Z** (Run #11, commit `c7e1dc352a23ff7dece55b6d127cbc952430508c`).

## 2. Results

### `x86_64-linux` (Intel Xeon Platinum 8573C)

![x86_64-linux memory hierarchy](figures/x86_64-linux.png)

From `data/x86_64-linux/machine.txt`, the runner uses an Intel Xeon Platinum 8573C (`nproc=4`, 64 B cache line, 49,152 B L1d, 2,097,152 B L2 OS cache view, 272,629,760 B L3 OS cache view):

- **Working-set sweep (`levels.csv`):** Latency holds flat between `1.6228 ns` (`4,882 B`, `4.0570` cycles) and `1.6481 ns` (`14,895 B`) up to `45,452 B` (`1.6269 ns`), then jumps to `5.1739 ns` (`12.9349` cycles) at `56,815 B`, marking the 48 KiB (`49,152 B`) L1d knee. The L2 plateau stays near `5.1739–5.2205 ns` through `338,635 B`, climbs through `1,291,785 B` (`7.2308 ns`) and `1,614,731 B` (`8.8933 ns`), and steps sharply to `15.7815 ns` at `2,018,413 B` (2 MiB L2 knee). Across `3,942,212 B` to `29,371,762 B`, latency forms an L3 plateau of `33.8274–42.4212 ns` (`84.5685–106.0530` cycles) before climbing past `45,893,377 B` (`50.2149 ns`) and `57,366,721 B` (`87.3872 ns`) to `132.5957 ns` (`331.4892` cycles) at `268,435,456 B`.
- **Stride sweep (`line.csv`):** Latency rises from `70.3317 ns` (`8 B`) and `81.1939 ns` (`32 B`) to a peak of `114.5719 ns` at `64 B`, then drops to `103.8625 ns` (`128 B`), `56.7893 ns` (`256 B`), `47.5583 ns` (`512 B`), and `44.4183 ns` (`1,024 B`).

### `arm64-linux` (ARM Neoverse-N2)

![arm64-linux memory hierarchy](figures/arm64-linux.png)

From `data/arm64-linux/machine.txt`, the runner uses an ARM Neoverse-N2 (`nproc=4`, 64 B cache line, 65,536 B L1d, 1,048,576 B L2, 134,217,728 B L3):

- **Working-set sweep (`levels.csv`):** Latency stays flat at `1.1782–1.1801 ns` (`2.9456–2.9504` cycles) from `1,024 B` through `56,815 B` (`1.1798 ns`), steps through `71,018 B` (`2.2327 ns`) to `88,772 B` (`4.0836 ns` / `10.2089` cycles) at the 64 KiB (`65,536 B`) L1d knee, and holds `4.0061–4.5106 ns` through `529,116 B`. It then breaks across `826,743 B` (`6.9451 ns`) to `1,033,428 B` (`11.1219 ns` / `27.8047` cycles) and `1,291,785 B` (`15.8880 ns`) at the 1 MiB L2 boundary, scales across `1,614,731–7,699,632 B` (`20.1896–40.6316 ns`), steps at `9,624,540 B` (`67.5499 ns`) and `12,030,675 B` (`118.4476 ns`), and reaches `134.0415–142.8725 ns` (`335.1037–357.1812` cycles) from `23,497,410 B` to `268,435,456 B`.
- **Stride sweep (`line.csv`):** Latency stays elevated from `8 B` (`132.3176 ns`) through `256 B` (`135.8951 ns`), peaking at `137.5794 ns` at `64 B`, before dropping to `72.4324 ns` (`512 B`) and `44.1409 ns` (`1,024 B`).

### `arm64-apple` (Apple Silicon)

![arm64-apple memory hierarchy](figures/arm64-apple.png)

From `data/arm64-apple/machine.txt`, the macOS runner reports Apple Silicon (`nproc=3`, 128 B cache line via `hw.cachelinesize: 128`, 131,072 B L1d, 12,582,912 B shared L2, and `0` for L3+ cache sizes):

- **Working-set sweep (`levels.csv`):** Latency records the lowest L1d floor at `1.0250–1.2460 ns` (`2.5625–3.1150` cycles) up to `110,965 B` (`1.2460 ns`), stepping across `138,706 B` (`2.5625 ns`) and `173,382 B` (`5.5730 ns` / `13.9325` cycles) at the 128 KiB (`131,072 B`) L1d knee. The L2 plateau holds at `6.2045–7.1180 ns` (`15.5112–17.7950` cycles) from `216,727 B` to `2,523,016 B`, then jumps sharply to `20.6590 ns` (`3,153,770 B`), `28.4705 ns` (`3,942,212 B`), and `74.0685 ns` (`4,927,765 B`). Beyond `7.70 MB`, latency sits at `97.2595–148.7582 ns` and peaks at `184.0629 ns` (`460.1573` cycles) at `268,435,456 B`.
- **Stride sweep (`line.csv`):** Latency climbs from `112.8823 ns` (`8 B`) to `143.3292 ns` (`16 B`), `143.9608 ns` (`32 B`), and `152.0193 ns` (`64 B`), remaining elevated across `128–1,024 B` (`133.0455–151.3615 ns`).

### Comparison

| Architecture | Line size | First knee | Fastest | Slowest |
| :--- | :--- | :--- | :--- | :--- |
| `x86_64-linux` | 64 B | 45,452 B to 56,815 B | 1.6228 ns | 132.5957 ns |
| `arm64-linux` | 64 B | 56,815 B to 88,772 B | 1.1782 ns | 142.8725 ns |
| `arm64-apple` | 128 B | 110,965 B to 173,382 B | 1.0250 ns | 184.0629 ns |

## 3. Comparison

- **Which hierarchy is deeper:** `x86_64-linux` and `arm64-linux` have deeper three-level CPU cache hierarchies (private L1d, private L2, plus large shared L3 caches of 260 MiB and 128 MiB). By contrast, `arm64-apple` exposes a two-level CPU cache hierarchy (128 KiB L1d + 12 MiB shared L2) with no traditional CPU L3 cache (`hw.cachesize` entries after L2 are `0`), transitioning directly to main memory once L2 overflows.
- **Lowest latency at each level:**
  - **L1d:** `arm64-apple` is fastest (`1.0250 ns`), ahead of `arm64-linux` (`1.1782 ns`) and `x86_64-linux` (`1.6228 ns`).
  - **L2:** `arm64-linux` is fastest (`4.0061–4.5106 ns`), followed by `x86_64-linux` (`5.1739–5.2205 ns`) and `arm64-apple` (`6.2045–7.1180 ns`).
  - **L3 / mid-tier (4–30 MiB):** `arm64-linux` (`20.1896–40.6316 ns` up to `7.70 MB`) and `x86_64-linux` (`33.8274–42.4212 ns` across `3.94–29.37 MB`) stay on-die in L3, whereas `arm64-apple` has already spilled to `74.0685–130.4015 ns`.
  - **DRAM (256 MiB):** `x86_64-linux` has the lowest 256 MiB latency (`132.5957 ns`), followed by `arm64-linux` (`142.8725 ns`) and `arm64-apple` (`184.0629 ns`).
- **Genuine design decisions vs. noise:** Three structural differences reflect intentional microarchitectural design rather than run-to-run noise:
  1. **Wide L1d + 128 B lines vs. deep L3:** Apple Silicon trades away an L3 cache in favor of a 128 KiB L1d (`2–2.7×` larger than the server cores) and 128 B cache lines (`2×` wider), maximizing single-thread IPC and spatial bandwidth for cache-resident workloads, while Xeon and Neoverse-N2 invest silicon area in 128–260 MiB shared L3 slices to keep multi-megabyte server working sets on-die.
  2. **Private vs. shared L2 latency:** Xeon and Neoverse-N2 achieve lower L2 latency (`4.01–5.22 ns`) using private per-core L2 arrays, whereas Apple Silicon's `6.20–7.12 ns` L2 reflects arbitration across a shared 12 MiB cluster L2 (`cpusperl2: 3`).
  3. **Stride prefetcher cutoff (`line.csv`):** Xeon (`64 B` peak dropping to `44.4183 ns` at `1,024 B`) and Neoverse-N2 (`8–256 B` plateau dropping to `44.1409 ns` at `1,024 B`) show clear stride-cutoff behavior, whereas Apple Silicon stays high (`133.0455–152.0193 ns`) across `16–1,024 B` due to its 128 B line granularity and conservative prefetching on randomized pointer streams.

## 4. Average memory access time

Following Null & Lobur (§6.4), recursive Average Memory Access Time is:

$$\text{AMAT} = T_{L1} + (1 - h_{L1}) \Big(T_{L2} + (1 - h_{L2}) \big(T_{L3} + (1 - h_{L3}) \, T_{\text{DRAM}}\big)\Big)$$

For `arm64-apple` (no CPU L3), this reduces to:

$$\text{AMAT}_{\text{Apple}} = T_{L1} + (1 - h_{L1}) \Big(T_{L2} + (1 - h_{L2}) \, T_{\text{DRAM}}\Big)$$

### Baseline Calculation

Assuming local hit rates of **$h_{L1} = 95\%$** (miss rate $0.05$), **$h_{L2} = 80\%$** (local miss rate $0.20$), and **$h_{L3} = 80\%$** (local miss rate $0.20$), using the representative tier latencies from Section 2 (`x86_64-linux`: $T_{L1}=1.6228$, $T_{L2}=5.1739$, $T_{L3}=33.8274$, $T_{\text{DRAM}}=132.5957\text{ ns}$; `arm64-linux`: $T_{L1}=1.1782$, $T_{L2}=4.0061$, $T_{L3}=20.1896$, $T_{\text{DRAM}}=142.8725\text{ ns}$; `arm64-apple`: $T_{L1}=1.0250$, $T_{L2}=6.2045$, $T_{\text{DRAM}}=184.0629\text{ ns}$):

- **`x86_64-linux`:**
  $$\text{AMAT} = 1.6228 + 0.05 \times \big(5.1739 + 0.20 \times (33.8274 + 0.20 \times 132.5957)\big) = 1.6228 + 0.05 \times 17.2432 = \mathbf{2.4850\text{ ns}}$$
- **`arm64-linux`:**
  $$\text{AMAT} = 1.1782 + 0.05 \times \big(4.0061 + 0.20 \times (20.1896 + 0.20 \times 142.8725)\big) = 1.1782 + 0.05 \times 13.7589 = \mathbf{1.8661\text{ ns}}$$
- **`arm64-apple`:**
  $$\text{AMAT} = 1.0250 + 0.05 \times \big(6.2045 + 0.20 \times 184.0629\big) = 1.0250 + 0.05 \times 43.0171 = \mathbf{3.1759\text{ ns}}$$

### Sensitivity to Hit-Rate Assumptions

| Hit-Rate Assumption ($h_{L1} / h_{L2} / h_{L3}$) | `x86_64-linux` AMAT | `arm64-linux` AMAT | `arm64-apple` AMAT |
| :--- | :--- | :--- | :--- |
| High locality (`98% / 90% / 90%`) | 1.8470 ns | 1.3557 ns | 1.5173 ns |
| Baseline (`95% / 80% / 80%`) | 2.4850 ns | 1.8661 ns | 3.1759 ns |
| Degraded L2 (`95% / 65% / 80%`) | 2.9376 ns | 2.2282 ns | 5.5564 ns |
| Stressed locality (`90% / 65% / 75%`) | 4.3547 ns | 3.3854 ns | 10.0877 ns |

AMAT is highly sensitive to both $h_{L1}$ and $h_{L2}$ because DRAM latency is more than $100\times$ larger than L1 hit time. At `98% / 90%`, `arm64-apple` (`1.5173 ns`) beats `x86_64-linux` (`1.8470 ns`) thanks to its `1.0250 ns` L1d. However, dropping $h_{L1}$ to `90%` and $h_{L2}$ to `65%` increases `arm64-apple` AMAT by **$6.6\times$** (`10.0877 ns`), whereas the L3 caches on `arm64-linux` (`3.3854 ns`, $2.5\times$) and `x86_64-linux` (`4.3547 ns`, $2.4\times$) cushion L2 misses before they reach DRAM.

## 5. What these measurements cannot support

Because all three runners are shared virtual machines (Microsoft VT-x hypervisor on `x86_64-linux`, virtualized ARM cloud runner on `arm64-linux`, and virtualized macOS runner on `arm64-apple`), the shaded multi-run dispersion bands on the plots distinguish three levels of evidentiary confidence:

- **Solid conclusions (narrow, non-overlapping shaded bands):**
  - The **L1d capacity knees** at 48 KiB (`x86_64-linux`), 64 KiB (`arm64-linux`), and 128 KiB (`arm64-apple`), as well as the **private L2 knees** at 2 MiB (Xeon) and 1 MiB (Neoverse-N2), sit inside tight, reproducible shaded bands and reliably reflect physical cache capacities.
  - The **presence vs. absence of an L3 plateau** (`20.19–42.42 ns` across `4–30 MiB` on Linux vs. immediate climb to `74.07–130.40 ns` on macOS) is well outside run-to-run dispersion.
- **Suggestive conclusions (widening shaded bands):**
  - **Cache line size from `line.csv` alone:** While `line.csv` peaks at `64 B` on both Linux runners, stride sweeps mix cache-line fill width with hardware prefetcher heuristics and page crossings; on `arm64-apple`, latency stays high across `128–1,024 B`, so `128 B` line width is only suggestive without `machine.txt` (`hw.cachelinesize: 128`).
  - **Early L2 spill on `arm64-apple` (`3.15–4.93 MiB`):** Although `machine.txt` reports a 12 MiB shared L2, the shaded band widens and steps up around `3.15–4.93 MiB` (`20.6590–74.0685 ns`), suggesting shared-L2 contention across the 3 vCPUs (`nproc=3`) and host hypervisor tasks rather than a smaller physical L2.
- **Conclusions requiring bare-metal hardware and PMU counters:**
  - **Separating TLB misses from raw DRAM CAS latency:** Above `16–32 MiB`, shaded bands widen noticeably because random pointer chasing across 4 KiB / 16 KiB pages overflows L1/L2 TLBs; isolating pure DRAM latency from page-walk penalties requires bare-metal `1 GiB` HugePages and hardware performance counters (`dTLB-load-misses`).
  - **Core-type pinning and uncore topology:** Virtualized runners hide physical core placement (`hw.perflevel0.name: Standard` on macOS; hypervisor vCPU scheduling on Linux), so these measurements cannot distinguish P-core vs. E-core execution or isolate NUMA/mesh hop latency without bare-metal CPU pinning and uncore PMU counters.

## 6. References

- Bryant, R. E., & O'Hallaron, D. R. (2016). *Computer Systems: A Programmer's Perspective* (3rd ed., Chapter 6). Pearson.
- Null, L., & Lobur, J. (2019). *The Essentials of Computer Organization and Architecture* (5th ed., Section 6.4). Jones & Bartlett Learning.
- Sattolo, S. (1986). An algorithm to generate a random cyclic permutation. *Information Processing Letters*, 22(6), 315–317.
- Committed repository artifacts (`Jelani19/memprobe`, Run #11, `2026-12-10T03:07:39Z`, commit `c7e1dc352a23ff7dece55b6d127cbc952430508c`): `data/x86_64-linux/{line.csv,levels.csv,machine.txt}`, `data/arm64-linux/{line.csv,levels.csv,machine.txt}`, and `data/arm64-apple/{line.csv,levels.csv,machine.txt}`.
mkdir -p figures
# Move x86_64-linux.png, arm64-linux.png, and arm64-apple.png into figures/
git status
git add REPORT.md figures/x86_64-linux.png figures/arm64-linux.png figures/arm64-apple.png
git commit -m "Add REPORT.md and architecture plots under figures/"
git push origin main
