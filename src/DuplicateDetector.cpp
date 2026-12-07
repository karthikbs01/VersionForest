#include "DuplicateDetector.h"

#include <algorithm>

std::uint64_t fnv1aContentHash(std::string_view content) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : content) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

void DuplicateDetector::build(DynamicArray<FileRecord>& files) {
    clear();
    DynamicArray<std::size_t> order;
    bool alreadySorted = true;
    for (std::size_t index = 0; index < files.size(); ++index) {
        order.append(index);
        if (index > 0 && files[index].id < files[index - 1].id) {
            alreadySorted = false;
        }
    }
    if (!alreadySorted) {
        std::sort(order.data(), order.data() + order.size(), [&files](auto left, auto right) {
            return files[left].id < files[right].id;
        });
    }

    HashTable<std::uint64_t, DynamicArray<std::size_t>> byHash;
    for (std::size_t rank = 0; rank < order.size(); ++rank) {
        const std::size_t fileIndex = order[rank];
        FileRecord& file = files[fileIndex];
        file.contentHash = hashContent_(file.content);
        auto* matches = byHash.find(file.contentHash);
        if (!matches) {
            byHash.insert(file.contentHash, {});
            matches = byHash.find(file.contentHash);
        }

        std::size_t groupIndex = groups_.size();
        for (std::size_t index = 0; index < matches->size(); ++index) {
            const std::size_t candidate = (*matches)[index];
            if (files[groups_[candidate].canonicalIndex].content == file.content) {
                groupIndex = candidate;
                break;
            }
        }
        if (groupIndex == groups_.size()) {
            groups_.append(DuplicateGroup{fileIndex, {}});
            matches->append(groupIndex);
        } else {
            groups_[groupIndex].aliasIndices.append(fileIndex);
        }
        byId_.insert(file.id, {groupIndex, fileIndex});
    }
}

void DuplicateDetector::clear() noexcept {
    groups_.clear();
    byId_.clear();
}

const DuplicateGroup* DuplicateDetector::groupForId(std::size_t id) const {
    const FileIndex* index = byId_.find(id);
    return index ? &groups_[index->group] : nullptr;
}

const FileRecord* DuplicateDetector::fileForId(const DynamicArray<FileRecord>& files,
                                              std::size_t id) const {
    const FileIndex* index = byId_.find(id);
    return index ? &files[index->file] : nullptr;
}
