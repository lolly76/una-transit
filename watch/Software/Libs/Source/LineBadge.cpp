#include "LineBadge.hpp"

#include <cstdio>

#include <cstring>

namespace Transit
{

namespace
{

// Advance widths of ASCII 0x20-0x7E in the firmware's Poppins SemiBold fonts.
const uint8_t kAdvance18[95] = {
    4, 6, 7, 16, 12, 15, 14, 4, 9, 9, 9, 12, 5, 11, 5, 9, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 5, 6, 11, 13, 10, 10, 19, 13, 12, 14, 13, 10, 10, 14, 13, 5, 10, 12, 8, 16, 13,
    14, 11, 14, 12, 11, 10, 13, 13, 18, 12, 11, 10, 9, 14, 9, 12, 14, 5, 12, 12, 11, 12, 11,
    6, 12, 12, 5, 5, 11, 5, 19, 12, 11, 12, 12, 7, 10, 7, 12, 11, 15, 10, 11, 9, 9, 6, 9, 11,
};
const uint8_t kAdvance20[95] = {
    5, 7, 7, 18, 13, 17, 16, 4, 10, 10, 10, 13, 5, 12, 5, 10, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 5, 6, 12, 15, 11, 11, 21, 14, 13, 15, 14, 11, 11, 15, 14, 6, 11, 13, 9, 18, 15,
    16, 12, 16, 13, 12, 12, 14, 14, 20, 14, 13, 12, 10, 15, 10, 14, 16, 5, 14, 14, 12, 14, 12,
    7, 14, 13, 6, 6, 12, 6, 21, 13, 13, 14, 14, 8, 11, 8, 13, 12, 17, 11, 12, 10, 10, 6, 10, 12,
};

constexpr uint16_t kIconGap = 6;
constexpr uint16_t kTextGap = 6;

uint16_t advance(char c, TextFont font)
{
    const auto u = static_cast<unsigned char>(c);
    const size_t i = (u >= 0x20 && u <= 0x7E) ? u - 0x20 : '?' - 0x20;
    return font == TextFont::SemiBold18 ? kAdvance18[i] : kAdvance20[i];
}

int hexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// 0-255 to the nearest of the watch panel's four levels: 0x00, 0x40, 0x80, 0xC0.
uint8_t level(int value)
{
    const int l = (value + 32) / 64;
    return static_cast<uint8_t>(l > 3 ? 3 : l);
}

} // namespace

uint16_t textWidth(const char* ascii, TextFont font)
{
    uint16_t width = 0;
    for (const char* p = ascii; *p != '\0'; ++p) {
        width = static_cast<uint16_t>(width + advance(*p, font));
    }
    return width;
}

uint16_t fitText(const char* src, TextFont font, uint16_t maxWidth, char* dst, size_t dstSize)
{
    if (dstSize == 0) {
        return 0;
    }
    const uint16_t full = textWidth(src, font);
    size_t n = std::strlen(src);
    if (full <= maxWidth && n < dstSize) {
        std::memcpy(dst, src, n + 1);
        return full;
    }
    const uint16_t dots = static_cast<uint16_t>(2 * advance('.', font));
    uint16_t width = 0;
    size_t kept = 0;
    while (kept < n && kept + 3 <= dstSize &&
           width + advance(src[kept], font) + dots <= maxWidth) {
        width = static_cast<uint16_t>(width + advance(src[kept], font));
        ++kept;
    }
    while (kept > 0 && src[kept - 1] == ' ') {  // no "Gare ..": drop the space
        --kept;
        width = static_cast<uint16_t>(width - advance(' ', font));
    }
    std::memcpy(dst, src, kept);
    if (kept + 3 <= dstSize) {
        dst[kept++] = '.';
        dst[kept++] = '.';
        width = static_cast<uint16_t>(width + dots);
    }
    dst[kept] = '\0';
    return width;
}

bool parseHexColor(const char* text, size_t len, uint8_t& rgb222)
{
    if (len > 0 && text[0] == '#') {
        ++text;
        --len;
    }
    if (len != 6) {
        return false;
    }
    int channel[3];
    for (int i = 0; i < 3; ++i) {
        const int hi = hexDigit(text[2 * i]);
        const int lo = hexDigit(text[2 * i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        channel[i] = hi * 16 + lo;
    }
    rgb222 = static_cast<uint8_t>((level(channel[0]) << 4) | (level(channel[1]) << 2) |
                                  level(channel[2]));
    return true;
}

uint8_t contrastingText(uint8_t background)
{
    const int r = (background >> 4) & 3;
    const int g = (background >> 2) & 3;
    const int b = background & 3;
    // Rec. 601 luma in thousandths of a level, 0..3000.
    const int luma = 299 * r + 587 * g + 114 * b;
    return luma > 1700 ? kColorBlack : kColorWhite;
}

void fitBadgeCode(char* lineAscii, size_t size, bool small)
{
    const uint16_t room = small ? kSmallBadgeMaxWidth - 2 * kSmallBadgePadding
                                : kBadgeMaxWidth - 2 * kBadgePadding;
    if (textWidth(lineAscii, TextFont::SemiBold18) <= room) {
        return;
    }
    char fitted[16];
    fitText(lineAscii, TextFont::SemiBold18, room, fitted, sizeof(fitted) < size ? sizeof(fitted) : size);
    std::snprintf(lineAscii, size, "%s", fitted);
}

uint16_t badgeWidth(const char* lineAscii)
{
    uint16_t width = static_cast<uint16_t>(textWidth(lineAscii, TextFont::SemiBold18) + 2 * kBadgePadding);
    if (width < kBadgeMinWidth) width = kBadgeMinWidth;
    if (width > kBadgeMaxWidth) width = kBadgeMaxWidth;
    return width;
}

uint16_t smallBadgeWidth(const char* lineAscii)
{
    uint16_t width = static_cast<uint16_t>(textWidth(lineAscii, TextFont::SemiBold18) + 2 * kSmallBadgePadding);
    if (width < kSmallBadgeHeight) width = kSmallBadgeHeight;
    if (width > kSmallBadgeMaxWidth) width = kSmallBadgeMaxWidth;
    return width;
}

void renderBadge(uint8_t rgb222, uint16_t width, uint8_t* pixels, uint16_t height, uint16_t radius)
{
    if (width > kBadgeMaxWidth) {
        width = kBadgeMaxWidth;
    }
    const uint8_t r = (rgb222 >> 4) & 3;
    const uint8_t g = (rgb222 >> 2) & 3;
    const uint8_t b = rgb222 & 3;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            // Coverage from 4 x 4 samples, so corners blend into the background.
            int inside = 0;
            for (int sy = 0; sy < 4; ++sy) {
                for (int sx = 0; sx < 4; ++sx) {
                    const float px = static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / 4.0f;
                    const float py = static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / 4.0f;
                    float cx = px;
                    float cy = py;
                    const float r = static_cast<float>(radius);
                    if (px < r) cx = r;
                    else if (px > width - r) cx = static_cast<float>(width) - r;
                    if (py < r) cy = r;
                    else if (py > height - r) cy = static_cast<float>(height) - r;
                    const float dx = px - cx;
                    const float dy = py - cy;
                    if (dx * dx + dy * dy <= r * r) {
                        ++inside;
                    }
                }
            }
            const uint8_t alpha = static_cast<uint8_t>((inside * 3 + 8) / 16);
            pixels[static_cast<size_t>(y) * width + x] =
                static_cast<uint8_t>((alpha << 6) | (b << 4) | (g << 2) | r);
        }
    }
}

TitleLayout layoutTitle(const char* lineAscii, char* text, size_t textSize,
                        uint16_t iconWidth, uint16_t rowWidth)
{
    TitleLayout layout{};
    layout.badgeWidth = (lineAscii != nullptr && lineAscii[0] != '\0') ? badgeWidth(lineAscii) : 0;

    uint16_t fixed = static_cast<uint16_t>(iconWidth + kIconGap);
    if (layout.badgeWidth > 0) {
        fixed = static_cast<uint16_t>(fixed + layout.badgeWidth + kTextGap);
    }
    const uint16_t room = rowWidth > fixed ? static_cast<uint16_t>(rowWidth - fixed) : 0;

    char cut[64];
    layout.textWidth = fitText(text, TextFont::SemiBold18, room, cut, sizeof(cut));
    std::strncpy(text, cut, textSize - 1);
    text[textSize - 1] = '\0';

    const uint16_t total = static_cast<uint16_t>(fixed + layout.textWidth);
    int16_t x = static_cast<int16_t>(rowWidth > total ? (rowWidth - total) / 2 : 0);
    layout.iconX = x;
    x = static_cast<int16_t>(x + iconWidth + kIconGap);
    if (layout.badgeWidth > 0) {
        layout.badgeX = x;
        x = static_cast<int16_t>(x + layout.badgeWidth + kTextGap);
    }
    layout.textX = x;
    return layout;
}

AdviceLayout layoutAdvice(const char* mainText, const char* altLine, char* altText,
                          uint16_t rowWidth)
{
    constexpr uint16_t kGap = 6;       // on each side of the separator
    constexpr uint16_t kBadgeGap = 4;  // between the small badge and the minutes

    AdviceLayout layout{};
    if (altText == nullptr || altText[0] == '\0') {
        return layout;
    }
    const bool badge = altLine != nullptr && altLine[0] != '\0';
    const uint16_t badgeW = badge ? smallBadgeWidth(altLine) : 0;

    // Largest first: instruction in 20 px, then 18 px, then the minutes alone.
    struct Try { TextFont font; bool shortAlt; };
    const Try tries[] = { {TextFont::SemiBold20, false}, {TextFont::SemiBold18, false},
                          {TextFont::SemiBold18, true} };
    for (const Try& t : tries) {
        if (t.shortAlt) {
            // "19 min" may lose its unit; any other text is shown whole or not at all.
            char* space = std::strchr(altText, ' ');
            if (space == nullptr || std::strcmp(space, " min") != 0) {
                continue;
            }
            *space = '\0';
        }
        const uint16_t mainW = textWidth(mainText, t.font);
        const uint16_t altW = textWidth(altText, TextFont::SemiBold18);
        const uint16_t total = static_cast<uint16_t>(mainW + 2 * kGap + 1 +
                                                     (badge ? badgeW + kBadgeGap : 0) + altW);
        if (total > rowWidth) {
            continue;
        }
        int16_t x = static_cast<int16_t>((rowWidth - total) / 2);
        layout.split = true;
        layout.mainFont = t.font;
        layout.mainX = x;
        layout.mainWidth = mainW;
        x = static_cast<int16_t>(x + mainW + kGap);
        layout.separatorX = x;
        x = static_cast<int16_t>(x + 1 + kGap);
        if (badge) {
            layout.altBadgeX = x;
            layout.altBadgeWidth = badgeW;
            x = static_cast<int16_t>(x + badgeW + kBadgeGap);
        }
        layout.altTextX = x;
        layout.altTextWidth = altW;
        return layout;
    }
    return AdviceLayout{};
}

} // namespace Transit
