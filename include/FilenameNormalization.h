#ifndef VERSIONFOREST_FILENAME_NORMALIZATION_H
#define VERSIONFOREST_FILENAME_NORMALIZATION_H

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

enum class VersionStage { Draft, Unmarked, Revised, Final };

struct NormalizedName {
    std::string key;
    VersionStage stage = VersionStage::Unmarked;
    std::optional<std::uint64_t> number;
};

NormalizedName normalizeFilename(std::string_view filename);
// Returns a negative value when left has an earlier version indicator.
int compareVersionIndicators(const NormalizedName& left, const NormalizedName& right);

#endif
