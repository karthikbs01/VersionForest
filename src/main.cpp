#include "AnalysisDisplay.h"
#include "Benchmark.h"
#include "FileScanner.h"
#include "NewFile.h"
#include "Similarity.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

bool useColor() {
#ifdef _WIN32
    wchar_t terminal[5]{};
    if (GetEnvironmentVariableW(L"NO_COLOR", nullptr, 0) != 0 ||
        (GetEnvironmentVariableW(L"TERM", terminal, 5) == 4 &&
         std::wstring_view(terminal, 4) == L"dumb")) {
        return false;
    }
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    return GetConsoleMode(output, &mode) &&
           SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
    const char* terminal = std::getenv("TERM");
    if (std::getenv("NO_COLOR") || (terminal && std::string_view(terminal) == "dumb")) {
        return false;
    }
    return isatty(STDOUT_FILENO) != 0;
#endif
}

void displayMenu(bool color) {
    const char* green = color ? "\x1b[38;5;29m" : "";
    const char* reset = color ? "\x1b[0m" : "";
    std::cout << '\n' << green << "VersionForest\n"
              << "----------------------------------------------------------\n"
              << "Scan and analyze" << reset << '\n'
              << "  1 Scan directory            2 Scanned files\n"
                 "  3 Scan statistics           4 Exact duplicates\n"
                 "  5 Analyze versions\n\n"
              << green << "Explore" << reset << '\n'
              << "  6 Version trees             7 Search files and families\n"
                 "  8 Inspect version           9 Latest versions\n"
                 " 10 Compare two files\n\n"
              << green << "Tools" << reset << '\n'
              << " 11 Recover scanned version  12 Correct parent\n"
                 " 13 Run benchmarks            0 Exit\n\n"
                 "Select an option > ";
}

std::string_view trim(std::string_view input) {
    const auto first = input.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    return input.substr(first, input.find_last_not_of(" \t\r") - first + 1);
}

std::optional<std::size_t> parseNumber(std::string_view input) {
    input = trim(input);
    if (input.empty()) {
        return {};
    }
    std::size_t number = 0;
    const char* end = input.data() + input.size();
    const auto result = std::from_chars(input.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end) {
        return {};
    }
    return number;
}

bool readLine(const char* prompt, std::string& value) {
    std::cout << prompt;
    return static_cast<bool>(std::getline(std::cin, value));
}

std::string unquotePath(std::string path) {
    if (path.size() >= 2 && path.front() == '"' && path.back() == '"') {
        return path.substr(1, path.size() - 2);
    }
    return path;
}

std::optional<std::size_t> requestId(const char* prompt, bool allowRoot = false) {
    std::string input;
    if (!readLine(prompt, input)) {
        return {};
    }
    const auto id = parseNumber(input);
    if (!id || (!allowRoot && *id == 0)) {
        std::cout << (allowRoot ? "Enter a positive file ID or 0 for an independent root.\n"
                                : "Enter a positive file ID.\n");
        return {};
    }
    return id;
}

const FileRecord* requestFile(const FileScanner& scanner, const char* prompt) {
    const auto& files = scanner.files();
    if (files.size() == 0) {
        std::cout << "Scan a directory with supported files first.\n";
        return nullptr;
    }
    const auto id = requestId(prompt);
    if (!id) {
        return nullptr;
    }
    if (*id > files.size()) {
        std::cout << "Unknown file ID.\n";
        return nullptr;
    }
    // The scanner assigns consecutive IDs starting at 1.
    return &files[*id - 1];
}

void displayFiles(const DynamicArray<FileRecord>& files) {
    if (files.size() == 0) {
        std::cout << "No scanned files to display.\n";
        return;
    }

    for (std::size_t index = 0; index < files.size(); ++index) {
        const FileRecord& file = files[index];
        std::cout << file.id << ". " << file.filename << " (" << file.sizeBytes << " bytes)\n"
                  << "   " << file.fullPath.u8string() << '\n';
    }
}

void displayStatistics(const FileScanner& scanner) {
    const ScanStatistics& statistics = scanner.statistics();
    std::cout << "Files scanned: " << scanner.files().size() << '\n'
              << "Bytes read: " << statistics.bytesRead << '\n'
              << "Unsupported files skipped: " << statistics.unsupportedFiles << '\n'
              << "Oversized files skipped: " << statistics.oversizedFiles << '\n'
              << "Links or reparse points skipped: " << statistics.skippedLinks << '\n'
              << "Errors: " << statistics.errors << '\n';
}

void analyzeVersions(FileScanner& scanner, VersionAnalysis& analysis) {
    if (scanner.files().size() == 0) {
        std::cout << "Scan a directory with supported files first.\n";
        return;
    }
    std::string input;
    if (!readLine("Similarity threshold [0.50] > ", input)) {
        return;
    }
    double threshold = VersionAnalysis::defaultThreshold;
    if (!trim(input).empty()) {
        std::istringstream text(input);
        char trailing;
        if (!(text >> threshold) || (text >> trailing) || !std::isfinite(threshold) ||
            threshold < 0.0 || threshold > 1.0) {
            std::cout << "Enter a similarity threshold from 0 to 1.\n";
            return;
        }
    }
    const bool rebuilding = analysis.ready();
    analysis.build(scanner.files(), threshold);
    const auto& statistics = analysis.statistics();
    std::cout << "Analysis complete. Unique versions: " << analysis.forest().size() << '\n'
              << "Filename-candidate comparisons: " << statistics.filenameComparisons << '\n'
              << "Content fallback comparisons: " << statistics.fallbackComparisons << '\n'
              << "Pairs skipped by word-count bound: " << statistics.prunedPairs << '\n';
    if (rebuilding) {
        std::cout << "Reanalysis cleared any manual corrections.\n";
    }
}

void compareFiles(const FileScanner& scanner) {
    const auto* first = requestFile(scanner, "First file ID > ");
    if (!first) {
        return;
    }
    const auto* second = requestFile(scanner, "Second file ID > ");
    if (!second) {
        return;
    }
    const auto left = uniqueWords(first->content);
    const auto right = uniqueWords(second->content);
    std::ostringstream score;
    score << std::fixed << std::setprecision(3) << jaccardSimilarity(left, right);
    std::cout << '#' << first->id << ' ' << first->filename << " and #" << second->id << ' '
              << second->filename << '\n'
              << "Word-set Jaccard similarity: " << score.str() << '\n'
              << "Byte-for-byte match: " << (first->content == second->content ? "yes" : "no") << '\n';
}

void recoverVersion(const FileScanner& scanner) {
    std::cout << "Recovery exports content from this scan. Permanently deleted files are outside its scope.\n";
    const auto* file = requestFile(scanner, "Available version file ID > ");
    if (!file) {
        return;
    }
    std::string input;
    if (!readLine("New destination file path > ", input)) {
        return;
    }
    const std::filesystem::path destination = unquotePath(std::move(input));
    const auto result = writeNewVerifiedFile(destination, file->content);
    if (result.status != NewFileStatus::Written) {
        std::cout << result.message << '\n';
        return;
    }
    std::cout << "Recovered #" << file->id << " to " << destination.u8string() << ". Verified "
              << file->content.size() << " bytes.\n";
}

void correctParent(const FileScanner& scanner, VersionAnalysis& analysis) {
    std::cout << "Corrections are session-local. Rescanning or reanalyzing clears them.\n";
    const auto* file = requestFile(scanner, "Version file ID > ");
    if (!file) {
        return;
    }
    const auto parentId = requestId("New parent ID (0 for an independent root) > ", true);
    if (!parentId) {
        return;
    }

    const auto& files = scanner.files();
    const auto& duplicates = analysis.duplicates();
    const auto id = files[duplicates.groupForId(file->id)->canonicalIndex].id;
    std::size_t parent = 0;
    if (*parentId != 0) {
        const auto* group = duplicates.groupForId(*parentId);
        if (!group) {
            std::cout << "Unknown parent file ID.\n";
            return;
        }
        parent = files[group->canonicalIndex].id;
    }
    if (id != file->id || parent != *parentId) {
        std::cout << "Alias IDs resolved to canonical versions.\n";
    }
    const auto* oldParent = analysis.forest().find(id)->parent();
    if ((!oldParent && parent == 0) || (oldParent && oldParent->fileId() == parent)) {
        std::cout << "The selected version already has that placement.\n";
        return;
    }
    if (!analysis.reparent(id, parent)) {
        std::cout << "Correction would create a cycle. Choose a different parent.\n";
        return;
    }
    std::cout << "Manual correction applied. #" << id;
    if (parent == 0) {
        std::cout << " is an independent root.\n";
    } else {
        std::cout << " now has parent #" << parent << ".\n";
    }
}

void benchmark() {
    std::cout << "Running deterministic synthetic benchmarks...\n";
    const auto reports = runBenchmarks();
    displayBenchmarks(reports, std::cout);
    std::string error;
    const auto path = saveBenchmarkCsv(reports, "benchmarks", error);
    if (path.empty()) {
        std::cout << error << '\n';
        return;
    }
    std::cout << "CSV saved to " << path.generic_u8string() << '\n';
}

} // namespace

int main() {
    FileScanner scanner;
    VersionAnalysis analysis;
    const bool color = useColor();
    std::string choice;

    while (std::cin) {
        displayMenu(color);
        if (!std::getline(std::cin, choice)) {
            break;
        }
        const auto option = parseNumber(choice);
        if (!option || *option > 13) {
            std::cout << "Enter a menu option from 0 to 13.\n";
            continue;
        }
        if (!analysis.ready() && (*option == 6 || *option == 8 || *option == 9 || *option == 12)) {
            std::cout << "Analyze versions first (option 5).\n";
            continue;
        }

        switch (*option) {
        case 0:
            return 0;
        case 1: {
            std::string path;
            if (!readLine("Directory path > ", path)) {
                break;
            }
            analysis.clear();
            if (scanner.scan(unquotePath(std::move(path)), std::cout)) {
                std::cout << "Scan complete. Files scanned: " << scanner.files().size() << '\n';
            }
            break;
        }
        case 2:
            displayFiles(scanner.files());
            break;
        case 3:
            displayStatistics(scanner);
            break;
        case 4:
            if (analysis.ready()) {
                displayDuplicateGroups(scanner.files(), analysis.duplicates(), std::cout);
            } else {
                DuplicateDetector duplicates;
                duplicates.build(scanner.files());
                displayDuplicateGroups(scanner.files(), duplicates, std::cout);
            }
            break;
        case 5:
            analyzeVersions(scanner, analysis);
            break;
        case 6:
            displayVersionTrees(scanner.files(), analysis, std::cout);
            break;
        case 7: {
            if (scanner.files().size() == 0) {
                std::cout << "Scan a directory with supported files first.\n";
                break;
            }
            std::string query;
            if (readLine("Search filename, family name, or #ID > ", query)) {
                searchVersions(scanner.files(), analysis, trim(query), std::cout);
            }
            break;
        }
        case 8:
            if (const auto* file = requestFile(scanner, "File ID > ")) {
                inspectVersion(scanner.files(), analysis, file->id, std::cout);
            }
            break;
        case 9:
            displayLatestVersions(scanner.files(), analysis, std::cout);
            break;
        case 10:
            compareFiles(scanner);
            break;
        case 11:
            recoverVersion(scanner);
            break;
        case 12:
            correctParent(scanner, analysis);
            break;
        case 13:
            benchmark();
            break;
        }
    }
}
