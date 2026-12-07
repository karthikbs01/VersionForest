# Test report

**Phase 4 audit and Linux CI follow-up · 7 December 2026**

| Check | Observed result |
| --- | --- |
| Windows GCC 16.2.0 CMake Release build | Built with C++17 and `-Wall -Wextra -Wpedantic -Werror`. All three CTest cases passed. |
| Windows GCC 16.2.0 direct build | Built with the same strict flags. The end-to-end CMake CLI driver passed against that executable. |
| Windows MSVC 19.44 CMake Release build | Built with `/EHsc /W4 /WX` through NMake. All three CTest cases passed. |
| Ubuntu 24.04 GCC 13.3.0 CMake Release build | Built in WSL2 with C++17 and `-Wall -Wextra -Wpedantic -Werror`. All three CTest cases passed. |
| CTest core | Passed. Covers FNV-1a, forced collisions, resizing, trie operations, Jaccard, ownership, DFS/BFS, reparenting, removal and timestamp-controlled histories. |
| CTest recovery and benchmark | Passed. Covers binary and empty export, refusal to overwrite, invalid paths, exhaustive pair counts, known-parent outcomes and distinct CSV output paths. |
| CTest CLI | Passed. Covers scan and rescan, duplicate display, search, threshold and ID validation, inspection, recovery, cycle rejection, root correction and plain output when redirected. |
| Source and data audit | The core uses custom containers. All six original sample files retained their SHA-256 hashes and exact modification timestamps. |
| Demonstration capture | A fresh process scanned a staged sample copy, built and displayed the forest, and recovered report `#1`. The capture script checked the exported bytes. |

Reproduce the configure, compile, CTest and sample CLI steps in the [README](../README.md#build-and-run). CTest uses [Phase2Tests.cpp](../tests/Phase2Tests.cpp), [Phase3Tests.cpp](../tests/Phase3Tests.cpp) and the [CLI driver](../tests/Phase3CliTests.cmake).

## Linux GCC CI follow-up

The published Linux GCC 13.3.0 job failed in `src/NewFile.cpp`. GCC ignored attributes on the `std::fclose` function-pointer type used as a `std::unique_ptr` template argument. `-Werror` promoted `-Wignored-attributes` to a build error. The original source reproduced that diagnostic locally on Ubuntu 24.04. [Original CI job](https://github.com/karthikbs01/VersionForest/actions/runs/47784256417/job/146510417792)

The fix uses a lambda deleter that calls `std::fclose` and preserves the explicit close-error check. After the fix, the strict Ubuntu GCC, Windows MinGW GCC and Windows MSVC Release builds each passed all three CTest cases. A GitHub Actions run of the fix is pending publication. [Recovery implementation](../src/NewFile.cpp) · [Build and test workflow](../.github/workflows/build-and-test.yml)

## Prior evidence and open verification

Phase 3 verified an ACL permission failure and two exclusive recovery attempts against the same output. It also exercised an actual Windows directory junction. A repeated-run MSVC debug CRT comparison showed no net allocation difference in the measured run. Windows denied symbolic-link creation with error 1314. The earlier AddressSanitizer build could not link `LIBVCASAN.lib`. The final audit used strict builds and the existing ownership tests. [Prior runs](../AI_LOG.md)
