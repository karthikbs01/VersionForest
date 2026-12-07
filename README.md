![VersionForest. Every file has a history.](assets/hero.svg)

# VersionForest – Intelligent File Version Tracking and Recovery

[![C++17](https://img.shields.io/badge/C%2B%2B-17-1D3328)](#build-and-run)
[![Build and test](https://github.com/karthikbs01/VersionForest/actions/workflows/build-and-test.yml/badge.svg)](https://github.com/karthikbs01/VersionForest/actions/workflows/build-and-test.yml)

[Demo](#see-it-work) · [Architecture](#architecture-and-data-structures) · [Benchmarks](#benchmark-evidence) · [Build and run](#build-and-run) · [Submission](#submission)

## Which `final` file is final?

A report gets edited on two laptops. One version becomes `report_final.txt`, someone saves a copy, and the other edit lands in the same folder. VersionForest groups exact copies, scores available revisions, and draws a forest of probable histories so you can follow the branches and export the version you need.

![Concept animation showing scattered files, a duplicate group and two revision branches](media/files-to-forest.gif)

*Concept illustration. The replay below uses a fresh application run.*

## See it work

[![Captured terminal replay of scanning, inferred trees and verified recovery](media/terminal-demo.gif)](media/terminal-demo.mp4)

The six bundled files become five canonical revisions. The copy is an alias, the shopping list is an independent root, and the report has two branch tips. Scores and uncertainty labels describe the inferred edges.

```text
#1 report.txt
`-- #5 report_v2.txt [inferred, Jaccard 0.515, uncertain] [branch]
    |-- #3 report_final.txt [inferred, Jaccard 0.575, uncertain] [leaf/latest] (aliases: #4 report_final_copy.txt)
    `-- #2 report_alternative.txt [inferred, Jaccard 0.571, uncertain] [leaf/latest]
#6 shopping_list.txt [leaf/latest]
```

[MP4](media/terminal-demo.mp4) · [Transcript](media/terminal-transcript.txt) · [Tree screenshot](media/terminal-tree.png) · [Recovery screenshot](media/terminal-recovery.png)

- **Scan and group.** Recursively scan `.txt`, `.md` and `.csv` files, inspect metadata, and group byte-identical copies. The default per-file limit is 5 MiB.
- **Explore and compare.** Search by name or `#ID`, inspect aliases and relationship evidence, follow ancestors or descendants, and compare word-set similarity. Terminal nodes are the latest available revisions on their branches.
- **Recover and correct.** Export a scanned version to a new destination and verify the written bytes. Correct a parent or make a version an independent root for the current session.

## Architecture and data structures

![Pipeline from scanner through hash grouping, trie lookup, scoring and forest](assets/architecture.svg)

| Structure | Reason for choosing it | Main costs |
| --- | --- | --- |
| Custom N-ary forest | A revision can have many children. Separate roots represent independent families. | Expected O(1) ID lookup and insertion. O(n) traversal before formatting. |
| Separate-chaining hash table | Fast expected ID and content-hash lookup. Chains preserve distinct keys that collide. | Expected O(1) lookup for constant-cost keys. Worst-case O(n) chain. |
| Trie | Canonical and alias names share prefix paths. Prefix enumeration supplements exact matching. | O(L) lookup for a fixed byte alphabet, plus posting and subtree visits when enumerating. |
| Dynamic array | Contiguous records, indexed access and reusable traversal buffers. | O(1) indexing and amortized O(1) append in element moves. |

The engine groups by 64-bit FNV-1a, then verifies each exact group by comparing bytes. It scores candidates with word-set Jaccard and chooses parents in a deterministic order. The forest owns nodes through a hash index. Tree links refer to those stable nodes, and corrections check the ancestor chain before changing links. [Architecture and ownership](docs/ARCHITECTURE.md) · [Algorithms](docs/ALGORITHMS.md) · [Time and space complexity](docs/COMPLEXITY.md)

## Benchmark evidence

![Bar charts for measured comparison counts and median analysis time on three synthetic datasets](assets/benchmark.svg)

| Workload | Files / versions | Comparisons, exhaustive → guided | Median ms, exhaustive → guided | Parent agreement |
| --- | ---: | ---: | ---: | ---: |
| Stable names | 100 / 96 | 4,560 → 402 (**91.2% fewer**) | 1.462 → 0.988 | 96/96 |
| Renamed files | 100 / 96 | 4,560 → 4,560 | 1.432 → 1.480 | 96/96 |
| Misleading names | 70 / 68 | 2,278 → 272 (**88.1% fewer**) | 0.827 → 0.585 | 67/68 |

Both modes used threshold 0.50 and the same scorer and inference order. Times are medians across five runs of in-memory analysis for each method. The renamed workload reached exhaustive comparison counts and measured a slower guided median. For misleading names, guided inference found 57 of 58 correct edges while exhaustive found 58 of 58. Guided fallback can still consider O(n²) pairs. [Raw CSV](benchmarks/versionforest_benchmark.csv) · [Method and ground-truth results](docs/EVALUATION.md#benchmark)

## Build and run

Use a C++17 toolchain with `<filesystem>` and CMake 3.16 or later. Run from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Run `./build/VersionForest` on Linux, `./build/VersionForest.exe` with a single-configuration Windows generator, or `./build/Release/VersionForest.exe` with Visual Studio. For MinGW, add `-G "MinGW Makefiles"` during the first configure and put a C++17-capable `g++` and `mingw32-make` on `PATH`.

Run tests from the build directory with `ctest -C Release --output-on-failure`. See the [test report](docs/TEST_REPORT.md) for local verification. The GitHub workflow runs on pushes and pull requests after submission.

<details>
<summary>Direct G++ build</summary>

```sh
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.cpp -o build/VersionForest
```

In PowerShell, pass the source filenames explicitly.

```powershell
New-Item -ItemType Directory -Force build | Out-Null
$versionForestSources = (Get-ChildItem src -Filter '*.cpp').FullName
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Iinclude @versionForestSources -o build/VersionForest.exe
```

</details>

### Reproduce the demonstration

1. Choose `1` and scan `datasets/sample_files`. Choose `4` to inspect the exact-copy group.
2. Choose `5`, accept the default threshold, then choose `6` to render the trees. Choose `8` and enter `4` to inspect the alias and its canonical revision.
3. Choose `11`, enter `1`, and supply an unused destination such as `build/report.recovered.txt`. Compare the export with the bundled original.
4. Choose `13` for a fresh CSV in `benchmarks/`. Existing benchmark outputs are preserved. See the [recording and chart commands](media/README.md).

### Safety and limitations

Scanning reads original files and skips links and reparse points. Recovery exclusively creates a new destination and reads it back before reporting success. A failed or interrupted write can leave a new partial file. Recovery uses scanned bytes. Corrections are session-local. Timestamps and names can mislead, and guided retrieval may skip a better renamed predecessor. [Research scope](docs/RESEARCH_SCOPE.md)

## Submission

**1BAI303 – Data Structures and Applications**  
Prof. Aman Kumar · Academic year 2026–27

| Team member | USN |
| --- | --- |
| Karthik B Srinivas | `1DS25AI045` |
| Raghav Tallam | `1DS25AI082` |
| Samarth V Nayak | `1DS25AI092` |
| Tanishq K Nayak | `1DS25AI113` |

[Editable PowerPoint](docs/presentation/VersionForest.pptx) · [Presentation PDF](docs/presentation/VersionForest.pdf) · [Slide preview](docs/presentation/preview.png) · [Evaluation rubric map](docs/EVALUATION.md) · [AI log](AI_LOG.md) · [GitHub repository](https://github.com/karthikbs01/VersionForest)
