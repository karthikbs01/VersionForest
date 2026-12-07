#include "Similarity.h"

#include "HashTable.h"
#include "TextCharacters.h"

#include <algorithm>

WordSet uniqueWords(std::string_view content) {
    HashTable<std::string, bool> seen;
    WordSet words;
    std::string word;
    const auto addWord = [&] {
        if (!word.empty() && seen.insert(word, true)) {
            words.append(word);
        }
        word.clear();
    };
    for (unsigned char character : content) {
        if (wordCharacter(character)) {
            word += lowerAscii(character);
        } else {
            addWord();
        }
    }
    addWord();
    if (words.size() > 1) {
        std::sort(words.data(), words.data() + words.size());
    }
    return words;
}

double jaccardSimilarity(const WordSet& left, const WordSet& right) {
    std::size_t leftIndex = 0;
    std::size_t rightIndex = 0;
    std::size_t shared = 0;
    // The sorted sets can be compared in one pass.
    while (leftIndex < left.size() && rightIndex < right.size()) {
        const int order = left[leftIndex].compare(right[rightIndex]);
        if (order <= 0) {
            ++leftIndex;
        }
        if (order >= 0) {
            ++rightIndex;
        }
        if (order == 0) {
            ++shared;
        }
    }
    const std::size_t combined = left.size() + right.size() - shared;
    return combined == 0 ? 0.0 : static_cast<double>(shared) / static_cast<double>(combined);
}
