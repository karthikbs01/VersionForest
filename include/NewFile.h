#ifndef VERSIONFOREST_NEW_FILE_H
#define VERSIONFOREST_NEW_FILE_H

#include <filesystem>
#include <string>
#include <string_view>

enum class NewFileStatus { Written, AlreadyExists, Failed };

struct NewFileResult {
    NewFileStatus status;
    std::string message;
};

// Create exclusively and verify the complete contents using the same open file.
NewFileResult writeNewVerifiedFile(const std::filesystem::path& destination, std::string_view bytes);

#endif
