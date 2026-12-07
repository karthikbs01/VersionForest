# Architecture

![Pipeline from scanned file records through duplicate grouping, candidate retrieval, scoring and the version forest](../assets/architecture.svg)

## Data flow and ownership

| Stage | Source | Output |
| --- | --- | --- |
| Scan | [FileScanner.cpp](../src/FileScanner.cpp), [FileRecord.h](../include/FileRecord.h) | Sorted records with consecutive IDs, bytes, extension, size and modification time |
| Exact copies | [DuplicateDetector.cpp](../src/DuplicateDetector.cpp) | Canonical record and alias indices for each group, plus a file-ID lookup |
| Candidate retrieval | [FilenameNormalization.cpp](../src/FilenameNormalization.cpp), [FilenameTrie.cpp](../src/FilenameTrie.cpp) | Canonical groups indexed by their normalized names and alias names |
| Analysis | [Similarity.cpp](../src/Similarity.cpp), [VersionAnalysis.cpp](../src/VersionAnalysis.cpp) | One parent or a root assignment per canonical revision, with score and edge evidence |
| Forest | [VersionForest.h](../include/VersionForest.h), [VersionForest.cpp](../src/VersionForest.cpp) | Owned nodes, root and sibling lists, traversal, branch tips and manual correction |
| Interaction | [main.cpp](../src/main.cpp), [AnalysisDisplay.cpp](../src/AnalysisDisplay.cpp), [NewFile.cpp](../src/NewFile.cpp) | Search, inspection, comparison, export and corrections |
| Benchmark | [Benchmark.cpp](../src/Benchmark.cpp) | Paired timing, comparison counts and known-parent metrics |

The scanner owns the in-memory file records. Duplicate groups store indices into those records. `VersionAnalysis` owns the duplicate index and forest. Its local trie and word sets are released when a build finishes. The forest's file-ID hash table owns nodes through `unique_ptr`. Parent, first-child, last-child and next-sibling links are non-owning. This keeps node addresses stable when the hash table rehashes and avoids recursive destruction of a deep forest.

The CLI clears analysis before scanning again. Reanalysis, rescan and program exit discard manual corrections. Export reads the bytes held by the scanner and verifies the newly created file using the same open handle.

## Why these structures

| Structure | Operations and choice |
| --- | --- |
| **N-ary forest** | A revision may lead to several successors and several independent families may coexist. The first-child/next-sibling representation stores a fixed number of links per node and preserves branch order. A flat revision list loses branch membership. A general graph would admit multiple parents and cycles beyond this model. |
| **Separate-chaining hash table** | Lookup, insertion, deletion and rehash support ID lookups, hash groups and the temporary word sets. Chains keep keys with colliding bucket positions distinct and allow straightforward deletion. |
| **Trie** | Exact and prefix lookup share the same index. A flat filename hash index would need another mechanism to enumerate prefix matches. Postings map canonical and alias names to revision groups. |
| **Dynamic array** | Contiguous growth supports indexed file records, candidates and traversal output. A linked list would require traversal to reach a record index. The BFS implementation reads its growing output array through a moving front index. |

![Forest pointer layout and supporting custom structures](../assets/data-structures.svg)

## Forest invariants

- Each canonical ID owns one node, each non-root has one parent, and aliases live on their canonical node.
- Inferred parents precede their children in a total order. Manual reparenting checks the prospective parent's ancestor chain before changing links.
- Appending a child or root updates the list's last pointer. Detaching repairs the predecessor, first and last pointers. Leaf removal refuses nodes with children.
- DFS and BFS return node views. A caller uses them while the forest owns those nodes. For each branch, the application reports the terminal node as the latest available revision.

[Algorithms](ALGORITHMS.md) · [Complexity](COMPLEXITY.md) · [Evaluation guide](EVALUATION.md)
