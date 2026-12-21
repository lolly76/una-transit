#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <vector>

#include "LineBadge.hpp"

using namespace Transit;

TEST(LineBadge, ParsesGtfsColors)
{
    uint8_t c = 0;
    ASSERT_TRUE(parseHexColor("3FA435", 6, c));  // Le Havre C3 green
    EXPECT_EQ(c, 0x1D);
    ASSERT_TRUE(parseHexColor("#ffffff", 7, c));
    EXPECT_EQ(c, 0x3F);
    ASSERT_TRUE(parseHexColor("000000", 6, c));
    EXPECT_EQ(c, 0x00);
    ASSERT_TRUE(parseHexColor("E2001A", 6, c));  // red
    EXPECT_EQ(c, 0x30);
    ASSERT_TRUE(parseHexColor("0080C0", 6, c));
    EXPECT_EQ(c, 0x0B);
}

TEST(LineBadge, RejectsMalformedColors)
{
    uint8_t c = 0x2A;
    EXPECT_FALSE(parseHexColor("", 0, c));
    EXPECT_FALSE(parseHexColor("#FFF", 4, c));
    EXPECT_FALSE(parseHexColor("12345G", 6, c));
    EXPECT_FALSE(parseHexColor("1234567", 7, c));
    EXPECT_EQ(c, 0x2A);
}

TEST(LineBadge, PicksReadableText)
{
    EXPECT_EQ(contrastingText(0x00), kColorWhite);
    EXPECT_EQ(contrastingText(0x3F), kColorBlack);
    EXPECT_EQ(contrastingText(0x30), kColorWhite);  // red
    EXPECT_EQ(contrastingText(0x03), kColorWhite);  // blue
    EXPECT_EQ(contrastingText(0x3C), kColorBlack);  // yellow
    EXPECT_EQ(contrastingText(0x0A), kColorWhite);  // teal
    EXPECT_EQ(contrastingText(0x0B), kColorWhite);  // mid blue
    EXPECT_EQ(contrastingText(0x1D), kColorBlack);  // Le Havre green
}

TEST(LineBadge, MeasuresText)
{
    EXPECT_EQ(textWidth("", TextFont::SemiBold18), 0);
    EXPECT_EQ(textWidth("C3", TextFont::SemiBold18), 14 + 12);
    EXPECT_EQ(textWidth("C3", TextFont::SemiBold20), 15 + 13);
    // Anything outside printable ASCII is drawn as '?'.
    EXPECT_EQ(textWidth("\x01", TextFont::SemiBold18), textWidth("?", TextFont::SemiBold18));
}

TEST(LineBadge, FitsTextWithEllipsis)
{
    char out[32];
    EXPECT_EQ(fitText("Gare", TextFont::SemiBold18, 200, out, sizeof(out)), textWidth("Gare", TextFont::SemiBold18));
    EXPECT_STREQ(out, "Gare");

    const uint16_t w = fitText("Amiral Mouchez", TextFont::SemiBold18, 80, out, sizeof(out));
    EXPECT_LE(w, 80);
    EXPECT_EQ(w, textWidth(out, TextFont::SemiBold18));
    EXPECT_EQ(std::strncmp(out, "Amiral", 6), 0);
    EXPECT_EQ(std::strcmp(out + std::strlen(out) - 2, ".."), 0);

    // A cut never leaves a space before the dots.
    fitText("Gare Routiere", TextFont::SemiBold18, 62, out, sizeof(out));
    EXPECT_STREQ(out, "Gare..");

    fitText("Anything", TextFont::SemiBold18, 0, out, sizeof(out));
    EXPECT_STREQ(out, "..");
}

TEST(LineBadge, BadgeWidthFollowsTheCode)
{
    EXPECT_EQ(badgeWidth("1"), 12 + 2 * kBadgePadding);
    EXPECT_EQ(badgeWidth("."), kBadgeMinWidth);
    EXPECT_EQ(badgeWidth("C3"), 26 + 2 * kBadgePadding);
    EXPECT_GT(badgeWidth("NOCT"), badgeWidth("C3"));
    EXPECT_EQ(badgeWidth("WWWWWWW"), kBadgeMaxWidth);
}

TEST(LineBadge, RendersRoundedCorners)
{
    const uint16_t w = 40;
    std::vector<uint8_t> px(kBadgePixels, 0xAA);
    renderBadge(0x1D, w, px.data());

    auto at = [&](int x, int y) { return px[static_cast<size_t>(y) * w + x]; };
    // Centre: opaque, colour stored B, G, R from bit 4 down (ABGR2222).
    EXPECT_EQ(at(20, 12), 0xC0 | (1 << 4) | (3 << 2) | 1);
    // Corners: transparent. Edge midpoints: opaque.
    EXPECT_EQ(at(0, 0) >> 6, 0);
    EXPECT_EQ(at(w - 1, 0) >> 6, 0);
    EXPECT_EQ(at(0, kBadgeHeight - 1) >> 6, 0);
    EXPECT_EQ(at(w - 1, kBadgeHeight - 1) >> 6, 0);
    EXPECT_EQ(at(0, 12) >> 6, 3);
    EXPECT_EQ(at(20, 0) >> 6, 3);
    // Nothing written past the badge.
    EXPECT_EQ(px[static_cast<size_t>(w) * kBadgeHeight], 0xAA);
}

TEST(LineBadge, CentresTheTitleRow)
{
    char text[32] = "Amiral Mouchez";
    const TitleLayout l = layoutTitle("C3", text, sizeof(text), 20, 220);
    EXPECT_STREQ(text, "Amiral Mouchez");
    EXPECT_EQ(l.badgeWidth, badgeWidth("C3"));
    EXPECT_LT(l.iconX, l.badgeX);
    EXPECT_LT(l.badgeX, l.textX);
    const int right = l.textX + l.textWidth;
    EXPECT_LE(right, 220);
    // Same margin on both sides, give or take a pixel.
    EXPECT_LE(std::abs((220 - right) - l.iconX), 1);
}

TEST(LineBadge, CutsALongDirection)
{
    char text[32] = "Centre Commercial Grand Cap";
    const TitleLayout l = layoutTitle("NOCT", text, sizeof(text), 20, 220);
    EXPECT_LE(l.textX + l.textWidth, 220);
    EXPECT_EQ(std::strcmp(text + std::strlen(text) - 2, ".."), 0);
    EXPECT_EQ(l.textWidth, textWidth(text, TextFont::SemiBold18));
}

TEST(LineBadge, NoBadgeWithoutALine)
{
    char text[32] = "UNA Transit";
    const TitleLayout l = layoutTitle("", text, sizeof(text), 20, 220);
    EXPECT_EQ(l.badgeWidth, 0);
    EXPECT_LT(l.iconX, l.textX);
}

TEST(LineBadge, RendersSmallBadge)
{
    const uint16_t w = smallBadgeWidth("C3b");
    std::vector<uint8_t> px(kSmallBadgePixels, 0xAA);
    renderBadge(0x30, w, px.data(), kSmallBadgeHeight, kSmallBadgeRadius);
    EXPECT_EQ(px[0] >> 6, 0);
    EXPECT_EQ(px[static_cast<size_t>(10) * w + w / 2], 0xC0 | 0x03);  // opaque red
    EXPECT_EQ(px[static_cast<size_t>(w) * kSmallBadgeHeight], 0xAA);
}

TEST(LineBadge, SplitsTheAdviceRow)
{
    char alt[16] = "25 min";
    AdviceLayout l = layoutAdvice("Leave now", nullptr, alt, 220);
    ASSERT_TRUE(l.split);
    EXPECT_EQ(l.mainFont, TextFont::SemiBold20);

    // A longer instruction drops to the smaller font before anything is cut.
    l = layoutAdvice("Leave in 4 min", nullptr, alt, 220);
    ASSERT_TRUE(l.split);
    EXPECT_EQ(l.mainFont, TextFont::SemiBold18);
    EXPECT_STREQ(alt, "25 min");
    EXPECT_EQ(l.altBadgeWidth, 0);
    EXPECT_LT(l.mainX + l.mainWidth, l.separatorX);
    EXPECT_LT(l.separatorX, l.altTextX);
    EXPECT_LE(l.altTextX + l.altTextWidth, 220);
}

TEST(LineBadge, ShrinksForAVariantBadge)
{
    char alt[16] = "25 min";
    AdviceLayout l = layoutAdvice("Leave in 4 min", "C3b", alt, 220);
    ASSERT_TRUE(l.split);
    EXPECT_GT(l.altBadgeWidth, 0);
    EXPECT_LT(l.altBadgeX, l.altTextX);
    EXPECT_LE(l.altTextX + l.altTextWidth, 220);
    EXPECT_EQ(l.altTextWidth, textWidth(alt, TextFont::SemiBold18));
}

TEST(LineBadge, DropsTheAlternativeWhenNothingFits)
{
    char alt[16] = "25 min";
    EXPECT_FALSE(layoutAdvice("Leave in 4 min", "NOCTAMB", alt, 120).split);
    char none[4] = "";
    EXPECT_FALSE(layoutAdvice("Leave now", nullptr, none, 220).split);
}

TEST(LineBadge, AWideCodeIsCutToFitItsBadge)
{
    for (const char* code : {"WWWWWWW", "Express", "12345", "C3b"}) {
        char main[8], small[8];
        std::strcpy(main, code);
        std::strcpy(small, code);
        fitBadgeCode(main, sizeof(main), false);
        fitBadgeCode(small, sizeof(small), true);
        EXPECT_LE(textWidth(main, TextFont::SemiBold18) + 2 * kBadgePadding, kBadgeMaxWidth) << code;
        EXPECT_LE(textWidth(small, TextFont::SemiBold18) + 2 * kSmallBadgePadding, kSmallBadgeMaxWidth) << code;
    }
    char kept[8] = "C3b";
    fitBadgeCode(kept, sizeof(kept), true);
    EXPECT_STREQ(kept, "C3b");
    char cut[8] = "Express";
    fitBadgeCode(cut, sizeof(cut), false);
    EXPECT_STREQ(cut + std::strlen(cut) - 2, "..");
}

TEST(LineBadge, OnlyMinutesAreShortenedToFitTheRow)
{
    // "19 min" may lose its unit; a clock time or hours are shown whole or not at all.
    for (const char* text : {"10h49", "06:24", "23:59"}) {
        char alt[32];
        std::strcpy(alt, text);
        const AdviceLayout l = layoutAdvice("Leave in 49 min", "Express", alt, 220);
        EXPECT_STREQ(alt, text);
        if (l.split) {
            EXPECT_EQ(l.altTextWidth, textWidth(text, TextFont::SemiBold18));
        }
    }
    char alt[32] = "Mon 06:12";  // never produced, and never cut to "Mon"
    layoutAdvice("Leave in 22 min, no later", nullptr, alt, 220);
    EXPECT_STREQ(alt, "Mon 06:12");
}
