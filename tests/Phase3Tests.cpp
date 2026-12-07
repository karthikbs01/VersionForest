#include "Benchmark.h"
#include "NewFile.h"
#include "VersionAnalysis.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {

namespace fs = std::filesystem;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class OutputFixture {
public:
    OutputFixture() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory = fs::temp_directory_path() / ("VersionForest output " + std::to_string(stamp));
        check(fs::create_directory(directory), "Could not create temporary output directory");
    }

    ~OutputFixture() {
        std::error_code error;
        fs::remove_all(directory, error);
    }

    fs::path directory;
};

std::string readBytes(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(input.good(), "Could not read the exported test file");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void verifyExclusiveExport() {
    const OutputFixture fixture;
    const auto path = fixture.directory / "recovered bytes.txt";
    std::string content;
    for (int index = 0; index < 3000; ++index) {
        content.append("x\r\n\0\x1a", 5);
    }
    check(writeNewVerifiedFile(path, content).status == NewFileStatus::Written, "Binary export failed");
    check(readBytes(path) == content, "Export did not preserve all binary bytes");
    const auto timestamp = fs::last_write_time(path);
    check(writeNewVerifiedFile(path, "replacement").status == NewFileStatus::AlreadyExists,
          "Exclusive create accepted an existing destination");
    check(readBytes(path) == content && fs::last_write_time(path) == timestamp,
          "A refused export modified the original bytes or date");
    const auto empty = fixture.directory / "empty.txt";
    check(writeNewVerifiedFile(empty, {}).status == NewFileStatus::Written && fs::file_size(empty) == 0,
          "Empty export could not be verified");
    check(writeNewVerifiedFile(fixture.directory / "missing" / "file.txt", "text").status == NewFileStatus::Failed,
          "An export unexpectedly created a missing parent directory");
    check(writeNewVerifiedFile({}, "text").status == NewFileStatus::Failed, "Empty path was accepted");
    const fs::path nullPath = fixture.directory / std::string("empty.txt\0truncated", 19);
    check(writeNewVerifiedFile(nullPath, "text").status == NewFileStatus::Failed,
          "An embedded null was accepted in the destination path");
#ifdef _WIN32
    check(writeNewVerifiedFile(fixture.directory / "empty.txt:new_stream", "text").status == NewFileStatus::Failed,
          "Creating an alternate stream on an existing file was allowed");
#endif
}

void verifyBenchmark() {
    const auto reports = runBenchmarks();
    check(reports.size() == 3, "Expected three benchmark scenarios");
    for (std::size_t index = 0; index < reports.size(); ++index) {
        const auto& report = reports[index];
        check(report.files > report.versions && report.versions > 0, "Benchmark aliases were counted as versions");
        check(report.exhaustive.comparisons == report.versions * (report.versions - 1) / 2,
              "Exhaustive mode did not score all unordered pairs");
        check(report.exhaustive.correctParents == report.versions &&
              report.exhaustive.relationships == report.expectedRelationships,
              "Exhaustive assignments differed from synthetic ground truth");
        check(report.exhaustive.medianMilliseconds > 0 && report.guided.medianMilliseconds > 0,
              "A measured runtime was missing");
    }
    check(reports[0].guided.comparisons < reports[0].exhaustive.comparisons &&
          reports[0].matchingParents == reports[0].versions, "Stable-name scenario changed ground truth");
    check(reports[1].guided.comparisons == reports[1].exhaustive.comparisons &&
          reports[1].matchingParents == reports[1].versions, "Renamed scenario did not exercise exhaustive fallback");
    check(reports[2].matchingParents < reports[2].versions &&
          reports[2].guided.correctRelationships < reports[2].expectedRelationships,
          "Misleading filenames did not expose the candidate trade-off");

    const OutputFixture fixture;
    std::string error;
    const auto first = saveBenchmarkCsv(reports, fixture.directory, error);
    const auto second = saveBenchmarkCsv(reports, fixture.directory, error);
    check(!first.empty() && !second.empty() && first != second && error.empty(),
          "Repeat benchmarks did not receive distinct output paths");
    const auto csv = readBytes(first);
    check(csv == readBytes(second) && csv.find("parent_agreement") != std::string::npos &&
          csv.find("misleading_names,trie_guided,") != std::string::npos,
          "Benchmark CSV was changed or is missing fields");
}

} // namespace

int main() {
    try {
        verifyExclusiveExport();
        std::cout << "PASS binary recovery, empty export, no-overwrite protection and invalid destinations\n";
        verifyBenchmark();
        std::cout << "PASS exhaustive pair counts, synthetic ground truth, rename fallback, misleading names and CSV\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
    return 0;
}
