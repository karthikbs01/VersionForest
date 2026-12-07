# Research scope

**Question.** How much scoring work can filename indexing avoid, and how often does restricting the search change selected parents?

The [checked-in benchmark](../benchmarks/versionforest_benchmark.csv) compares exhaustive pair scoring and trie-guided retrieval under a shared word-set Jaccard score, deterministic order, and 0.50 threshold. It uses deterministic synthetic families with reference parent assignments. The stable-name workload cut comparisons by 91.2% with full agreement. The rename workload reached exhaustive comparison counts. Misleading names cut comparisons by 88.1% and changed one parent assignment. [Method and full results](EVALUATION.md#benchmark)

## What the evidence supports

- Candidate quality matters. A name can efficiently narrow a search, and a misleading name can prevent a better content match from being considered.
- Pair-count reductions describe scoring work. Timings also include grouping, tokenization, candidate retrieval and forest construction. The renamed case measured a slower guided median on this run.
- Parent annotations are known for these constructed fixtures. Real shared folders typically lack reference ancestry. Identical content, version suffixes and timestamps provide evidence about the available files.

## Future experiments

| Hypothesis | How to evaluate it |
| --- | --- |
| A fixed-budget content screen can recover renamed parents missed by early stopping. | Hold the scorer and threshold fixed. Compare parent accuracy and Jaccard calls as the budget changes. |
| Word shingles can distinguish revisions that reuse vocabulary in a different order. | Hold the histories fixed. Compare word sets and shingles across reordered, short and gradually edited documents. |
| A calibrated abstention rule can reduce wrong parents when evidence is weak. | Vary score margin and timestamp ambiguity. Report coverage and precision together on held-out families. |

Repeat trials across different directory sizes, file lengths, rename rates and machines. Keep reference parents separate from the input names. A larger consented corpus and a study of false links would be needed before drawing conclusions about real folders.
