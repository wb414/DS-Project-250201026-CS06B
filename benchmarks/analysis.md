# OrbitSlot — Benchmark results and comparative analysis

**Run:** 19 December 2026, Windows laptop, results_1797706684297.csv and results_1797706684297_summary.csv. All reported values come from this run, not from a simulated or separate test machine.

## Experiment validation

- 4 initial dataset sizes × 3 structures × 3 independent trials = 36 completed trials.
- 10,000 operations per trial, 360,000 matched operation results in total. Every trial finished with its original population N.
- Each trial had 2,500 exact searches, 3,500 conflict checks, 2,000 insertions and 2,000 cancellations. The exact-search hit count was 1,500 in each trial. The conflict-hit counts were 1,392, 1,886, 2,388 and 2,773 at N = 10k, 25k, 50k and 100k respectively.
- The uploaded raw and summary rows were cross-checked: all 12 summaries match the medians and observed mixed-time ranges of their three raw rows. At each N, all nine rows preserve identical full unsigned integer dataset and workload fingerprints. Unlike the earlier spreadsheet-resaved run, this raw CSV retains the exact fingerprint digits. This fresh run supersedes the earlier run; all figures and tables below use only this run.

## Mixed execution time and peak RAM

Median of three trials, using the same workload trace within each N. Lower values indicate less elapsed time or lower measured peak resident memory.

| N | Linked list (ms) | Sorted array (ms) | AVL interval tree (ms) | Linked list RAM (MB) | Sorted array RAM (MB) | AVL interval tree RAM (MB) |
|---:|---:|---:|---:|---:|---:|---:|
| 10,000 | 298.390 | 78.216 | 5.479 | 6.820 | 6.959 | 6.967 |
| 25,000 | 772.906 | 203.959 | 5.000 | 7.594 | 8.270 | 7.823 |
| 50,000 | 1,271.534 | 450.293 | 5.517 | 8.774 | 9.187 | 9.228 |
| 100,000 | 2,927.275 | 1,431.528 | 7.527 | 11.174 | 12.063 | 12.001 |

![Mixed workload execution time](plots/01_mixed_execution_time.png)

The AVL interval tree was fastest for the full mixed workload at every tested size, followed by the sorted array and then the linked list. The min–max trial ranges for the three structures are separated at each N, so the ranking also holds for all three measured repetitions. At 100,000 records the tree took 7.527 ms, compared with 1,431.528 ms and 2,927.275 ms. Dividing the median times gives a speedup of approximately 190.2× relative to the sorted array and 388.9× relative to the linked list.

The list traverses nodes to find keys or overlaps and to check duplicate keys, which becomes expensive when many records must be examined. Its conflict scan can stop early when it finds a match, so its exact running time also depends on the input. The array uses binary search and prefix maximum end values for efficient queries, but insertion and cancellation can require shifting entries and repairing the prefix index. The balanced interval tree avoids those full linear traversals or shifts and maintains its subtree maximum end values during updates. This provides logarithmic worst-case exact search, insertion, cancellation and overlap-existence query time in a valid AVL tree.

The tree's measured elapsed time is not strictly increasing with N. For example, its 25k median is below the 10k median. These are small wall times and the three observed runs vary. The changing proportions of conflict hits across sizes, timer precision, cache behavior and operating-system scheduling are potential influences; the measurements alone do not isolate their individual effects. The results are empirical evidence for this specific workload, not a proof of exact asymptotic growth.

![Peak process RAM](plots/02_peak_ram.png)

The linked list had the lowest **measured process peak RAM** at every size. At 100k, the AVL process used 12.001 MB versus the list's 11.174 MB, approximately 0.827 MB more. The sorted array used 12.063 MB. The array and tree exchange their peak-RAM median ordering across the sampled sizes, but their differences are small (about 0.008–0.446 MB). These observations do not establish a robust intrinsic memory advantage or an exact memory crossover threshold. All three structures require O(N) total structure storage. The measured RAM includes process overhead, input records, trace, temporary reference data, and sorting or capacity expansion; it is not the isolated memory used by the nodes or array entries.

## Build-time trade-off

| N | Linked list (ms) | Sorted array (ms) | AVL interval tree (ms) |
|---:|---:|---:|---:|
| 10,000 | 1.193 | 1.573 | 3.232 |
| 25,000 | 2.004 | 5.046 | 9.651 |
| 50,000 | 3.614 | 9.702 | 23.837 |
| 100,000 | 9.263 | 21.748 | 60.204 |

![Initial bulk-load time](plots/03_build_time.png)

Bulk loading is a separate experiment from the 10,000 operations. The linked list builds by adding nodes at the head for the existing trusted distinct keys in linear time. The sorted dynamic array uses merge sort and constructs its prefix index. The AVL tree inserts and rebalances records during the build. At 100k, the tree requires more initial construction time, yet its subsequent mixed workload is much faster.

The linked list has the lowest median build time at each tested size, followed by the sorted array and then the tree. No build-time or mixed-workload time crossover is observed between N=10k and N=100k.

An illustrative build-cost break-even estimate at N=100k can be obtained by assuming that the mean mixed-operation time scales linearly with the number of operations at a fixed N and workload mix. For the tree versus the linked list, divide the extra build time (60.204 − 9.263 ms) by the estimated per-operation time savings ((2,927.275 − 7.527) / 10,000 ms). This gives about 175 operations. The same calculation for the tree versus the sorted array gives about 271 operations. These are model-based estimates, not observed crossover measurements. They assume fixed average costs and ignore cache, workload-order and timer effects. The actual measured 10,000-operation workload is well above both estimates.

## Individual operation comparison

The following accumulated median timings at 100,000 records give context for the mixed result. Compare within a row, because operation counts differ.

| Operation | Count | Linked list (ms) | Sorted array (ms) | AVL interval tree (ms) |
|---|---:|---:|---:|---:|
| Exact search | 2,500 | 704.842 | 1.101 | 0.991 |
| Conflict detection | 3,500 | 917.416 | 0.999 | 1.004 |
| Insertion | 2,000 | 1,056.170 | 733.644 | 2.284 |
| Cancellation | 2,000 | 246.310 | 691.261 | 2.375 |

![Operation timings at 100k](plots/04_operation_timings_100k.png)

At 100k the tree has the lowest reported search, insertion and cancellation medians. The sorted array has a slightly lower reported conflict-check median (0.999 ms compared with 1.004 ms), but a 0.005 ms difference is not a reliable performance distinction on this timer. The array outperforms the list for exact search, conflict detection and insertion; the list is faster than the array for cancellation in this measured workload. Array cancellation has shifting and prefix-maintenance costs, while the list relinks a node once the required key has been found. Both cancellation operations can still take O(N) time in the worst case.

Some individual-operation clock intervals were recorded as zero by the current Windows timer, including the sorted-array search and conflict medians at N=10k. One linked-list build trial also recorded zero. These are measurement-resolution limitations, not an actual zero execution time. Exact low-millisecond comparisons between efficient query implementations are therefore tentative. Overall 10,000-operation wall durations and the clearly separated workload rankings provide stronger evidence. The per-type timer totals are independently summarized by median and need not sum exactly to the median mixed wall time.

## Comparative verdict

- **Best for repeated mixed requests:** AVL-based interval tree, due to balanced ordering and cached subtree maximum end values.
- **Useful for mostly read-only requests:** sorted dynamic array, due to contiguous storage, binary searches and prefix maximum lookup. Frequent updates are costlier.
- **Simplest baseline and lowest measured peak process RAM:** singly linked list, especially when bulk loading dominates. It was slowest in the measured mixed workload.
- **Observed crossover:** neither mixed-workload time nor build time changes ranking between the measured sizes. The array/tree RAM ranking reverses between some adjacent sampled sizes, but the small differences and lack of additional samples prevent a defensible exact threshold. Estimated build-cost break-even points at N=100k are provided separately and are not measured crossovers.

These conclusions are limited to the tested synthetic dataset, selected operation distribution, compiler/build configuration, hardware and three trials. They do not claim the same numerical speedup for every workload or machine.
