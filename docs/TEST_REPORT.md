# Test report

**Phase 4 audit · 7 December 2026**

| Check | Observed result |
| --- | --- |
| Windows GCC 16.2.0 CMake Release build | Built with C++17 and `-Wall -Wextra -Wpedantic -Werror`. All three CTest cases passed. |
| Windows GCC 16.2.0 direct build | Built with the same strict flags. The end-to-end CMake CLI driver passed against that executable. |
| Windows MSVC 19.44 CMake Release build | Built with `/EHsc /W4 /WX` through NMake. All three CTest cases passed. |
| CTest core | Passed. Covers FNV-1a, forced collisions, resizing, trie operations, Jaccard, ownership, DFS/BFS, reparenting, removal and timestamp-controlled histories. |
| CTest recovery and benchmark | Passed. Covers binary and empty export, refusal to overwrite, invalid paths, exhaustive pair counts, known-parent outcomes and distinct CSV output paths. |
| CTest CLI | Passed. Covers scan and rescan, duplicate display, search, threshold and ID validation, inspection, recovery, cycle rejection, root correction and plain output when redirected. |
| Source and data audit | The core uses custom containers. All six original sample files retained their SHA-256 hashes and exact modification timestamps. |
| Demonstration capture | A fresh process scanned a staged sample copy, built and displayed the forest, and recovered report `#1`. The capture script checked the exported bytes. |

Reproduce the configure, compile, CTest and sample CLI steps in the [README](../README.md#build-and-run). CTest uses [Phase2Tests.cpp](../tests/Phase2Tests.cpp), [Phase3Tests.cpp](../tests/Phase3Tests.cpp) and the [CLI driver](../tests/Phase3CliTests.cmake).

## Prior evidence and open verification

Phase 3 verified an ACL permission failure and two exclusive recovery attempts against the same output. It also exercised an actual Windows directory junction. A repeated-run MSVC debug CRT comparison showed no net allocation difference in the measured run. Windows denied symbolic-link creation with error 1314. The earlier AddressSanitizer build could not link `LIBVCASAN.lib`. The final audit used strict builds and the existing ownership tests. [Prior runs](../AI_LOG.md)

The [GitHub Actions workflow](../.github/workflows/build-and-test.yml) configures Linux/GCC and Windows/MSVC jobs. A local Linux run was unavailable because no WSL distribution was installed. Remote CI status is pending repository submission.
