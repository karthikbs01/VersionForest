#ifndef VERSIONFOREST_BENCHMARK_H
#define VERSIONFOREST_BENCHMARK_H

#include "DynamicArray.h"

#include <filesystem>
#include <iosfwd>
#include <string>

struct BenchmarkMethod {
    std::size_t comparisons = 0;
    double medianMilliseconds = 0.0;
    std::size_t relationships = 0;
    std::size_t correctParents = 0;
    std::size_t correctRelationships = 0;
};

struct BenchmarkReport {
    std::string dataset;
    std::size_t files = 0;
    std::size_t versions = 0;
    std::size_t expectedRelationships = 0;
    std::size_t matchingParents = 0;
    BenchmarkMethod exhaustive;
    BenchmarkMethod guided;
};

DynamicArray<BenchmarkReport> runBenchmarks();
void displayBenchmarks(const DynamicArray<BenchmarkReport>& reports, std::ostream& output);
// Returns the newly created CSV path, or an empty path and an error message.
std::filesystem::path saveBenchmarkCsv(const DynamicArray<BenchmarkReport>& reports,
                                       const std::filesystem::path& folder, std::string& error);

#endif
