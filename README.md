![VersionForest. Every file has a history.](assets/hero.svg)

# VersionForest – Intelligent File Version Tracking and Recovery

[![C++17](https://img.shields.io/badge/C%2B%2B-17-1D3328)](#quick-start)
[![Build and test](https://github.com/karthikbs01/VersionForest/actions/workflows/build-and-test.yml/badge.svg)](https://github.com/karthikbs01/VersionForest/actions/workflows/build-and-test.yml)

[Quick Start](#quick-start) · [Demo](#see-it-work) · [Features](#key-features) · [Benchmarks](#benchmark-evidence) · [Documentation](#documentation)

## What is VersionForest?

VersionForest is a C++17 command-line tool that reconstructs **probable file-version histories after the fact**, even when nobody recorded the edits. Point it at a folder of surviving `.txt`, `.md` or `.csv` files. It groups exact copies and estimates which revisions may have followed one another using filenames, contents and modification times. Each document family appears as a tree you can inspect.

## Which `final` file is final?

You revise a report and send it to a teammate. While you finish your draft, they edit their own copy. A download adds `report_final_copy.txt`, and a folder sync gives that copy the newest timestamp. Now you need to know whether the two “final” files contain the same text, where your teammate’s edits branched off, and which earlier draft is still available.

VersionForest places exact copies under one revision, shows plausible branches with their evidence, and lets you export an available draft to a new file.

![Concept animation showing scattered files, a duplicate group and two revision branches](media/files-to-forest.gif)

*Concept illustration. The replay below uses a fresh application run.*

## Quick Start

**Prerequisites.** Git for cloning, CMake 3.16 or newer with CTest, and a C++17 compiler with `<filesystem>` support.

```sh
git clone https://github.com/karthikbs01/VersionForest.git
cd VersionForest
```

### Build and run

Run your platform’s commands from the repository root. Each CMake build includes the test targets by default.

<details open>
<summary>Windows with MinGW</summary>

Use a PowerShell session with a C++17-capable MinGW `g++` and `mingw32-make` on `PATH`.

```powershell
cmake -S . -B build/mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/mingw
cmake -E chdir build/mingw ctest --output-on-failure
.\build\mingw\VersionForest.exe
```

</details>

<details>
<summary>Windows with MSVC</summary>

Install the **Desktop development with C++** workload for Visual Studio or Visual Studio Build Tools. Open **Developer PowerShell for Visual Studio** so that `cl` and `nmake` are available.

```powershell
cmake -S . -B build/msvc -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/msvc
cmake -E chdir build/msvc ctest --output-on-failure
.\build\msvc\VersionForest.exe
```

</details>

<details>
<summary>Linux with GCC</summary>

Install GCC with C++ support and `make`. The strict Release build and all three CTest cases passed locally on Ubuntu 24.04 with GCC 13.3.0. The published v1.0 CI failure predates the fix. [Test report](docs/TEST_REPORT.md#linux-gcc-ci-follow-up) · [Original CI job](https://github.com/karthikbs01/VersionForest/actions/runs/47784256417/job/146510417792)

```sh
cmake -S . -B build/linux -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux
cmake -E chdir build/linux ctest --output-on-failure
./build/linux/VersionForest
```

</details>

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

1. Choose `1` and enter `datasets/sample_files`. The scan reports six files. Choose `4` to see `report_final_copy.txt` grouped with `report_final.txt`.
2. Choose `5` and press Enter to accept the `0.50` threshold. Choose `6` to display the forest, then choose `8` and enter `4` to inspect the alias and its canonical revision.
3. Choose `11`, enter `1`, and supply an unused destination such as `build/report.recovered.txt`. Compare the export with `datasets/sample_files/report.txt`. The application reports a successful recovery only after reading back and verifying the written bytes.
4. To rerun the benchmarks, choose `13`. It saves a new CSV in `benchmarks/` and preserves existing outputs. [Recording and chart commands](media/README.md)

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

The recording uses a staged copy of the sample with equal modification times. A fresh checkout can have different timestamps, which can change the inferred links.

## Key features

- **Scan a folder.** Recursively read supported files and inspect their metadata, with a default per-file limit of 5 MiB.
- **Group exact copies.** Keep one canonical revision and preserve the original names and paths of byte-identical aliases.
- **Explore and compare versions.** Search by name or `#ID`, follow ancestors or descendants, and compare word-set similarity. The leaves show the latest available revision on each inferred branch.
- **Export or correct.** Export a scanned version to a new destination and verify the bytes. Correct an inferred parent or make a revision an independent root for the current session.

## Why VersionForest?

| Tool | Use it to… | Evidence it can show |
| --- | --- | --- |
| File explorer | Browse, sort and organize files | Names, dates, paths and metadata. Some storage providers also expose saved history. |
| Duplicate finder | Find redundant copies | Exact matches, with near-match detection in some tools. |
| Git | Record and review changes in a repository | Committed snapshots and their recorded parent relationships. |
| VersionForest | Make sense of loose document copies | Exact-copy groups, probable revision branches and the evidence behind each inferred link. |

VersionForest complements Git. Use Git to record ongoing changes and VersionForest to organize copies that predate the repository or came from outside it. [How Git records snapshots](https://git-scm.com/book/en/v2/Git-Basics-Recording-Changes-to-the-Repository)

## How it works

1. **Scan the folder.** Read supported files and collect their metadata.
2. **Group identical content.** Use a hash to find possible copies, then compare bytes before grouping them.
3. **Find related revisions.** Look for matching or similar filenames, fall back to content comparisons when needed, and use text overlap and file order to infer a likely parent.
4. **Show the forest.** Display independent document families, branches and aliases, with similarity scores and uncertainty labels on the inferred links.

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

Both modes used threshold 0.50 and the same scorer and inference order. Times are medians across five runs of in-memory analysis per method. [Raw CSV](benchmarks/versionforest_benchmark.csv) · [Method and ground-truth results](docs/EVALUATION.md#benchmark)

## Research potential

Candidate pruning cut similarity comparisons by **91.2%** on stable names in the synthetic benchmark and matched all 96 exhaustive-mode parent assignments. Renamed files reached the exhaustive comparison count and ran slightly slower with guided retrieval. For misleading names, guided inference found **57 of 58** correct edges and exhaustive inference found **58 of 58**. A plausible filename candidate can make the guided search skip a better renamed predecessor, and fallback can still consider O(n²) pairs.

Useful next experiments include a fixed-budget content check for renamed files, word shingles for revisions that reuse the same vocabulary, and a confidence threshold that leaves ambiguous links undecided. Labeled real-world histories would help measure how comparison savings and parent accuracy change outside these fixtures. [Research scope](docs/RESEARCH_SCOPE.md)

## Safety and limitations

Scanning reads original files and skips links and reparse points. Recovery exports only bytes from surviving files that were scanned. It exclusively creates a new destination and reads it back before reporting success. A failed or interrupted write can leave a new partial file. Corrections are session-local. Names and timestamps can mislead, so every link produced by analysis remains an estimate.

## Repository layout

```text
VersionForest/
├── src/                CLI and core implementation
├── include/            Public headers and data structures
├── tests/              CTest suites and CLI checks
├── datasets/           Bundled sample files
├── benchmarks/         Measured benchmark CSV
├── assets/             Branding, diagrams and chart generator
├── media/              Demo recordings, transcript and capture script
├── docs/               Technical guides and presentation files
├── .github/workflows/  Build and test workflow
├── CMakeLists.txt      Build and test configuration
└── AI_LOG.md           AI-assisted development and validation log
```

## Documentation

| Find | Links |
| --- | --- |
| Technical design | [Architecture and ownership](docs/ARCHITECTURE.md) · [Algorithms](docs/ALGORITHMS.md) · [Time and space complexity](docs/COMPLEXITY.md) |
| Evaluation evidence | [Rubric map](docs/EVALUATION.md) · [Test report](docs/TEST_REPORT.md) · [Benchmark CSV](benchmarks/versionforest_benchmark.csv) · [GitHub Actions runs](https://github.com/karthikbs01/VersionForest/actions) |
| Presentation | [Editable PowerPoint](docs/presentation/VersionForest.pptx) · [PDF](docs/presentation/VersionForest.pdf) · [Slide preview](docs/presentation/preview.png) |
| Project notes | [Research scope](docs/RESEARCH_SCOPE.md) · [AI log](AI_LOG.md) |

## Submission

**1BAI303 – Data Structures and Applications**  
Prof. Aman Kumar · Academic year 2026–27

| Team member | USN |
| --- | --- |
| Karthik B Srinivas | `1DS25AI045` |
| Raghav Tallam | `1DS25AI082` |
| Samarth V Nayak | `1DS25AI092` |
| Tanishq K Nayak | `1DS25AI113` |

[GitHub repository](https://github.com/karthikbs01/VersionForest)
