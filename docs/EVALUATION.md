# Evaluation guide

**VersionForest – Intelligent File Version Tracking and Recovery**  
1BAI303 – Data Structures and Applications · Prof. Aman Kumar · Academic year 2026–27

The weights below come from the assignment. The evidence column identifies where to examine the implementation and reproduce its behavior.

| Rubric area | Weight | Evidence and reproducible check |
| --- | ---: | --- |
| Correct data structures and operations | 3 | Inspect the custom [forest](../include/VersionForest.h), [chained table](../include/HashTable.h), [trie](../include/FilenameTrie.h) and [dynamic array](../include/DynamicArray.h). The [core tests](../tests/Phase2Tests.cpp) cover collisions, tree traversal, reparenting, cycle rejection, deletion and reconstruction. |
| Real-life fit, justification and complexity | 2 | Reproduce the bundled report example from the [README](../README.md#build-and-run). Trace alternates and aliases through [architecture](ARCHITECTURE.md) and review the [complexity analysis](COMPLEXITY.md) and measured trade-offs below. |
| PPT and working demonstration | 2 | Open the [editable PowerPoint](presentation/VersionForest.pptx) or [PDF](presentation/VersionForest.pdf). Compare slides 3 and 6 with the [captured CLI replay](../media/terminal-demo.gif). Run scan, analysis, tree and recovery from the terminal. |
| Individual viva | 2 | Each student can explain forest invariants, hash-collision verification, the Jaccard bound, the misleading-name result and exclusive export. [Source and test guide](TEST_REPORT.md) |
| GitHub, README and AI log | 1 | Review the [repository](https://github.com/karthikbs01/VersionForest), [README](../README.md), [workflow](../.github/workflows/build-and-test.yml) and [AI activity log](../AI_LOG.md). |

## Benchmark

The checked-in [CSV](../benchmarks/versionforest_benchmark.csv) came from the Windows CMake Release build. Both methods use byte-verified grouping, word-set Jaccard with threshold 0.50, and the same revision order and parent tie-breaks. Exhaustive scores every pair of canonical revisions. Guided mode tries exact and prefix name hits, applies the word-count bound, and falls back to other earlier candidates when filename candidates yield no parent. Each method runs five times, with the first method alternating. The median includes grouping, tokenization and forest construction and excludes disk scan, fixture generation, initial copying and CSV writes.

![Measured comparison counts and median runtime for both methods](../assets/benchmark.svg)

| Synthetic workload | Files / versions | Comparisons E / G | Fewer calls | Median ms E / G | Parent agreement | Correct edges E / G |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stable names | 100 / 96 | 4,560 / 402 | 91.2% | 1.462 / 0.988 | 96/96 | 84/84 vs 84/84 |
| Renamed files | 100 / 96 | 4,560 / 4,560 | 0.0% | 1.432 / 1.480 | 96/96 | 84/84 vs 84/84 |
| Misleading names | 70 / 68 | 2,278 / 272 | 88.1% | 0.827 / 0.585 | 67/68 | 58/58 vs 57/58 |

E = exhaustive. G = trie guided. Both methods inferred 84, 84 and 58 edges respectively. Parent agreement includes roots. Guided parent accuracy in the misleading workload was 67/68, while precision and recall were both 57/58. A qualifying filename candidate displaced a better renamed content match. Renamed fallback used the exhaustive number of scores and took slightly longer on this run. Absolute times vary with the machine. [Generator and measurement logic](../src/Benchmark.cpp) · [Research scope](RESEARCH_SCOPE.md)

Run option `13` from the project root for a fresh CSV. The application appends a suffix to the new filename when an output already exists. Regenerate the repository chart using `python assets/generate_benchmark_chart.py`.
