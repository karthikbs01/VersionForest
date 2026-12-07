#include "DuplicateDetector.h"
#include "FileScanner.h"
#include "FilenameNormalization.h"
#include "FilenameTrie.h"
#include "HashTable.h"
#include "Similarity.h"
#include "VersionAnalysis.h"
#include "VersionForest.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {

namespace fs = std::filesystem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename Range>
void expectIds(const Range& actual, std::initializer_list<std::size_t> expected) {
    require(actual.size() == expected.size(), "Unexpected number of IDs");
    std::size_t index = 0;
    for (auto id : expected) {
        require(actual[index++]->fileId() == id, "Unexpected traversal order");
    }
}

struct ConstantHasher {
    std::size_t operator()(unsigned int) const noexcept { return 7; }
};

struct Tracked {
    static int live;
    Tracked() { ++live; }
    ~Tracked() { --live; }
};
int Tracked::live = 0;

void testHashTable() {
    {
        HashTable<unsigned int, std::unique_ptr<Tracked>, ConstantHasher> table(1);
        for (unsigned int index = 0; index < 64; ++index) {
            require(table.insert(index, std::make_unique<Tracked>()), "Hash insertion failed");
        }
        require(table.bucketCount() > 1 && table.size() == 64 && Tracked::live == 64,
                "Hash resize lost stored objects");
        const Tracked* original = table.find(11)->get();
        const bool insertedDuplicate = table.insert(11, std::make_unique<Tracked>());
        require(!insertedDuplicate && table.find(11)->get() == original && Tracked::live == 64,
                "Duplicate key replaced a stored object");
        const auto& readOnly = table;
        require(readOnly.find(0) && readOnly.find(63) && !readOnly.find(1000), "Collision lookup failed");
        require(table.erase(32) && table.erase(63) && table.erase(0) && !table.erase(1000),
                "Hash chain deletion failed");
        require(table.size() == 61 && Tracked::live == 61 && !table.find(32) && table.find(33),
                "Chain deletion affected the wrong objects");
        table.clear();
        require(table.size() == 0 && Tracked::live == 0 && !table.find(33), "Hash clear leaked objects");
        require(table.insert(2, std::make_unique<Tracked>()), "Hash table was unusable after clear");
    }
    require(Tracked::live == 0, "Hash destructor leaked objects");
    require(fnv1aContentHash("") == 0xcbf29ce484222325ULL, "Invalid FNV-1a empty-string hash");
    require(fnv1aContentHash("hello") == 0xa430d84680aabd0bULL, "Invalid FNV-1a hello hash");
    require(fnv1aContentHash(std::string_view("a\0", 2)) != fnv1aContentHash("a"), "FNV ignored a null byte");
}

FileRecord makeRecord(std::size_t id, std::string filename, std::string content,
                      fs::file_time_type timestamp = {}) {
    FileRecord record;
    record.id = id;
    record.fullPath = fs::path("input") / filename;
    record.filename = std::move(filename);
    record.lastModified = timestamp;
    record.sizeBytes = content.size();
    record.content = std::move(content);
    return record;
}

std::uint64_t collide(std::string_view) {
    return 42;
}

void testDuplicates() {
    DynamicArray<FileRecord> files;
    files.append(makeRecord(9, "copy.txt", std::string("bytes\0here", 10)));
    files.append(makeRecord(7, "different.txt", std::string("bytes\0her!", 10)));
    files.append(makeRecord(2, "a.txt", std::string("bytes\0here", 10)));
    files.append(makeRecord(10, "empty.txt", ""));
    files.append(makeRecord(11, "empty copy.txt", ""));
    DuplicateDetector duplicates(collide);
    duplicates.build(files);
    require(duplicates.groups().size() == 3, "Forced collisions incorrectly merged different files");
    const auto* group = duplicates.groupForId(9);
    require(group && files[group->canonicalIndex].id == 2 && group->aliasIndices.size() == 1,
            "Lowest-ID canonical duplicate was not selected");
    require(duplicates.groupForId(7) != group && duplicates.groupForId(7)->aliasIndices.size() == 0,
            "Byte-by-byte duplicate verification failed");
    require(duplicates.groupForId(10) == duplicates.groupForId(11), "Empty copies were not grouped");
    require(duplicates.fileForId(files, 9)->fullPath == fs::path("input") / "copy.txt" &&
            duplicates.fileForId(files, 9)->contentHash == 42, "Alias metadata was discarded");
    duplicates.clear();
    require(!duplicates.groupForId(9) && duplicates.groups().size() == 0, "Old duplicate groups survived clear");
}

void testFilenameIndex() {
    const auto name = normalizeFilename("Lab_2024-v2_FINAL_copy (1).TXT");
    require(name.key == "lab 2024" && name.number == 2 && name.stage == VersionStage::Final,
            "Suffix chain or meaningful year handled incorrectly");
    require(normalizeFilename("Final Report (2024).md").key == "final report 2024",
            "Meaningful digits or leading word were stripped");
    require(normalizeFilename("Report Version 3 revised.csv").number == 3 &&
            normalizeFilename("Report Version 3 revised.csv").key == "report", "Spaced version marker missed");
    require(normalizeFilename("Unit-230.txt").key == "unit 230" &&
            normalizeFilename("Report(1).txt").key == "report", "Copy suffix and plain digits conflated");
    require(compareVersionIndicators(normalizeFilename("report v2.txt"), normalizeFilename("report v10.txt")) < 0,
            "Version numbers were compared lexically");

    FilenameTrie trie;
    require(trie.insert("report", 1) && trie.insert("report", 2) && trie.insert("report branch", 3) &&
            trie.insert("reports", 4) && trie.insert("review", 1), "Trie insertion failed");
    require(!trie.insert("report", 1) && trie.find("report")->size() == 2 && !trie.find("rep"),
            "Trie confused exact and prefix lookup");
    require(trie.findPrefix("rep").size() == 4 && trie.findPrefix("report ")[0] == 3 &&
            trie.findPrefix("absent").size() == 0, "Trie prefix search failed");
    require(trie.erase("report", 1) && trie.find("report")->size() == 1 &&
            (*trie.find("report"))[0] == 2 && !trie.erase("report", 1), "Wrong posting removed");
    require(trie.erase("report", 2) && !trie.find("report") && trie.find("reports") &&
            trie.find("report branch"), "Removing a word also removed longer keys");
    require(trie.erase("reports", 4) && trie.erase("report branch", 3) && !trie.find("reports") &&
            trie.findPrefix("rep").size() == 0 && trie.find("review"), "Pruning affected a sibling key");
    require(trie.insert("report", 5) && (*trie.find("report"))[0] == 5, "Cannot reinsert a pruned name");
}

void testSimilarity() {
    const auto first = uniqueWords("Ivy\t Fern\r\nivy WALNUT");
    const auto second = uniqueWords("walnut, fern, IVY");
    require(first.size() == 3 && jaccardSimilarity(first, second) == 1.0, "Whitespace or case changed word sets");
    require(jaccardSimilarity(uniqueWords(""), uniqueWords(" \t\n")) == 0.0, "Empty word sets scored as revisions");
    require(jaccardSimilarity(uniqueWords("ivy"), uniqueWords("ivy shrub")) == 0.5, "Short Jaccard score is wrong");
    require(jaccardSimilarity(first, uniqueWords("quartz basalt")) == 0.0, "Disjoint vocabularies overlap");
}

void testForest() {
    VersionForest forest;
    DynamicArray<std::size_t> aliases;
    aliases.append(8);
    require(forest.addRoot(1) && forest.addChild(1, 2, {}, std::move(aliases)) && forest.addChild(1, 3) &&
            forest.addChild(2, 4) && forest.addRoot(5) && forest.addChild(5, 6), "Forest insertion failed");
    require(!forest.addRoot(1) && !forest.addRoot(0) && !forest.addChild(100, 7), "Invalid node was added");
    require(forest.find(1)->isBranch() && forest.find(4)->isLeaf() && !forest.find(8) &&
            forest.find(2)->aliasIds()[0] == 8, "Node or alias roles were incorrect");
    expectIds(forest.depthFirst(), {1, 2, 4, 3, 5, 6});
    expectIds(forest.breadthFirst(), {1, 5, 2, 3, 6, 4});
    expectIds(forest.latestVersions(1), {4, 3});
    expectIds(forest.latestVersions(2), {4});
    expectIds(forest.latestVersions(123), {});
    require(forest.reparent(2, 5) && forest.find(2)->parent()->fileId() == 5 &&
            forest.find(4)->parent()->fileId() == 2 && forest.find(2)->relationship().manual,
            "Reparenting lost subtree links or evidence");
    require(!forest.reparent(5, 4) && !forest.reparent(2, 2) && !forest.reparent(3, 99),
            "Cycle or missing parent accepted");
    expectIds(forest.depthFirst(), {1, 3, 5, 6, 2, 4});
    require(!forest.removeLeaf(2) && !forest.removeLeaf(99), "Unsafe or missing removal accepted");
    require(forest.reparent(2, 0) && !forest.find(2)->parent(), "Moving a subtree to the roots failed");
    require(forest.removeLeaf(4) && forest.removeLeaf(2) && !forest.find(2), "Safe leaf removal failed");
    require(forest.removeLeaf(3) && forest.removeLeaf(1) && forest.addRoot(9), "Root list links became invalid");
    expectIds(forest.breadthFirst(), {5, 9, 6});
    forest.clear();
    require(forest.size() == 0 && !forest.firstRoot(), "Forest retained nodes after clear");
    require(forest.addRoot(1), "Forest cannot be reused after clear");
    for (std::size_t id = 2; id <= 4000; ++id) {
        require(forest.addChild(id - 1, id), "Deep chain insertion failed");
    }
    require(forest.depthFirst().size() == 4000 && !forest.reparent(1, 4000), "Deep traversal or cycle check failed");
    expectIds(forest.latestVersions(1), {4000});
}

class FixtureDirectory {
public:
    FixtureDirectory() {
        using Clock = std::chrono::steady_clock;
        const fs::path parent = fs::temp_directory_path();
        const auto stamp = Clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 100; ++attempt) {
            root_ = parent / ("VersionForest Phase 2 " + std::to_string(stamp) + " " + std::to_string(attempt));
            if (fs::create_directory(root_)) {
                return;
            }
        }
        throw std::runtime_error("Could not create fixture directory");
    }

    ~FixtureDirectory() {
        std::error_code error;
        fs::remove_all(root_, error);
    }

    void write(const fs::path& name, const std::string& content, int hour) const {
        const auto path = root_ / name;
        std::ofstream output(path, std::ios::binary);
        output << content;
        output.close();
        require(output.good(), "Could not create fixture file");
        // Whole-hour increments work even on filesystems with coarse timestamps.
        fs::last_write_time(path, baseTime_ + std::chrono::hours(hour));
    }

    const fs::path& root() const noexcept { return root_; }

private:
    fs::path root_;
    const fs::file_time_type baseTime_ = fs::file_time_type::clock::now() - std::chrono::hours(48);
};

std::size_t idByName(const FileScanner& scanner, std::string_view name) {
    const auto& files = scanner.files();
    for (std::size_t index = 0; index < files.size(); ++index) {
        if (files[index].filename == name) {
            return files[index].id;
        }
    }
    throw std::runtime_error("Expected fixture file missing: " + std::string(name));
}

const VersionNode& expectParent(const VersionAnalysis& analysis, std::size_t child, std::size_t parent) {
    const auto* node = analysis.forest().find(child);
    require(node, "Expected version node missing");
    const auto* actual = node->parent();
    if ((actual ? actual->fileId() : 0) != parent) {
        throw std::runtime_error("Unexpected parent for file ID " + std::to_string(child));
    }
    return *node;
}

void testScansAndInference() {
    FixtureDirectory fixture;
    const std::string canal = "river estuary sediment marsh tide algae heron salinity";
    const std::string second = canal + " water column calcium shoreline";
    fixture.write("canal.txt", canal, 0);
    fixture.write("canal_v2.TXT", second, 1);
    fixture.write("canal_final.md", second + " transect grid floodplain baseline", 2);
    fixture.write("canal_final_copy.md", second + " transect grid floodplain baseline", 4);
    fixture.write("canal_revised.csv", second + " erosion embankment reservoir forecast", 2);
    fixture.write("canal_copy.csv", "frosting oven chocolate pastry cocoa butter sugar cinnamon", 3);

    const std::string acoustic = "amplitude resonance frequency harmonics waveform decibels microphone vibration";
    fixture.write("acoustic sources.txt", acoustic, 0);
    fixture.write("metrics summary.md", acoustic + " spectrum pitch", 1);
    const std::string kiln = "porcelain ceramics clay pottery kiln cobalt glaze enamel";
    fixture.write("aaa unnamed.txt", kiln, 0);
    fixture.write("alias bridge.txt", kiln, 4);
    fixture.write("alias bridge v2.md", kiln + " firing temper", 1);

    const std::string hardware = "spanner brackets drill fastener wrench gasket";
    fixture.write("tools v2.txt", hardware, 5);
    fixture.write("tools v10.txt", hardware + " bearing", 5);
    fixture.write("empty.txt", "", 0);
    fixture.write("empty copy.txt", "", 4);
    fixture.write("tiny.txt", "ivy", 0);
    fixture.write("tiny_v2.txt", "ivy shrub", 1);
    fs::create_directory(fixture.root() / "empty directory");

    FileScanner scanner;
    VersionAnalysis analysis;
    std::ostringstream diagnostics;
    require(scanner.scan(fixture.root(), diagnostics) && scanner.files().size() == 17,
            "Could not scan fixtures");
    const auto id = [&](std::string_view filename) { return idByName(scanner, filename); };
    const auto canalId = id("canal.txt");
    const auto v2 = id("canal_v2.TXT");
    const auto final = id("canal_final.md");
    const auto revised = id("canal_revised.csv");
    const auto finalTime = fs::last_write_time(fixture.root() / "canal_final.md");
    analysis.build(scanner.files());
    require(analysis.ready() && analysis.forest().size() == 14, "Alias handling changed the revision count");
    expectParent(analysis, canalId, 0);
    require(expectParent(analysis, v2, canalId).isBranch(), "Expected a branching parent");
    require(expectParent(analysis, final, v2).isLeaf(), "Expected final leaf");
    require(expectParent(analysis, revised, v2).isLeaf(), "Expected revised branch leaf");
    require(!analysis.forest().find(id("canal_final_copy.md")) &&
            analysis.duplicates().groupForId(id("canal_final_copy.md")) == analysis.duplicates().groupForId(final),
            "An exact copy became a revision");
    expectParent(analysis, id("canal_copy.csv"), 0);
    const auto& renamed = expectParent(analysis, id("metrics summary.md"), id("acoustic sources.txt"));
    require(renamed.relationship().contentOnly && renamed.relationship().uncertain() &&
            analysis.statistics().fallbackComparisons > 0, "Renamed file did not use measured fallback");
    const auto& aliasMatch = expectParent(analysis, id("alias bridge v2.md"), id("aaa unnamed.txt"));
    require(!aliasMatch.relationship().contentOnly && analysis.statistics().filenameComparisons > 0,
            "Alias was not used in filename discovery");
    const auto& tied = expectParent(analysis, id("tools v10.txt"), id("tools v2.txt"));
    require(tied.relationship().equalTimestamps && tied.relationship().explicitVersionOrder &&
            tied.relationship().uncertain(), "Timestamp ties lacked version evidence or uncertainty");
    const auto& tiny = expectParent(analysis, id("tiny_v2.txt"), id("tiny.txt"));
    require(tiny.relationship().shortContent && tiny.relationship().similarity == 0.5,
            "Short content was scored or flagged incorrectly");
    const auto* empty = analysis.duplicates().groupForId(id("empty.txt"));
    expectParent(analysis, scanner.files()[empty->canonicalIndex].id, 0);
    require(analysis.duplicates().fileForId(scanner.files(), final)->normalizedFilename == "canal" &&
            analysis.duplicates().fileForId(scanner.files(), final)->contentHash == fnv1aContentHash(second + " transect grid floodplain baseline") &&
            fs::last_write_time(fixture.root() / "canal_final.md") == finalTime, "Metadata was lost or input changed");

    const auto priorStatistics = analysis.statistics();
    analysis.clear();
    require(!analysis.ready() && analysis.forest().size() == 0 && !analysis.duplicates().groupForId(final),
            "Analysis survived invalidation");
    require(scanner.scan(fixture.root(), diagnostics), "Repeated scan failed");
    analysis.build(scanner.files());
    expectParent(analysis, final, v2);
    require(analysis.statistics().fallbackComparisons == priorStatistics.fallbackComparisons &&
            analysis.statistics().filenameComparisons == priorStatistics.filenameComparisons,
            "Repeat analysis was nondeterministic or accumulated comparisons");

    analysis.build(scanner.files(), 0.99);
    expectParent(analysis, final, 0);
    analysis.clear();
    require(scanner.scan(fixture.root() / "empty directory", diagnostics), "Empty directory scan failed");
    analysis.build(scanner.files());
    require(analysis.ready() && analysis.forest().size() == 0 && analysis.duplicates().groups().size() == 0,
            "Empty reconstruction retained prior state");
    analysis.clear();
    require(!scanner.scan(fixture.root() / "missing", diagnostics) && scanner.files().size() == 0 &&
            !analysis.ready(), "Invalid scan retained earlier data");
}

void testAmbiguousEvidence() {
    using namespace std::chrono_literals;
    const auto date = fs::file_time_type::clock::now();
    DynamicArray<FileRecord> files;
    files.append(makeRecord(1, "notes draft.txt", "oak birch beech pine alder lime cedar elm alpha", date));
    files.append(makeRecord(2, "notes.txt", "oak birch beech pine alder lime cedar elm beta", date + 1h));
    files.append(makeRecord(3, "notes final.txt", "oak birch beech pine alder lime cedar elm spruce", date + 2h));
    files.append(makeRecord(4, "ledger v2.txt", "invoice balance interest cash debit credit", date));
    files.append(makeRecord(5, "ledger v1.txt", "invoice balance interest cash debit credit refunds", date + 1h));
    VersionAnalysis analysis;
    analysis.build(files);
    const auto& close = expectParent(analysis, 3, 2);
    require(close.relationship().closeAlternative && close.relationship().uncertain(),
            "An equally similar alternative parent was hidden");
    const auto& conflict = expectParent(analysis, 5, 4);
    require(conflict.relationship().conflictingVersionOrder && conflict.relationship().uncertain(),
            "Timestamp/filename conflict was not flagged");
    require(analysis.statistics().filenameComparisons == 4, "Named pairs were scored more than once");
    try {
        analysis.build(files, -0.1);
        throw std::runtime_error("Invalid threshold was accepted");
    } catch (const std::invalid_argument&) {
        require(analysis.ready() && analysis.forest().size() == 5, "Invalid threshold destroyed earlier analysis");
    }
}

} // namespace

int main() {
    try {
        testHashTable();
        std::cout << "PASS separate chaining, resize, deletion, ownership and FNV-1a known values\n";
        testDuplicates();
        std::cout << "PASS forced content collisions, lowest-ID canonical file, aliases and empty duplicates\n";
        testFilenameIndex();
        std::cout << "PASS filename normalization and trie insertion, exact/prefix lookup and pruning\n";
        testSimilarity();
        std::cout << "PASS word-set Jaccard similarity with empty, short, reformatted and unrelated text\n";
        testForest();
        std::cout << "PASS DFS/BFS, branches, leaves, reparenting, cycle prevention and leaf removal\n";
        testScansAndInference();
        std::cout << "PASS controlled scan fixtures, branching and linear inference, renames, aliases and reconstruction\n";
        testAmbiguousEvidence();
        std::cout << "PASS uncertain ties, conflicting evidence and threshold validation\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
    return 0;
}
