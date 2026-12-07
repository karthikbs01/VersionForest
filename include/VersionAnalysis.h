#ifndef VERSIONFOREST_VERSION_ANALYSIS_H
#define VERSIONFOREST_VERSION_ANALYSIS_H

#include "DuplicateDetector.h"
#include "VersionForest.h"

struct AnalysisStatistics {
    std::size_t filenameComparisons = 0;
    std::size_t fallbackComparisons = 0;
    std::size_t prunedPairs = 0;
    std::size_t exhaustiveComparisons = 0;
};

enum class AnalysisMode { TrieGuided, Exhaustive };

class VersionAnalysis {
public:
    static constexpr double defaultThreshold = 0.50;

    void build(DynamicArray<FileRecord>& files, double threshold = defaultThreshold,
               AnalysisMode mode = AnalysisMode::TrieGuided);
    void clear() noexcept;
    bool reparent(std::size_t fileId, std::size_t newParentId);
    bool ready() const noexcept { return ready_; }
    const DuplicateDetector& duplicates() const noexcept { return duplicates_; }
    const VersionForest& forest() const noexcept { return forest_; }
    const AnalysisStatistics& statistics() const noexcept { return statistics_; }

private:
    DuplicateDetector duplicates_;
    VersionForest forest_;
    AnalysisStatistics statistics_;
    bool ready_ = false;
};

#endif
