# Algorithms

## Scan and identify exact copies

The scanner recursively visits supported `.txt`, `.md` and `.csv` files, compares extensions case-insensitively, and skips symbolic links and Windows reparse points. The default limit is 5 MiB per file. It sorts candidate paths and reads content in binary mode. Skips and errors remain visible in the scan report. [Scanner](../src/FileScanner.cpp)

The duplicate index computes a deterministic 64-bit FNV-1a hash for every file and compares complete bytes within each same-hash bucket. A collision alone never marks two files as duplicates. The lowest file ID in an exact-content group becomes canonical. Its aliases keep their own names, IDs and paths. [Duplicate detector](../src/DuplicateDetector.cpp) · [Chained hash table](../include/HashTable.h)

## Select and score candidates

1. Normalize filenames by removing the extension, folding ASCII case, standardizing separators and recognizing trailing version or copy markers. Ordinary numeric tokens such as `2024` remain part of the name.
2. Index distinct canonical and alias names in a trie. Gather exact names and whole-word shorter or longer prefixes. The trie also supports deletion of a single posting and prunes empty branches.
3. Tokenize each unique revision once into a sorted set of distinct words. Score two sets with Jaccard similarity, `|A ∩ B| / |A ∪ B|`. Two empty sets score zero. Exact-copy grouping is a separate byte-level test.
4. For the guided mode, discard candidate pairs whose smaller-to-larger word-count ratio is below the threshold. Intersection cannot exceed the smaller count and union cannot be smaller than the larger count. If no filename candidate qualifies, try the other earlier revisions. Run exhaustive mode to score every unordered pair of unique revisions.

[Normalization](../src/FilenameNormalization.cpp) · [Trie](../src/FilenameTrie.cpp) · [Similarity](../src/Similarity.cpp)

## Choose one parent

- Sort canonical revisions by modification time. For equal times, order by normalized name, then version indicators within the same name, then file ID. Only earlier revisions can become parents.
- Choose the highest positive score at or above the threshold. Resolve tied scores using compatible explicit version order, then the more recent position in the deterministic order. With no candidate above threshold, the revision becomes a root.
- Mark uncertainty when the evidence comes from content fallback, timestamps tie, a version indicator contradicts timestamp order, an alternative score is within 0.05, or either revision has fewer than three distinct words.
- A qualifying filename candidate ends the guided search for that child. An earlier renamed revision can have a higher score and remain unexamined. The misleading-name benchmark was designed to exercise this condition.

The inferred order is repeatable for the scanned inputs and their timestamps. It estimates ancestry from available evidence. [Parent selection](../src/VersionAnalysis.cpp) · [Benchmark evidence](EVALUATION.md#benchmark)

## Correct or recover

The forest resolves node IDs through its owned index. The CLI maps aliases to canonical IDs before requesting a correction. A proposed parent is rejected when its ancestor chain contains the moved node. Detaching a node can make it a root or move its whole subtree. Removing a node through the forest API is restricted to leaves. [Forest operations](../src/VersionForest.cpp)

Recovery uses exclusive file creation, binary writes and a full read-back check. Existing destinations are refused. A failure after creation can leave the new output incomplete, and the CLI reports failure. The source is always the available scanned bytes. [Export implementation](../src/NewFile.cpp)
