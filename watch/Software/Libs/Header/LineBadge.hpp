#ifndef LINE_BADGE_HPP
#define LINE_BADGE_HPP

#include <cstddef>
#include <cstdint>

// Line badge and title row of the glance: a bus icon, the line code on a
// rounded rectangle in the line's colour, then the direction. No kernel
// dependency, so it is unit-tested on the PC.
//
// Colours use the glance's RGB222 byte (RRGGBB, two bits each), as in
// GlanceColor_t. Image pixels use the kernel's ABGR2222 byte.
namespace Transit
{

constexpr uint8_t kColorBlack = 0x00;
constexpr uint8_t kColorWhite = 0x3F;
constexpr uint8_t kDefaultLineColor = 0x0A;  // teal

constexpr uint16_t kBadgeHeight   = 24;
constexpr uint16_t kBadgeRadius   = 6;
constexpr uint16_t kBadgePadding  = 7;
constexpr uint16_t kBadgeMinWidth = kBadgeHeight;
constexpr uint16_t kBadgeMaxWidth = 80;
constexpr size_t   kBadgePixels   = static_cast<size_t>(kBadgeMaxWidth) * kBadgeHeight;

// Smaller badge beside the alternative departure.
constexpr uint16_t kSmallBadgeHeight   = 20;
constexpr uint16_t kSmallBadgeRadius   = 5;
constexpr uint16_t kSmallBadgePadding  = 4;
constexpr uint16_t kSmallBadgeMaxWidth = 60;
constexpr size_t   kSmallBadgePixels   = static_cast<size_t>(kSmallBadgeMaxWidth) * kSmallBadgeHeight;

/// Fonts whose glyph widths are known (taken from the watch firmware's
/// Poppins tables; the desktop simulator draws a similar font).
enum class TextFont { SemiBold18, SemiBold20 };

/// Width in pixels of ASCII text in @p font. Other bytes count as '?'.
uint16_t textWidth(const char* ascii, TextFont font);

/// Copy ASCII @p src to @p dst so it fits in @p maxWidth pixels, ending with
/// ".." when it had to be cut. Returns the width of the result.
uint16_t fitText(const char* src, TextFont font, uint16_t maxWidth, char* dst, size_t dstSize);

/// Cut an ASCII line code in place, ending with "..", so it fits inside its
/// badge (the small one when @p small) with the badge's padding.
void fitBadgeCode(char* lineAscii, size_t size, bool small);

/// Parse a GTFS colour ("3FA435", optionally "#3FA435") to the nearest RGB222.
bool parseHexColor(const char* text, size_t len, uint8_t& rgb222);

/// Black or white, whichever reads better on @p background.
uint8_t contrastingText(uint8_t background);

/// Badge width for a line code: text plus padding, at least kBadgeMinWidth,
/// at most kBadgeMaxWidth.
uint16_t badgeWidth(const char* lineAscii);

/// Width of the small badge for a line code, at most kSmallBadgeMaxWidth.
uint16_t smallBadgeWidth(const char* lineAscii);

/// Draw a rounded rectangle of @p width x @p height in @p rgb222 into
/// @p pixels (ABGR2222, row by row), with transparent, anti-aliased corners.
/// @p width is capped at kBadgeMaxWidth.
void renderBadge(uint8_t rgb222, uint16_t width, uint8_t* pixels,
                 uint16_t height = kBadgeHeight, uint16_t radius = kBadgeRadius);

struct TitleLayout {
    int16_t  iconX;
    int16_t  badgeX;      // valid when badgeWidth > 0
    uint16_t badgeWidth;  // 0: no badge
    int16_t  textX;
    uint16_t textWidth;
};

/// Centre icon, badge and text on a row of @p rowWidth pixels. @p text is cut
/// with ".." in place when the row would overflow.
TitleLayout layoutTitle(const char* lineAscii, char* text, size_t textSize,
                        uint16_t iconWidth, uint16_t rowWidth);

struct AdviceLayout {
    bool     split;        // false: the instruction alone, large and centred
    TextFont mainFont;     // when split
    int16_t  mainX;
    uint16_t mainWidth;
    int16_t  separatorX;
    int16_t  altBadgeX;
    uint16_t altBadgeWidth;  // 0: same line, no badge
    int16_t  altTextX;
    uint16_t altTextWidth;
};

/// Lay out the instruction and, after a separator, the alternative departure
/// on a row of @p rowWidth pixels. @p altLine is the alternative's line code
/// when it differs from the advised one, else nullptr or "". @p altText
/// ("25 min") may be shortened to the number. When nothing fits, split is false.
AdviceLayout layoutAdvice(const char* mainText, const char* altLine, char* altText,
                          uint16_t rowWidth);

} // namespace Transit

#endif // LINE_BADGE_HPP
