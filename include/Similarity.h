#ifndef VERSIONFOREST_SIMILARITY_H
#define VERSIONFOREST_SIMILARITY_H

#include "DynamicArray.h"

#include <string>
#include <string_view>

using WordSet = DynamicArray<std::string>;

WordSet uniqueWords(std::string_view content);
double jaccardSimilarity(const WordSet& left, const WordSet& right);

#endif
