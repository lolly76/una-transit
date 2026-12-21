#include "AsciiFold.hpp"

#include <cstdint>

namespace Transit
{

namespace
{

// ASCII forms of U+00C0 to U+017F (Latin-1 letters and Latin Extended-A).
const char* const kLatin[] = {
    "A", "A", "A", "A", "A", "A", "AE", "C",  // U+00C0
    "E", "E", "E", "E", "I", "I", "I", "I",   // U+00C8
    "D", "N", "O", "O", "O", "O", "O", "x",   // U+00D0
    "O", "U", "U", "U", "U", "Y", "Th", "ss", // U+00D8
    "a", "a", "a", "a", "a", "a", "ae", "c",  // U+00E0
    "e", "e", "e", "e", "i", "i", "i", "i",   // U+00E8
    "d", "n", "o", "o", "o", "o", "o", "/",   // U+00F0
    "o", "u", "u", "u", "u", "y", "th", "y",  // U+00F8
    "A", "a", "A", "a", "A", "a", "C", "c",   // U+0100
    "C", "c", "C", "c", "C", "c", "D", "d",   // U+0108
    "D", "d", "E", "e", "E", "e", "E", "e",   // U+0110
    "E", "e", "E", "e", "G", "g", "G", "g",   // U+0118
    "G", "g", "G", "g", "H", "h", "H", "h",   // U+0120
    "I", "i", "I", "i", "I", "i", "I", "i",   // U+0128
    "I", "i", "IJ", "ij", "J", "j", "K", "k", // U+0130
    "k", "L", "l", "L", "l", "L", "l", "L",   // U+0138
    "l", "L", "l", "N", "n", "N", "n", "N",   // U+0140
    "n", "'n", "N", "n", "O", "o", "O", "o",  // U+0148
    "O", "o", "OE", "oe", "R", "r", "R", "r", // U+0150
    "R", "r", "S", "s", "S", "s", "S", "s",   // U+0158
    "S", "s", "T", "t", "T", "t", "T", "t",   // U+0160
    "U", "u", "U", "u", "U", "u", "U", "u",   // U+0168
    "U", "u", "U", "u", "W", "w", "Y", "y",   // U+0170
    "Y", "Z", "z", "Z", "z", "Z", "z", "s",   // U+0178
};

const char* asciiFor(uint32_t cp)
{
    if (cp >= 0xC0 && cp <= 0x17F) {
        return kLatin[cp - 0xC0];
    }
    switch (cp) {
        case 0x00A0: return " ";    // no-break space
        case 0x00AA: return "a";    // feminine ordinal
        case 0x00B0: return "o";    // degree sign, as in "n°5"
        case 0x00B7: return ".";    // middle dot, as in "Paral·lel"
        case 0x00BA: return "o";    // masculine ordinal
        case 0x00AB: return "\"";   // left guillemet
        case 0x00BB: return "\"";   // right guillemet
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: return "-";
        case 0x2018: case 0x2019: return "'";
        case 0x201C: case 0x201D: return "\"";
        case 0x2026: return "...";
        case 0x202F: return " ";    // narrow no-break space
        default: return "?";
    }
}

// Decode one UTF-8 sequence at src[i]. Returns its length (at least 1) and
// sets @p cp, or 0xFFFD for a malformed sequence.
size_t decode(const unsigned char* s, size_t len, size_t i, uint32_t& cp)
{
    const unsigned char c = s[i];
    size_t n = 0;
    if (c < 0x80)      { cp = c; return 1; }
    else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; }
    else { cp = 0xFFFD; return 1; }

    if (i + n > len) {
        cp = 0xFFFD;
        return len - i;
    }
    for (size_t k = 1; k < n; ++k) {
        if ((s[i + k] & 0xC0) != 0x80) {
            cp = 0xFFFD;
            return k;
        }
        cp = (cp << 6) | (s[i + k] & 0x3F);
    }
    return n;
}

} // namespace

size_t foldToAscii(const char* src, size_t srcLen, char* dst, size_t dstSize)
{
    if (dstSize == 0) {
        return 0;
    }
    const auto* s = reinterpret_cast<const unsigned char*>(src);
    size_t out = 0;
    size_t i = 0;
    while (i < srcLen && s[i] != '\0') {
        uint32_t cp = 0;
        i += decode(s, srcLen, i, cp);
        if (cp >= 0x0300 && cp <= 0x036F) {
            continue;  // a combining accent after its letter (decomposed text)
        }
        char single[2] = {static_cast<char>(cp), '\0'};
        const char* ascii = cp < 0x80 ? single : asciiFor(cp);
        size_t len = 0;
        while (ascii[len] != '\0') {
            ++len;
        }
        if (out + len > dstSize - 1) {
            break;  // never cut a folded character in half
        }
        for (size_t k = 0; k < len; ++k) {
            dst[out++] = ascii[k];
        }
    }
    dst[out] = '\0';
    return out;
}

} // namespace Transit
