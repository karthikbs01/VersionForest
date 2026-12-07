#ifndef VERSIONFOREST_ANALYSIS_DISPLAY_H
#define VERSIONFOREST_ANALYSIS_DISPLAY_H

#include "VersionAnalysis.h"

#include <iosfwd>
#include <string_view>

void displayDuplicateGroups(const DynamicArray<FileRecord>& files, const DuplicateDetector& duplicates,
                            std::ostream& output);
void displayVersionTrees(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                         std::ostream& output);
void inspectVersion(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                    std::size_t id, std::ostream& output);
void searchVersions(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                    std::string_view query, std::ostream& output);
void displayLatestVersions(const DynamicArray<FileRecord>& files, const VersionAnalysis& analysis,
                           std::ostream& output);

#endif
