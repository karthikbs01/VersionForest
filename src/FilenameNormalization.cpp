#include "FilenameNormalization.h"

#include "DynamicArray.h"
#include "TextCharacters.h"

#include <charconv>

namespace {

struct NamePart {
    std::string text;
    bool copyNumber = false;
};

DynamicArray<NamePart> splitName(std::string_view name) {
    DynamicArray<NamePart> parts;
    std::size_t index = 0;
    while (index < name.size()) {
        if (name[index] == '(') {
            const std::size_t start = index + 1;
            std::size_t end = start;
            while (end < name.size() && asciiDigit(name[end])) {
                ++end;
            }
            if (end < name.size() && name[end] == ')' && end > start && end - start <= 3 &&
                (end + 1 == name.size() || !wordCharacter(name[end + 1]))) {
                parts.append({std::string(name.substr(start, end - start)), true});
                index = end + 1;
                continue;
            }
        }
        if (!wordCharacter(name[index])) {
            ++index;
            continue;
        }
        std::string word;
        while (index < name.size() && wordCharacter(name[index])) {
            word += lowerAscii(name[index++]);
        }
        parts.append({std::move(word), false});
    }
    return parts;
}

std::optional<std::uint64_t> parseVersionNumber(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    std::uint64_t number = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), number);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        return {};
    }
    return number;
}

bool isVersionMarker(std::string_view word) {
    return word == "v" || word == "version" || word == "rev" || word == "revision";
}

std::optional<std::uint64_t> attachedVersionNumber(std::string_view word) {
    const auto digit = word.find_first_of("0123456789");
    if (digit == std::string_view::npos || !isVersionMarker(word.substr(0, digit))) {
        return {};
    }
    return parseVersionNumber(word.substr(digit));
}

VersionStage nameStage(std::string_view word) {
    if (word == "final") {
        return VersionStage::Final;
    }
    if (word == "revised" || word == "revision") {
        return VersionStage::Revised;
    }
    if (word == "draft") {
        return VersionStage::Draft;
    }
    return VersionStage::Unmarked;
}

VersionStage orderingStage(const NormalizedName& name) {
    if (name.stage == VersionStage::Unmarked && name.number) {
        return VersionStage::Revised;
    }
    return name.stage;
}

} // namespace

NormalizedName normalizeFilename(std::string_view filename) {
    const auto extension = filename.find_last_of('.');
    if (extension != 0 && extension != std::string_view::npos) {
        filename = filename.substr(0, extension);
    }
    const auto parts = splitName(filename);
    NormalizedName result;
    std::size_t end = parts.size();
    while (end > 1) {
        const NamePart& last = parts[end - 1];
        if (last.copyNumber || last.text == "copy") {
            --end;
            continue;
        }
        const auto stage = nameStage(last.text);
        if (stage != VersionStage::Unmarked) {
            if (result.stage == VersionStage::Unmarked) {
                result.stage = stage;
            }
            --end;
            continue;
        }
        if (const auto number = attachedVersionNumber(last.text)) {
            if (!result.number) {
                result.number = number;
            }
            --end;
            continue;
        }
        if (end > 2 && isVersionMarker(parts[end - 2].text)) {
            if (const auto number = parseVersionNumber(last.text)) {
                if (!result.number) {
                    result.number = number;
                }
                end -= 2;
                continue;
            }
        }
        break;
    }

    for (std::size_t index = 0; index < end; ++index) {
        if (index != 0) {
            result.key += ' ';
        }
        result.key += parts[index].text;
    }
    return result;
}

int compareVersionIndicators(const NormalizedName& left, const NormalizedName& right) {
    const auto leftStage = orderingStage(left);
    const auto rightStage = orderingStage(right);
    if (leftStage != rightStage) {
        return leftStage < rightStage ? -1 : 1;
    }
    if (left.number == right.number) {
        return 0;
    }
    return left.number < right.number ? -1 : 1;
}
