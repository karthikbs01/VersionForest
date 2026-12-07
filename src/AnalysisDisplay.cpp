#include "AnalysisDisplay.h"
#include "FilenameNormalization.h"
#include "TextCharacters.h"

#include <charconv>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>

namespace {

void writeName(const FileRecord& file, std::ostream& output) {
    output << '#' << file.id << ' ' << file.filename;
}

void writeScore(const VersionRelationship& relationship, std::ostream& output) {
    if (relationship.manual) {
        output << " [manual relationship]";
        return;
    }
    std::ostringstream formatted;
    formatted << std::fixed << std::setprecision(3) << relationship.similarity;
    output << " [inferred, Jaccard " << formatted.str();
    if (relationship.uncertain()) {
        output << ", uncertain";
    }
    output << ']';
}

void writeEvidence(const VersionRelationship& relationship, std::ostream& output) {
    if (relationship.manual) {
        return;
    }
    output << "    Evidence: " << (relationship.contentOnly ? "content fallback" : "filename and content");
    if (relationship.explicitVersionOrder) {
        output << ", version indicators agree with this direction";
    }
    if (relationship.equalTimestamps) {
        output << ", same modification timestamp";
    }
    if (relationship.conflictingVersionOrder) {
        output << ", version indicators disagree with timestamp order";
    }
    if (relationship.closeAlternative) {
        output << ", another candidate scored within 0.05";
    }
    if (relationship.shortContent) {
        output << ", fewer than three distinct words in one file";
    }
    output << '\n';
}

const FileRecord& recordFor(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                            std::size_t id) {
    return *analysis.duplicates().fileForId(files, id);
}

std::string modificationTime(std::filesystem::file_time_type timestamp) {
    using FileClock = std::filesystem::file_time_type::clock;
    using Seconds = std::chrono::duration<long double>;
    // C++17 leaves the filesystem clock's epoch implementation-defined.
    const auto elapsed = Seconds(timestamp.time_since_epoch()) -
                         Seconds(FileClock::now().time_since_epoch());
    const auto system = Seconds(std::chrono::system_clock::now().time_since_epoch());
    const auto seconds = std::round((elapsed + system).count());
    if (seconds < static_cast<long double>(std::numeric_limits<std::time_t>::lowest()) ||
        seconds >= static_cast<long double>(std::numeric_limits<std::time_t>::max())) {
        return "Unavailable";
    }
    const auto time = static_cast<std::time_t>(seconds);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &time) != 0) {
#else
    if (!localtime_r(&time, &local)) {
#endif
        return "Unavailable";
    }
    std::ostringstream formatted;
    formatted << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return formatted.str();
}

std::string asciiLowercase(std::string_view text) {
    std::string lower;
    lower.reserve(text.size());
    for (unsigned char character : text) {
        lower += lowerAscii(character);
    }
    return lower;
}

void writeTreeNodes(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                    const DynamicArray<const VersionNode*>& order, bool descendantsOnly,
                    std::ostream& output) {
    DynamicArray<const VersionNode*> path;
    for (std::size_t index = 0; index < order.size(); ++index) {
        const VersionNode* node = order[index];
        while (path.size() != 0 && path[path.size() - 1] != node->parent()) {
            path.popBack();
        }
        if (descendantsOnly && index == 0) {
            path.append(node);
            continue;
        }
        std::string indent;
        if (path.size() != 0) {
            for (std::size_t ancestor = 1; ancestor < path.size(); ++ancestor) {
                indent += path[ancestor]->nextSibling() ? "|   " : "    ";
            }
            output << indent << (node->nextSibling() ? "|-- " : "`-- ");
        }
        writeName(recordFor(files, analysis, node->fileId()), output);
        if (node->parent()) {
            writeScore(node->relationship(), output);
        } else if (node->relationship().manual) {
            output << " [manual root]";
        }
        if (node->isBranch()) {
            output << " [branch]";
        } else if (node->isLeaf()) {
            output << " [leaf/latest]";
        }
        const auto& aliases = node->aliasIds();
        if (aliases.size() != 0) {
            output << " (aliases: ";
            for (std::size_t alias = 0; alias < aliases.size(); ++alias) {
                if (alias != 0) {
                    output << ", ";
                }
                writeName(recordFor(files, analysis, aliases[alias]), output);
            }
            output << ')';
        }
        output << '\n';
        if (descendantsOnly && !node->relationship().manual) {
            output << indent;
            writeEvidence(node->relationship(), output);
        }
        path.append(node);
    }
}

} // namespace

void displayDuplicateGroups(const DynamicArray<FileRecord>& files, const DuplicateDetector& duplicates,
                            std::ostream& output) {
    bool found = false;
    const auto& groups = duplicates.groups();
    for (std::size_t index = 0; index < groups.size(); ++index) {
        const auto& group = groups[index];
        if (group.aliasIndices.size() == 0) {
            continue;
        }
        found = true;
        const FileRecord& canonical = files[group.canonicalIndex];
        output << "Canonical ";
        writeName(canonical, output);
        output << " (" << canonical.fullPath.u8string() << ")\n";
        for (std::size_t alias = 0; alias < group.aliasIndices.size(); ++alias) {
            const FileRecord& file = files[group.aliasIndices[alias]];
            output << "  Alias ";
            writeName(file, output);
            output << " (" << file.fullPath.u8string() << ")\n";
        }
    }
    if (!found) {
        output << "No exact duplicate groups.\n";
    }
}

void displayVersionTrees(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                         std::ostream& output) {
    const auto order = analysis.forest().depthFirst();
    if (order.size() == 0) {
        output << "No versions to display.\n";
        return;
    }

    output << "Version trees\nInferred and manually corrected relationships are labeled.\n";
    writeTreeNodes(files, analysis, order, false, output);
}

void inspectVersion(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                    std::size_t id, std::ostream& output) {
    const auto* group = analysis.duplicates().groupForId(id);
    if (!group) {
        output << "Unknown file ID.\n";
        return;
    }
    const auto& canonical = files[group->canonicalIndex];
    const auto& requested = recordFor(files, analysis, id);
    writeName(requested, output);
    std::ostringstream hash;
    hash << std::hex << std::setfill('0') << std::setw(16) << requested.contentHash;
    output << '\n' << "  Path                 " << requested.fullPath.u8string() << '\n'
           << "  Size                 " << requested.sizeBytes << " bytes\n"
           << "  Extension            " << requested.extension << '\n'
           << "  Modified (local)     " << modificationTime(requested.lastModified) << '\n'
           << "  Normalized name      " << requested.normalizedFilename << '\n'
           << "  FNV-1a hash          " << hash.str() << '\n';
    if (id != canonical.id) {
        output << "Exact duplicate alias of ";
        writeName(canonical, output);
        output << '\n';
    }
    const VersionNode* node = analysis.forest().find(canonical.id);
    if (!node->parent()) {
        output << (node->relationship().manual ? "Independent root (manual correction).\n"
                                               : "Root of a document family.\n");
    }

    output << "Ancestors (nearest first)\n";
    if (!node->parent()) {
        output << "  None\n";
    }
    for (auto* child = node; child->parent(); child = child->parent()) {
        output << "  ";
        writeName(recordFor(files, analysis, child->parent()->fileId()), output);
        writeScore(child->relationship(), output);
        output << '\n';
        writeEvidence(child->relationship(), output);
    }
    output << "Descendants\n";
    if (node->isLeaf()) {
        output << "  None\n";
    } else {
        writeTreeNodes(files, analysis, analysis.forest().depthFirst(canonical.id), true, output);
    }
    output << "Aliases\n";
    if (group->aliasIndices.size() == 0) {
        output << "  None\n";
    }
    for (std::size_t index = 0; index < group->aliasIndices.size(); ++index) {
        const FileRecord& alias = files[group->aliasIndices[index]];
        output << "  ";
        writeName(alias, output);
        output << " (" << alias.fullPath.u8string() << ")\n";
    }
    const auto latest = analysis.forest().latestVersions(canonical.id);
    output << "Latest available per branch:";
    for (std::size_t index = 0; index < latest.size(); ++index) {
        output << " #" << latest[index]->fileId();
    }
    output << '\n';
}

void searchVersions(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                    std::string_view query, std::ostream& output) {
    if (query.empty()) {
        output << "Enter a filename, family name, or #ID.\n";
        return;
    }
    std::size_t requestedId = 0;
    const bool byId = query.front() == '#';
    if (byId) {
        const char* end = query.data() + query.size();
        const auto parsed = std::from_chars(query.data() + 1, end, requestedId);
        if (parsed.ec != std::errc{} || parsed.ptr != end || requestedId == 0) {
            output << "Use # followed by a positive file ID.\n";
            return;
        }
    }
    const auto text = asciiLowercase(query);
    DynamicArray<const FileRecord*> matches;
    for (std::size_t index = 0; index < files.size(); ++index) {
        const auto& file = files[index];
        if (byId ? file.id == requestedId : asciiLowercase(file.filename).find(text) != std::string::npos) {
            matches.append(&file);
        }
    }
    if (!byId && matches.size() == 0) {
        const auto key = normalizeFilename(query).key;
        for (std::size_t index = 0; !key.empty() && index < files.size(); ++index) {
            const auto& file = files[index];
            const auto label = analysis.ready() ? file.normalizedFilename : normalizeFilename(file.filename).key;
            if (label.find(key) != std::string::npos) {
                matches.append(&file);
            }
        }
    }

    HashTable<std::size_t, bool> seenRoots;
    DynamicArray<std::size_t> roots;
    for (std::size_t index = 0; index < matches.size(); ++index) {
        const auto& file = *matches[index];
        writeName(file, output);
        if (analysis.ready()) {
            const auto& canonical = files[analysis.duplicates().groupForId(file.id)->canonicalIndex];
            const auto* root = analysis.forest().find(canonical.id);
            while (root->parent()) {
                root = root->parent();
            }
            if (file.id != canonical.id) {
                output << " [alias of #" << canonical.id << ']';
            }
            output << " [family #" << root->fileId() << ']';
            if (seenRoots.insert(root->fileId(), true)) {
                roots.append(root->fileId());
            }
        }
        output << "\n   " << file.fullPath.u8string() << '\n';
    }
    if (matches.size() == 0) {
        output << "No matching files or families.\n";
    } else if (roots.size() != 0) {
        output << "Matching families\n";
        for (std::size_t index = 0; index < roots.size(); ++index) {
            output << "  ";
            writeName(recordFor(files, analysis, roots[index]), output);
            output << '\n';
        }
    } else {
        output << "Analyze versions to see document family membership.\n";
    }
}

void displayLatestVersions(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                           std::ostream& output) {
    if (!analysis.forest().firstRoot()) {
        output << "No versions to display.\n";
        return;
    }
    output << "Latest available versions by branch\n";
    for (auto* root = analysis.forest().firstRoot(); root; root = root->nextSibling()) {
        output << "Family ";
        writeName(recordFor(files, analysis, root->fileId()), output);
        output << '\n';
        const auto leaves = analysis.forest().latestVersions(root->fileId());
        for (std::size_t index = 0; index < leaves.size(); ++index) {
            output << "  ";
            writeName(recordFor(files, analysis, leaves[index]->fileId()), output);
            output << '\n';
        }
    }
}
