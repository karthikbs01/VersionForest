#ifndef VERSIONFOREST_FILE_SCANNER_H
#define VERSIONFOREST_FILE_SCANNER_H

#include "DynamicArray.h"
#include "FileRecord.h"

#include <iosfwd>

struct ScanStatistics {
    std::uintmax_t bytesRead = 0;
    std::size_t unsupportedFiles = 0;
    std::size_t oversizedFiles = 0;
    std::size_t skippedLinks = 0;
    std::size_t errors = 0;
};

class FileScanner {
public:
    explicit FileScanner(std::uintmax_t maxFileSize = 5 * 1024 * 1024);

    // Starts a fresh scan. Returns false if the requested directory cannot be opened.
    bool scan(const std::filesystem::path& directory, std::ostream& diagnostics);

    DynamicArray<FileRecord>& files() noexcept { return files_; }
    const DynamicArray<FileRecord>& files() const noexcept { return files_; }
    const ScanStatistics& statistics() const noexcept { return statistics_; }

private:
    // Returns an empty status for an entry that cannot be inspected or is a link.
    std::filesystem::file_status inspect(const std::filesystem::path& path,
                                        std::ostream& diagnostics);
    bool collectFiles(const std::filesystem::path& directory,
                      DynamicArray<std::filesystem::path>& paths, std::ostream& diagnostics);
    void readFile(const std::filesystem::path& path, std::ostream& diagnostics);
    void reportError(const std::filesystem::path& path, const std::string& reason,
                     std::ostream& diagnostics);
    void reportOversized(const std::filesystem::path& path, std::ostream& diagnostics);

    std::uintmax_t maxFileSize_;
    DynamicArray<FileRecord> files_;
    ScanStatistics statistics_;
};

#endif
