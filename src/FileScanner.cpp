#include "FileScanner.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <ostream>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string lowercaseExtension(const fs::path& path) {
    std::string extension = path.extension().u8string();
    for (char& character : extension) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return extension;
}

} // namespace

FileScanner::FileScanner(std::uintmax_t maxFileSize) : maxFileSize_(maxFileSize) {}

bool FileScanner::scan(const fs::path& directory, std::ostream& diagnostics) {
    files_.clear();
    statistics_ = {};

    if (directory.empty()) {
        reportError(directory, "enter a directory path", diagnostics);
        return false;
    }

    std::error_code error;
    const fs::path absolutePath = fs::absolute(directory, error);
    if (error) {
        reportError(directory, error.message(), diagnostics);
        return false;
    }

    // Check parent components before opening the requested directory.
    fs::path root = absolutePath.root_path();
    fs::file_status status = inspect(root, diagnostics);
    for (const fs::path& component : absolutePath.relative_path()) {
        if (!fs::is_directory(status)) {
            break;
        }
        if (component.empty()) {
            continue;
        }
        root /= component;
        status = inspect(root, diagnostics);
    }
    if (status.type() == fs::file_type::none) {
        return false;
    }
    if (!fs::is_directory(status)) {
        reportError(root, "expected a directory", diagnostics);
        return false;
    }

    DynamicArray<fs::path> paths;
    if (!collectFiles(root.lexically_normal(), paths, diagnostics)) {
        return false;
    }

    // Directory iteration order varies by filesystem. Sort before assigning IDs.
    if (paths.size() > 1) {
        std::sort(paths.data(), paths.data() + paths.size());
    }
    for (std::size_t index = 0; index < paths.size(); ++index) {
        readFile(paths[index], diagnostics);
    }
    return true;
}

fs::file_status FileScanner::inspect(const fs::path& path, std::ostream& diagnostics) {
    std::error_code error;
    const fs::file_status status = fs::symlink_status(path, error);
    if (error) {
        reportError(path, error.message(), diagnostics);
        return {};
    }

    bool link = fs::is_symlink(status);
#ifdef _WIN32
    // A Windows junction can appear as an ordinary directory in symlink_status.
    if (!link) {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
            reportError(path, error.message(), diagnostics);
            return {};
        }
        link = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    }
#endif

    if (link) {
        ++statistics_.skippedLinks;
        diagnostics << "Skipped link or reparse point: " << path.u8string() << '\n';
        return {};
    }
    return status;
}

bool FileScanner::collectFiles(const fs::path& directory, DynamicArray<fs::path>& paths,
                               std::ostream& diagnostics) {
    std::error_code error;
    fs::directory_iterator entry(directory, error);
    if (error) {
        reportError(directory, error.message(), diagnostics);
        return false;
    }

    const fs::directory_iterator end;
    while (entry != end) {
        const fs::path& path = entry->path();
        const fs::file_status status = inspect(path, diagnostics);
        if (fs::is_directory(status)) {
            collectFiles(path, paths, diagnostics);
        } else if (fs::is_regular_file(status)) {
            const std::string extension = lowercaseExtension(path);
            if (extension == ".txt" || extension == ".md" || extension == ".csv") {
                paths.append(path);
            } else {
                ++statistics_.unsupportedFiles;
                diagnostics << "Skipped unsupported extension: " << path.u8string() << '\n';
            }
        } else if (status.type() != fs::file_type::none) {
            ++statistics_.unsupportedFiles;
            diagnostics << "Skipped unsupported file type: " << path.u8string() << '\n';
        }

        entry.increment(error);
        if (error) {
            reportError(directory, error.message(), diagnostics);
            break;
        }
    }
    return true;
}

void FileScanner::readFile(const fs::path& path, std::ostream& diagnostics) {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(path, error);
    if (error) {
        reportError(path, error.message(), diagnostics);
        return;
    }
    if (size > maxFileSize_) {
        reportOversized(path, diagnostics);
        return;
    }

    const auto lastModified = fs::last_write_time(path, error);
    if (error) {
        reportError(path, error.message(), diagnostics);
        return;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        reportError(path, "could not open file for reading", diagnostics);
        return;
    }

    FileRecord record;
    if (size > record.content.max_size()) {
        reportError(path, "file is too large to store in memory", diagnostics);
        return;
    }
    record.content.reserve(static_cast<std::size_t>(size));
    char buffer[8192];
    while (input) {
        input.read(buffer, sizeof(buffer));
        const auto bytesRead = static_cast<std::size_t>(input.gcount());
        // The file may have grown since file_size was checked.
        if (bytesRead > maxFileSize_ - record.content.size()) {
            reportOversized(path, diagnostics);
            return;
        }
        if (bytesRead > record.content.max_size() - record.content.size()) {
            reportError(path, "file is too large to store in memory", diagnostics);
            return;
        }
        record.content.append(buffer, bytesRead);
    }
    if (input.bad() || !input.eof()) {
        reportError(path, "could not finish reading file", diagnostics);
        return;
    }

    record.id = files_.size() + 1;
    record.filename = path.filename().u8string();
    record.fullPath = path;
    record.extension = lowercaseExtension(path);
    const auto bytesStored = record.content.size();
    record.sizeBytes = bytesStored;
    record.lastModified = lastModified;
    files_.append(std::move(record));
    statistics_.bytesRead += bytesStored;
}

void FileScanner::reportError(const fs::path& path, const std::string& reason,
                              std::ostream& diagnostics) {
    ++statistics_.errors;
    diagnostics << "Error: " << reason;
    if (!path.empty()) {
        diagnostics << " (" << path.u8string() << ')';
    }
    diagnostics << '\n';
}

void FileScanner::reportOversized(const fs::path& path, std::ostream& diagnostics) {
    ++statistics_.oversizedFiles;
    diagnostics << "Skipped file over " << maxFileSize_ << " bytes: " << path.u8string() << '\n';
}
