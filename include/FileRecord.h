#ifndef VERSIONFOREST_FILE_RECORD_H
#define VERSIONFOREST_FILE_RECORD_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

struct FileRecord {
    std::size_t id = 0;
    std::string filename;
    std::filesystem::path fullPath;
    std::string extension;
    std::string normalizedFilename;
    std::uintmax_t sizeBytes = 0;
    std::filesystem::file_time_type lastModified{};
    std::string content;
    std::uint64_t contentHash = 0;
};

#endif
