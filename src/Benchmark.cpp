#include "Benchmark.h"

#include "NewFile.h"
#include "VersionAnalysis.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <system_error>

namespace {

constexpr std::size_t trials = 5;
constexpr auto noAssignment = std::numeric_limits<std::size_t>::max();

struct Dataset {
    std::string name;
    DynamicArray<FileRecord> files;
    DynamicArray<std::size_t> expectedParents;

    std::size_t add(std::string filename, std::string content, int hour, std::size_t parent) {
        FileRecord file;
        file.id = files.size() + 1;
        file.filename = std::move(filename);
        file.extension = ".txt";
        file.content = std::move(content);
        file.sizeBytes = file.content.size();
        file.lastModified = std::filesystem::file_time_type{} + std::chrono::hours(hour);
        files.append(std::move(file));
        expectedParents.append(parent);
        return files.size();
    }
};

Dataset familyDataset(const std::string& label, int families, bool renamed) {
    Dataset dataset{label, {}, {}};
    for (int family = 1; family <= families; ++family) {
        const std::string familyName = std::to_string(family);
        const std::string token = "group" + familyName + "word";
        std::string initial;
        for (int word = 0; word < 16; ++word) {
            initial += token + std::to_string(word) + ' ';
        }
        DynamicArray<std::size_t> versions;
        for (int revision = 0; revision < 8; ++revision) {
            // The last revision branches from the same parent as its sibling.
            const auto parent = revision == 0 ? 0 : versions[versions.size() - (revision == 7 ? 2 : 1)];
            std::string content = parent == 0 ? initial : dataset.files[parent - 1].content;
            content += token + "edit" + std::to_string(revision) + ' ' +
                       token + "detail" + std::to_string(revision) + ' ';
            const auto version = std::to_string(revision + 1);
            const auto filename = renamed ? "transcript_" + familyName + "_batch_" + version
                                          : "family_" + familyName + "_v" + version;
            versions.append(dataset.add(filename + ".txt", std::move(content), revision, parent));
        }
        if (family % 3 == 0) {
            const auto canonical = versions[versions.size() - 1];
            auto alias = dataset.files[canonical - 1].filename;
            alias.insert(alias.size() - 4, "_copy");
            dataset.add(std::move(alias), dataset.files[canonical - 1].content, 8, 0);
        }
    }
    return dataset;
}

Dataset misleadingDataset() {
    Dataset dataset = familyDataset("misleading_names", 8, false);
    const std::string shared = "meeting agenda update plan measure quarter account office team schedule approval index ";
    const std::string subject = shared + "orchard seeds garden hedge watering harvest ";
    const std::string decoy = shared + "route lane vehicle highway asphalt signal bridge ";
    const auto correctParent = dataset.add("orchard_v1.txt", subject, 0, 0);
    const auto decoyParent = dataset.add("roadworks_v1.txt", decoy, 0, 0);
    dataset.add("roadworks_v2.txt", subject + "route lane vehicle ", 1, correctParent);
    dataset.add("roadworks_v3.txt", decoy + "traffic ", 2, decoyParent);
    return dataset;
}

struct Measurement {
    double times[trials]{};
    DynamicArray<std::size_t> parents;
    BenchmarkMethod method;
};

void measure(const Dataset& dataset, AnalysisMode mode, std::size_t trial, Measurement& measurement) {
    auto records = dataset.files;
    VersionAnalysis analysis;
    const auto start = std::chrono::steady_clock::now();
    analysis.build(records, VersionAnalysis::defaultThreshold, mode);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    measurement.times[trial] = std::chrono::duration<double, std::milli>(elapsed).count();
    if (trial != 0) {
        return;
    }

    const auto& stats = analysis.statistics();
    auto& result = measurement.method;
    result.comparisons = stats.exhaustiveComparisons + stats.filenameComparisons + stats.fallbackComparisons;
    for (std::size_t index = 0; index < dataset.files.size(); ++index) {
        measurement.parents.append(noAssignment);
    }
    const auto nodes = analysis.forest().depthFirst();
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto* node = nodes[index];
        const auto slot = node->fileId() - 1;
        const auto parent = node->parent() ? node->parent()->fileId() : 0;
        measurement.parents[slot] = parent;
        if (parent != 0) {
            ++result.relationships;
        }
        if (parent == dataset.expectedParents[slot]) {
            ++result.correctParents;
            if (parent != 0) {
                ++result.correctRelationships;
            }
        }
    }
}

BenchmarkReport compareMethods(const Dataset& dataset) {
    Measurement exhaustive;
    Measurement guided;
    for (std::size_t trial = 0; trial < trials; ++trial) {
        if (trial % 2 == 0) {
            measure(dataset, AnalysisMode::Exhaustive, trial, exhaustive);
            measure(dataset, AnalysisMode::TrieGuided, trial, guided);
        } else {
            measure(dataset, AnalysisMode::TrieGuided, trial, guided);
            measure(dataset, AnalysisMode::Exhaustive, trial, exhaustive);
        }
    }
    std::sort(exhaustive.times, exhaustive.times + trials);
    std::sort(guided.times, guided.times + trials);
    exhaustive.method.medianMilliseconds = exhaustive.times[trials / 2];
    guided.method.medianMilliseconds = guided.times[trials / 2];

    BenchmarkReport report;
    report.dataset = dataset.name;
    report.files = dataset.files.size();
    for (std::size_t index = 0; index < report.files; ++index) {
        if (exhaustive.parents[index] != noAssignment) {
            ++report.versions;
            if (exhaustive.parents[index] == guided.parents[index]) {
                ++report.matchingParents;
            }
            if (dataset.expectedParents[index] != 0) {
                ++report.expectedRelationships;
            }
        }
    }
    report.exhaustive = exhaustive.method;
    report.guided = guided.method;
    return report;
}

void writeRate(std::ostream& output, std::size_t numerator, std::size_t denominator) {
    if (denominator == 0) {
        output << "NA";
    } else {
        output << static_cast<double>(numerator) / static_cast<double>(denominator);
    }
}

void writeCsvRow(const BenchmarkReport& report, const char* method, const BenchmarkMethod& result,
                 std::ostream& output) {
    output << report.dataset << ',' << method << ',' << report.files << ',' << report.versions << ','
           << result.comparisons << ',' << result.medianMilliseconds << ',' << result.relationships << ','
           << report.matchingParents << ',';
    writeRate(output, report.matchingParents, report.versions);
    output << ',' << result.correctParents << ',';
    writeRate(output, result.correctParents, report.versions);
    output << ',' << result.correctRelationships << ',' << report.expectedRelationships << ',';
    writeRate(output, result.correctRelationships, result.relationships);
    output << ',';
    writeRate(output, result.correctRelationships, report.expectedRelationships);
    output << ',' << trials << ',' << VersionAnalysis::defaultThreshold << '\n';
}

} // namespace

DynamicArray<BenchmarkReport> runBenchmarks() {
    DynamicArray<BenchmarkReport> reports;
    reports.append(compareMethods(familyDataset("stable_names", 12, false)));
    reports.append(compareMethods(familyDataset("renamed_files", 12, true)));
    reports.append(compareMethods(misleadingDataset()));
    return reports;
}

void displayBenchmarks(const DynamicArray<BenchmarkReport>& reports, std::ostream& output) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(3);
    text << "Median of " << trials << " runs per method. Jaccard threshold "
         << VersionAnalysis::defaultThreshold << ".\n";
    for (std::size_t index = 0; index < reports.size(); ++index) {
        const auto& report = reports[index];
        text << '\n' << report.dataset << "  |  " << report.files << " files, " << report.versions
             << " unique versions\n";
        const auto display = [&](const char* label, const BenchmarkMethod& method) {
            text << "  " << label << "   " << method.comparisons << " comparisons, "
                 << method.medianMilliseconds << " ms, " << method.relationships << " inferred edges, "
                 << method.correctRelationships << '/' << report.expectedRelationships << " true edges\n";
        };
        display("Exhaustive", report.exhaustive);
        display("Trie guided", report.guided);
        text << "  Parent agreement " << report.matchingParents << '/' << report.versions << '\n';
        if (report.guided.medianMilliseconds > report.exhaustive.medianMilliseconds) {
            text << "  Trie guided was slower on this run.\n";
        }
        if (report.guided.correctRelationships < report.exhaustive.correctRelationships) {
            text << "  Trie guided missed true parents found by exhaustive comparison.\n";
        }
    }
    output << text.str();
}

std::filesystem::path saveBenchmarkCsv(const DynamicArray<BenchmarkReport>& reports,
                                       const std::filesystem::path& folder, std::string& error) {
    error.clear();
    std::error_code folderError;
    std::filesystem::create_directories(folder, folderError);
    if (folderError) {
        error = "Could not create benchmark directory. " + folderError.message();
        return {};
    }

    std::ostringstream csv;
    csv.imbue(std::locale::classic());
    csv << std::fixed << std::setprecision(6)
        << "dataset,method,files,unique_versions,similarity_comparisons,median_ms,inferred_relationships,"
           "matching_parents,parent_agreement,correct_parents,parent_accuracy,correct_relationships,"
           "expected_relationships,precision,recall,trials,threshold\n";
    for (std::size_t index = 0; index < reports.size(); ++index) {
        const auto& report = reports[index];
        writeCsvRow(report, "exhaustive", report.exhaustive, csv);
        writeCsvRow(report, "trie_guided", report.guided, csv);
    }

    const auto bytes = csv.str();
    for (int run = 1; run <= 1000; ++run) {
        const auto suffix = run == 1 ? std::string{} : "_" + std::to_string(run);
        const auto destination = folder / ("versionforest_benchmark" + suffix + ".csv");
        const auto result = writeNewVerifiedFile(destination, bytes);
        if (result.status == NewFileStatus::Written) {
            return destination;
        }
        if (result.status == NewFileStatus::Failed) {
            error = result.message;
            return {};
        }
    }
    error = "No available benchmark filename in the output directory.";
    return {};
}
