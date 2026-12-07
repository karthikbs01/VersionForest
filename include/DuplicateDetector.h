#ifndef VERSIONFOREST_DUPLICATE_DETECTOR_H
#define VERSIONFOREST_DUPLICATE_DETECTOR_H

#include "DynamicArray.h"
#include "FileRecord.h"
#include "HashTable.h"

#include <string_view>

std::uint64_t fnv1aContentHash(std::string_view content) noexcept;

struct DuplicateGroup {
    std::size_t canonicalIndex = 0;
    DynamicArray<std::size_t> aliasIndices;
};

class DuplicateDetector {
public:
    using ContentHasher = std::uint64_t (*)(std::string_view);

    explicit DuplicateDetector(ContentHasher hashContent = fnv1aContentHash)
        : hashContent_(hashContent) {}

    // Group indices refer to the supplied scan records and expire with that scan.
    void build(DynamicArray<FileRecord>& files);
    void clear() noexcept;
    const DynamicArray<DuplicateGroup>& groups() const noexcept { return groups_; }
    const DuplicateGroup* groupForId(std::size_t id) const;
    const FileRecord* fileForId(const DynamicArray<FileRecord>& files, std::size_t id) const;

private:
    struct FileIndex {
        std::size_t group;
        std::size_t file;
    };

    ContentHasher hashContent_;
    DynamicArray<DuplicateGroup> groups_;
    HashTable<std::size_t, FileIndex> byId_;
};

#endif
