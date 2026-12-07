# Complexity

Let `F` be candidate files, `B` the total bytes read, and `n` the number of canonical revisions after deduplication. Let `P` be the total length of indexed normalized names and `W` the total bytes of distinct word strings stored across canonical revisions, counted per revision. `h` is the ancestor-chain length and `s` the length of a sibling or root list.

| Operation | Time | Space and qualification |
| --- | --- | --- |
| Scan and path sort | `O(D + F log F + B)` with unit-cost path comparisons | `D` directory entries visited. Records hold `O(B)` bytes plus path metadata. A sort comparison also depends on path length. Recursive scanning uses directory-depth stack space. |
| Dynamic array | Index `O(1)`, append amortized `O(1)` moves, individual growth `O(n)` moves | `O(capacity)` allocated slots. Costs of copying or moving payloads depend on their types. Clearing destroys the held elements. |
| Chained hash table | `O(1)` expected lookup or amortized insertion for constant-cost keys, `O(n)` worst chain | `O(entries + buckets)`. Rehash visits entries and old bucket heads. Hashing strings costs time proportional to bytes. |
| Exact duplicate grouping | Expected `O(B + F)` under well-distributed hashes and already ordered file IDs | File IDs can require `O(F log F)` sorting for out-of-order callers. Exact verification rereads bytes. Deliberate same-hash collisions can require `O(F²)` byte comparisons, each linear in the compared length in the worst case. |
| Trie | Exact path lookup `O(Lσ)` for a name of length `L` and at most `σ` sibling symbols per level | `σ` is bounded by the byte alphabet. Prefix lookup adds work for visited trie nodes and returned postings. Insertion and deletion also scan or shift postings for that key. Storage is `O(P + postings)`. |
| Word preparation | Expected linear tokenization and hashing in `B`, plus per-revision sorting `O(w log w)` word comparisons | Stores the distinct word strings. A comparison between two strings depends on the lengths of their common prefixes. |
| One Jaccard score | `O(u + v)` word comparisons for two sorted sets of sizes `u` and `v` | `O(1)` extra scoring space. Word-set preparation is separate. |
| Parent inference | `O(n log n)` revision ordering plus retrieval and scoring. Exhaustive mode scores exactly `n(n−1)/2` pairs | Guided retrieval adds trie walks and posting scans. Fallback may consider `O(n²)` pairs with the same per-pair scoring cost as exhaustive search. It does not build an `n × n` score matrix. |
| Forest | Expected `O(1)` lookup and root/child insertion, `O(n)` DFS/BFS before rendering, `O(h + s)` reparent | `O(n + aliases)` for nodes and alias IDs, plus the hash index. Traversal output costs `O(n)`. Checking ancestry takes `O(h)` and unlinking uses a predecessor search through at most `s` siblings. |
| Recovery | `O(b)` to write and verify `b` bytes | `O(1)` extra buffer space. The already scanned bytes stay in memory. |

Peak analysis storage includes the scanned content, record and index metadata, trie and postings, `O(W)` word-string bytes plus their element metadata, temporary candidates and the forest. Scoring never retains a pairwise matrix.

The benchmark measures end-to-end in-memory analysis, including grouping, token preparation, and forest construction. Comparison counts measure Jaccard invocations. Disk traversal, fixture generation, initial input copying and CSV writing are outside the timer. [Measured results](EVALUATION.md#benchmark)
