#include "NewFile.h"

#include <cerrno>
#include <cstdio>
#include <memory>
#include <system_error>

#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#include <share.h>
#else
#include <unistd.h>
#endif

NewFileResult writeNewVerifiedFile(const std::filesystem::path& destination, std::string_view bytes) {
    if (destination.empty() || destination.filename().empty() ||
        destination.native().find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos) {
        return {NewFileStatus::Failed, "Enter a destination file path."};
    }

#ifdef _WIN32
    auto preferred = destination;
    preferred.make_preferred();
    // A stream name can add data to an existing file. Device paths are also excluded.
    if (preferred.relative_path().native().find(L':') != std::wstring::npos ||
        preferred.native().compare(0, 4, L"\\\\?\\") == 0 ||
        preferred.native().compare(0, 4, L"\\\\.\\") == 0) {
        return {NewFileStatus::Failed, "Choose an ordinary destination file path."};
    }
    int descriptor = -1;
    const int openError = _wsopen_s(&descriptor, preferred.c_str(),
                                   _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY,
                                   _SH_DENYWR, _S_IREAD | _S_IWRITE);
#else
    const int descriptor = open(destination.c_str(), O_CREAT | O_EXCL | O_RDWR, S_IRUSR | S_IWUSR);
    const int openError = descriptor == -1 ? errno : 0;
#endif
    if (openError != 0) {
        if (openError == EEXIST) {
            return {NewFileStatus::AlreadyExists, "Destination already exists. Choose a new path."};
        }
        return {NewFileStatus::Failed, "Could not create destination. " +
                                       std::error_code(openError, std::generic_category()).message()};
    }

#ifdef _WIN32
    std::FILE* file = _fdopen(descriptor, "r+b");
#else
    std::FILE* file = fdopen(descriptor, "r+b");
#endif
    if (!file) {
#ifdef _WIN32
        _close(descriptor);
#else
        close(descriptor);
#endif
        return {NewFileStatus::Failed, "Could not open the new file for writing. An empty file may remain."};
    }

    const auto closeFile = [](std::FILE* handle) noexcept { std::fclose(handle); };
    std::unique_ptr<std::FILE, decltype(closeFile)> stream(file, closeFile);
    if ((!bytes.empty() && std::fwrite(bytes.data(), 1, bytes.size(), file) != bytes.size()) ||
        std::fflush(file) != 0 || std::fseek(file, 0, SEEK_SET) != 0) {
        return {NewFileStatus::Failed, "Could not finish writing. The new file may be incomplete."};
    }

    char buffer[8192];
    while (!bytes.empty()) {
        const auto requested = bytes.size() < sizeof(buffer) ? bytes.size() : sizeof(buffer);
        const auto read = std::fread(buffer, 1, requested, file);
        if (read != requested || std::string_view(buffer, read) != bytes.substr(0, requested)) {
            return {NewFileStatus::Failed, "Byte verification failed. Check the new file."};
        }
        bytes.remove_prefix(read);
    }
    if (std::fgetc(file) != EOF || std::ferror(file)) {
        return {NewFileStatus::Failed, "Byte verification failed. Check the new file."};
    }
    if (std::fclose(stream.release()) != 0) {
        return {NewFileStatus::Failed, "Could not close the new file successfully."};
    }
    return {NewFileStatus::Written, {}};
}
