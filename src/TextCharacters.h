#ifndef VERSIONFOREST_TEXT_CHARACTERS_H
#define VERSIONFOREST_TEXT_CHARACTERS_H

inline bool asciiDigit(unsigned char character) noexcept {
    return character >= '0' && character <= '9';
}

inline char lowerAscii(unsigned char character) noexcept {
    if (character >= 'A' && character <= 'Z') {
        character += 'a' - 'A';
    }
    return static_cast<char>(character);
}

inline bool wordCharacter(unsigned char character) noexcept {
    return asciiDigit(character) || (character >= 'A' && character <= 'Z') ||
           (character >= 'a' && character <= 'z') || character >= 128;
}

#endif
