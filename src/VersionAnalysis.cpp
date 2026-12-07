#include "VersionAnalysis.h"

#include "FilenameNormalization.h"
#include "FilenameTrie.h"
#include "Similarity.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace {

struct Revision {
    NormalizedName canonicalName;
    WordSet words;
    DynamicArray<std::string_view> names;
};

struct ParentChoice {
    std::optional<std::size_t> group;
    std::size_t position = 0;
    double score = 0.0;
    double secondScore = 0.0;
    bool explicitOrder = false;

    void consider(std::size_t candidate, std::size_t candidatePosition, double similarity,
                  bool versionOrder) {
        const bool preferredTie = versionOrder != explicitOrder ? versionOrder
                                                                : candidatePosition > position;
        if (similarity > score || (similarity == score && preferredTie)) {
            secondScore = score;
            group = candidate;
            position = candidatePosition;
            score = similarity;
            explicitOrder = versionOrder;
        } else {
            secondScore = std::max(secondScore, similarity);
        }
    }
};

NormalizedName indexName(FileRecord& file, std::size_t group, FilenameTrie* trie,
                         DynamicArray<std::string_view>& names) {
    auto name = normalizeFilename(file.filename);
    file.normalizedFilename = name.key;
    if (trie && !name.key.empty() && trie->insert(name.key, group)) {
        names.append(file.normalizedFilename);
    }
    return name;
}

int comparableVersionOrder(const Revision& earlier, const Revision& later) {
    if (earlier.canonicalName.key.empty() || earlier.canonicalName.key != later.canonicalName.key) {
        return 0;
    }
    return compareVersionIndicators(earlier.canonicalName, later.canonicalName);
}

DynamicArray<std::size_t> filenameCandidates(const Revision& child, const FilenameTrie& trie,
                                             const DynamicArray<std::size_t>& positions,
                                             DynamicArray<std::size_t>& seen, std::size_t rank) {
    DynamicArray<std::size_t> candidates;
    const auto addMatches = [&](const DynamicArray<std::size_t>& matches) {
        for (std::size_t index = 0; index < matches.size(); ++index) {
            const std::size_t group = matches[index];
            if (positions[group] < rank && seen[group] != rank) {
                seen[group] = rank;
                candidates.append(group);
            }
        }
    };
    const auto addExact = [&](std::string_view key) {
        if (const auto* matches = trie.find(key)) {
            addMatches(*matches);
        }
    };

    for (std::size_t index = 0; index < child.names.size(); ++index) {
        const std::string_view name = child.names[index];
        addExact(name);
        // Match longer and shorter names only at whole-word boundaries.
        addMatches(trie.findPrefix(std::string(name) + ' '));
        for (auto space = name.find(' '); space != std::string_view::npos;
             space = name.find(' ', space + 1)) {
            addExact(name.substr(0, space));
        }
    }
    return candidates;
}

} // namespace

void VersionAnalysis::build(DynamicArray<FileRecord>& files, double threshold, AnalysisMode mode) {
    if (!std::isfinite(threshold) || threshold < 0.0 || threshold > 1.0) {
        throw std::invalid_argument("Similarity threshold must be between 0 and 1");
    }
    clear();
    duplicates_.build(files);
    const auto& groups = duplicates_.groups();
    const auto canonicalFile = [&](std::size_t group) -> const FileRecord& {
        return files[groups[group].canonicalIndex];
    };

    FilenameTrie trie;
    const bool guided = mode == AnalysisMode::TrieGuided;
    FilenameTrie* nameIndex = guided ? &trie : nullptr;
    DynamicArray<Revision> revisions;
    DynamicArray<std::size_t> order;
    DynamicArray<std::size_t> positions;
    DynamicArray<std::size_t> seen;
    for (std::size_t group = 0; group < groups.size(); ++group) {
        Revision revision;
        revision.canonicalName = indexName(files[groups[group].canonicalIndex], group, nameIndex,
                                           revision.names);
        revision.words = uniqueWords(canonicalFile(group).content);
        const auto& aliases = groups[group].aliasIndices;
        for (std::size_t index = 0; index < aliases.size(); ++index) {
            indexName(files[aliases[index]], group, nameIndex, revision.names);
        }
        revisions.append(std::move(revision));
        order.append(group);
        positions.append(0);
        seen.append(0);
    }

    // Only earlier entries can become parents, regardless of similarity.
    if (order.size() > 1) {
        std::sort(order.data(), order.data() + order.size(), [&](auto left, auto right) {
            const auto& leftFile = canonicalFile(left);
            const auto& rightFile = canonicalFile(right);
            if (leftFile.lastModified != rightFile.lastModified) {
                return leftFile.lastModified < rightFile.lastModified;
            }
            const auto& leftName = revisions[left].canonicalName;
            const auto& rightName = revisions[right].canonicalName;
            // Use version indicators only within the same normalized name.
            if (leftName.key != rightName.key) {
                return leftName.key < rightName.key;
            }
            const int versionOrder = compareVersionIndicators(leftName, rightName);
            return versionOrder == 0 ? leftFile.id < rightFile.id : versionOrder < 0;
        });
        for (std::size_t rank = 0; rank < order.size(); ++rank) {
            positions[order[rank]] = rank;
        }
    }

    for (std::size_t rank = 0; rank < order.size(); ++rank) {
        const auto group = order[rank];
        const Revision& child = revisions[group];
        ParentChoice choice;
        bool contentOnly = false;
        const auto compare = [&](std::size_t candidate, std::size_t& comparisons) {
            const Revision& parent = revisions[candidate];
            const auto smaller = std::min(parent.words.size(), child.words.size());
            const auto larger = std::max(parent.words.size(), child.words.size());
            if (guided && (smaller == 0 ||
                           static_cast<double>(smaller) / static_cast<double>(larger) < threshold)) {
                ++statistics_.prunedPairs;
                return;
            }
            ++comparisons;
            const double score = jaccardSimilarity(parent.words, child.words);
            if (score > 0.0 && score >= threshold) {
                choice.consider(candidate, positions[candidate], score,
                                comparableVersionOrder(parent, child) < 0);
            }
        };

        if (!guided) {
            for (std::size_t earlier = 0; earlier < rank; ++earlier) {
                compare(order[earlier], statistics_.exhaustiveComparisons);
            }
        } else if (rank != 0 && child.words.size() != 0) {
            const auto candidates = filenameCandidates(child, trie, positions, seen, rank);
            for (std::size_t index = 0; index < candidates.size(); ++index) {
                compare(candidates[index], statistics_.filenameComparisons);
            }
            if (!choice.group) {
                contentOnly = true;
                for (std::size_t earlier = 0; earlier < rank; ++earlier) {
                    if (seen[order[earlier]] != rank) {
                        compare(order[earlier], statistics_.fallbackComparisons);
                    }
                }
            }
        }

        DynamicArray<std::size_t> aliasIds;
        const auto& aliases = groups[group].aliasIndices;
        for (std::size_t index = 0; index < aliases.size(); ++index) {
            aliasIds.append(files[aliases[index]].id);
        }
        if (!choice.group) {
            forest_.addRoot(canonicalFile(group).id, std::move(aliasIds));
            continue;
        }

        const auto parent = *choice.group;
        VersionRelationship relationship;
        relationship.similarity = choice.score;
        relationship.contentOnly = contentOnly;
        relationship.equalTimestamps = canonicalFile(parent).lastModified == canonicalFile(group).lastModified;
        relationship.explicitVersionOrder = choice.explicitOrder;
        relationship.conflictingVersionOrder = comparableVersionOrder(revisions[parent], child) > 0;
        relationship.closeAlternative = choice.secondScore > 0.0 && choice.score - choice.secondScore <= 0.05;
        relationship.shortContent = std::min(revisions[parent].words.size(), child.words.size()) < 3;
        forest_.addChild(canonicalFile(parent).id, canonicalFile(group).id, relationship,
                         std::move(aliasIds));
    }
    ready_ = true;
}

bool VersionAnalysis::reparent(std::size_t fileId, std::size_t newParentId) {
    return ready_ && forest_.reparent(fileId, newParentId);
}

void VersionAnalysis::clear() noexcept {
    ready_ = false;
    duplicates_.clear();
    forest_.clear();
    statistics_ = {};
}
