# AI development log

## 2026-12-07 — Phase 1 project foundation

OpenAI Codex inspected the supplied VersionForest directory and implemented the C++17 build, shared file record, custom dynamic array, recursive scanner, four-option CLI, and six-file sample dataset. The existing directory layout, project overview PDF, and `.gitignore` were preserved.

### Implementation decisions

- `DynamicArray<T>` owns manually allocated storage, doubles capacity as needed, checks indices, and releases storage on clear. Copying duplicates the stored values and moving transfers ownership.
- `FileScanner` resets its records and statistics at the start of each scan. It sorts eligible paths before reading so successful files receive deterministic IDs starting at 1 for a given directory listing.
- The scanner accepts `.txt`, `.md`, and `.csv` case-insensitively. It reads file contents as bytes and stores absolute paths, byte counts, and filesystem timestamps. The default limit is 5,242,880 bytes (5 MiB) and can be changed through the scanner constructor.
- The scanner checks for symbolic links and Windows reparse points before descending. It reports skipped entries and per-path errors through an output stream supplied by the caller.
- The sample reports include a progression, a branch, and a byte-identical final pair. Filename normalization and content hashing use the requested empty and zero defaults.

### Verification performed

- The direct G++ build passed using MSYS2 UCRT64 GCC 16.2.0 with C++17, `-Wall`, `-Wextra`, `-Wpedantic`, and `-Werror`. A separate Release build passed using CMake 4.4.4 with the MinGW Makefiles generator and the same compiler.
- Both executables passed scripted CLI tests for the six-file sample, sorted IDs, invalid menu choices, missing and blank paths, an empty directory, an unsupported extension, an empty file, nested directories, paths with spaces, repeated scans, and EOF. A failed scan cleared the previous records and statistics.
- Both builds accepted uppercase and mixed-case extensions and a file exactly 5 MiB, skipped a file one byte over the limit, reported an exclusively locked file while continuing the scan, and skipped a real Windows junction. Tests also verified rejection of a junction used as the root or as an ancestor of the requested directory.
- C++ assertions passed for array growth across multiple allocations, append from an existing element, const and mutable bounds checks, copy and move behavior, clear and reuse, and object cleanup. Scanner assertions checked file IDs, path, extension, size, timestamp, raw content, placeholder defaults, and a custom 5-byte limit.
- The sample final report and its copy were compared byte for byte. All six sample files retained their contents and modification times after the scans.
- Windows denied creation of a symbolic link with error 1314, so symbolic link behavior was not exercised at runtime. The initial Visual Studio generator attempt found no registered Visual Studio instance. CMake verification used MinGW instead.

The verification harnesses and build outputs are under the ignored `build/` directory.

## 2026-12-07 — Phase 2 core engine

OpenAI Codex extended the Phase 1 C++17 code with duplicate detection, filename indexing, similarity and parent inference, an editable version forest, and temporary CLI analysis options. The scanner still reads input files without writing to them. The checked-in regression suite is `tests/Phase2Tests.cpp` and runs through CTest.

### Implementation decisions

- Exact duplicates use 64-bit FNV-1a followed by byte comparison. The lowest scan ID is canonical, and aliases keep their scan IDs, filenames, and paths. The custom hash table uses separate chaining and rehashes into a larger bucket array as its load increases.
- Filename normalization folds ASCII case, standardizes separators, and recognizes trailing version and copy markers while preserving ordinary numbers. The trie indexes canonical and alias names using exact and whole-word prefix matches.
- The engine compares unique-word Jaccard similarity with a default threshold of 0.50. An upper bound based on word counts avoids comparisons that cannot reach the threshold. If filename candidates yield no qualifying parent, the engine compares other earlier revisions and reports those fallback comparisons separately.
- Candidate parents must precede their children in an order based on file modification time, normalized name for timestamp ties, version indicators within the same name, and file ID as the final tie-breaker. The engine records the best score and flags equal timestamps, content-only matches, conflicting version indicators, short text, and close alternative candidates as uncertain. The edges describe probable relationships.
- The forest uses parent, first-child, and next-sibling links. Its node index owns the nodes. Reparenting checks the prospective parent's ancestors for cycles. Removal accepts leaves only, and the terminal revision of each branch is displayed as its latest available version.

### Verification performed

- The direct G++ executable and the CMake Release build passed with MSYS2 UCRT64 GCC 16.2.0 and `-Wall -Wextra -Wpedantic -Werror`.
- CTest passed. The suite verified FNV-1a reference values, forced identical hashes for different byte contents, alias metadata, hash-table growth and cleanup, trie insertion/exact/prefix/deletion, and Jaccard scores for empty, short, reformatted, and unrelated inputs. Timestamp-controlled file fixtures checked independent families, renamed files, alias-based matches, branching and linear histories, equal timestamps, empty inputs, and repeat reconstruction. Forest checks covered both traversals, latest leaves, reparenting, cycle rejection, leaf-only removal, and a 4,000-node chain.
- Both GCC-built executables passed CLI checks for duplicates, tree output, alias inspection, threshold and ID validation, rescan invalidation, and rebuilding. The bundled sample produced five revision nodes, one alias, six filename comparisons, zero content fallback comparisons, and four pairs skipped by the word-count bound. Controlled rename fixtures exercised the fallback path. The sample contents and modification times remained unchanged.
- The Phase 1 regression checks passed against both Phase 2 executables, including a locked file and a directory junction. Windows again denied symbolic-link creation with error 1314.
- An MSVC x64 `/W4 /WX` debug CRT run executed the full core suite twice and found no net heap allocation difference after the measured run. A separate AddressSanitizer build stopped at link time because the linker could not find `LIBVCASAN.lib`.
- A source search found no STL container uses in the core or its tests.

## 2026-12-07 — Phase 3 final terminal application

OpenAI Codex completed the grouped terminal menu with forest-green headings on compatible terminals and plain text for redirected output. The menu supports file and family search, metadata and ancestry inspection, branch tips, file comparison, recovery, parent correction, and benchmarking while retaining the scan, statistics, duplicates, and analysis workflows.

### Implementation decisions

- Recovery exports the bytes held by the scan. It exclusively creates the destination, reads the bytes back through the same open file, and rejects an existing path without opening it for writing. A failed write can leave only the newly created output incomplete. Windows device namespace and alternate-stream paths are excluded.
- Manual reparenting resolves aliases to canonical IDs, rejects cycles, marks corrected parent links and roots, and is cleared by a rescan or rebuild. No correction is written to the scanned files.
- Both benchmark modes use the same duplicate grouping, word scoring, threshold, chronological ordering, and parent tie-breakers. Exhaustive mode scores every pair of unique versions. Trie-guided mode uses the existing filename candidates, word-count bound, and content fallback. The guided mode can still consider every pair and can overlook a better renamed parent when another filename candidate qualifies.
- The benchmark generates three fixed datasets in memory. For each method it measures five runs, alternates which method runs first, and reports the median. The timer includes grouping, tokenization, candidate retrieval, scoring, and forest construction. It excludes fixture generation, input copying, and CSV writing. Accuracy includes root assignments. Precision and recall use inferred and true parent edges respectively.

### Verification performed

- MSYS2 UCRT64 GCC 16.2.0 passed the direct and CMake Release builds with `-Wall -Wextra -Wpedantic -Werror`. All three CTest entries passed. The end-to-end menu script also passed against the direct G++ executable.
- The tests covered exact and normalized search, aliases, metadata and relationships, branch tips, comparison, binary and empty exports, file and path errors, existing destinations, invalid IDs and thresholds, cycle rejection, manual roots and links, repeated scans, reconstruction, and benchmark CSV output. Redirected output was checked for the absence of ANSI escape codes.
- A Windows ACL fixture denied writes to the destination folder. The CLI reported permission denied and created no file. In a separate race test two CLI processes tried to recover to the same destination. One exported and verified its bytes, and the other received the existing-destination refusal.
- The Phase 1 CLI regression passed against both final binaries, including locked-file and directory-junction cases. All six original sample files retained the same SHA-256 hashes and modification timestamps. Windows symbolic-link creation remained unavailable with error 1314.
- The MSVC x64 debug CRT reported no net heap allocation difference across a measured repeat of recovery and benchmark tests. AddressSanitizer was not retried after the previous phase's unavailable linker library. A source search found no STL container uses in the core or its tests.

### Recorded benchmark run

The measured CSV is `benchmarks/versionforest_benchmark.csv`. This run used the CMake Release build and the 0.50 Jaccard threshold.

| Dataset | Files / versions | Comparisons, exhaustive / guided | Median ms, exhaustive / guided | Parent agreement | Correct edges, exhaustive / guided |
| --- | ---: | ---: | ---: | ---: | ---: |
| Stable names | 100 / 96 | 4560 / 402 | 1.461500 / 0.988100 | 96/96 | 84/84 / 84/84 |
| Renamed files | 100 / 96 | 4560 / 4560 | 1.431800 / 1.480000 | 96/96 | 84/84 / 84/84 |
| Misleading names | 70 / 68 | 2278 / 272 | 0.826700 / 0.585100 | 67/68 | 58/58 / 57/58 |

On these synthetic datasets the guided method was slower for renamed files, where fallback reached the exhaustive comparison count. It evaluated fewer pairs for misleading names and selected one wrong parent. Guided precision and recall for that case were both 57/58, or 98.28%.

## 2026-12-07 — Phase 4 submission package

OpenAI Codex prepared the repository README, rubric evidence, six technical documents, Windows/Linux build workflow, visual assets, eight-slide presentation and final verification. The C++ implementation and the original datasets were preserved. Team details came from the supplied submission brief.

### Presentation and recording

- Created original SVG branding and diagrams, generated the benchmark chart directly from the existing CSV, and rendered a separate concept animation.
- Ran the final executable on a temporary copy of the sample files with equalized timestamps. The terminal GIF, MP4, screenshots and transcript came from that captured stdout. The capture also compared the recovered 134-byte report with its source copy.
- Reviewed [PPT Master](https://github.com/hugohe3/ppt-master), the [Swiss layout reference](https://github.com/op7418/guizang-ppt-skill/blob/main/references/layouts-swiss.md) and the [slides-skill fallback](https://github.com/Rich627/slides-skill). Used the installed desktop PowerPoint as the native fallback to avoid setting up an external authoring stack. Text, diagram shapes and benchmark bars remain editable, and the slide with terminal evidence uses a genuine screenshot. Exported the PDF, rendered and inspected all eight pages, repaired layout issues, and generated the slide preview.

### Final audit

- Windows GCC 16.2.0 passed a direct build and a CMake Release build with `-Wall -Wextra -Wpedantic -Werror`. All three CTest cases and the standalone end-to-end CLI run passed.
- The first MSVC strict build exposed a missing exception-model flag when overriding CMake's compiler flags. Added `/EHsc` to the workflow and verified the equivalent Windows MSVC 19.44 `/EHsc /W4 /WX` CMake build and all three CTest cases locally.
- Verified repository-relative documentation links, benchmark values, publication media and the eight-slide PPTX/PDF. The recorded CSV still shows 91.2% fewer comparisons on stable names, equal pair counts and slower guided timing for renames, and 57/58 guided correct edges on misleading names.
- Confirmed that the core uses custom containers and all six original sample files retained their exact modification times and SHA-256 hashes. Existing AddressSanitizer and Windows symbolic-link restrictions are recorded above. The machine had no installed WSL distribution, so Linux execution and remote GitHub Actions results remain unverified.
