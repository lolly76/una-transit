#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "AsciiFold.hpp"
#include "Departures.hpp"

using Transit::foldToAscii;

namespace
{

std::string fold(const std::string& s, size_t size = 64)
{
    char out[64];
    foldToAscii(s.data(), s.size(), out, size);
    return out;
}

} // namespace

TEST(AsciiFold, KeepsAscii)
{
    EXPECT_EQ(fold("C3 Amiral Mouchez"), "C3 Amiral Mouchez");
    EXPECT_EQ(fold(""), "");
}

TEST(AsciiFold, DropsFrenchAccents)
{
    EXPECT_EQ(fold("H\xC3\xB4tel de Ville"), "Hotel de Ville");
    EXPECT_EQ(fold("\xC3\x89glise Sainte-Th\xC3\xA9r\xC3\xA8se"), "Eglise Sainte-Therese");
    EXPECT_EQ(fold("Gare Saint-Lazare \xC2\xAB C\xC5\x93ur \xC2\xBB"), "Gare Saint-Lazare \" Coeur \"");
    EXPECT_EQ(fold("La Fa\xC3\xA7onni\xC3\xA8re"), "La Faconniere");
}

TEST(AsciiFold, OtherLatinLetters)
{
    EXPECT_EQ(fold("Stra\xC3\x9F" "e"), "Strasse");
    EXPECT_EQ(fold("\xC5\x81\xC3\xB3" "d\xC5\xBA"), "Lodz");
    EXPECT_EQ(fold("K\xC3\xB8" "benhavn"), "Kobenhavn");
}

TEST(AsciiFold, PunctuationAndUnknown)
{
    EXPECT_EQ(fold("l\xE2\x80\x99" "avenue \xE2\x80\x93 nord\xE2\x80\xA6"), "l'avenue - nord...");
    EXPECT_EQ(fold("\xE5\x8D\x97\xE4\xBA\xAC"), "??");          // CJK
    EXPECT_EQ(fold("bus \xF0\x9F\x9A\x8C"), "bus ?");           // emoji
    EXPECT_EQ(fold("cut \xC3"), "cut ?");                       // truncated sequence
}

TEST(AsciiFold, FitsBufferWithoutSplittingAFoldedCharacter)
{
    EXPECT_EQ(fold("abc\xC3\x86", 5), "abc");  // "AE" would not fit in 4
    EXPECT_EQ(fold("abc\xC3\x86", 6), "abcAE");
    char one[1];
    EXPECT_EQ(foldToAscii("abc", 3, one, 1), 0u);
    EXPECT_EQ(one[0], '\0');
}

TEST(AsciiFold, GlanceTitleIsAscii)
{
    Transit::Board b{};
    std::strcpy(b.line, "T1");
    std::strcpy(b.direction, "H\xC3\xB4tel de Ville");
    b.generatedAt = 100;
    char title[32];
    char value[32];
    Transit::formatGlance(&b, Transit::advise(&b, 100), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(title, "Hotel de Ville");
}

TEST(AsciiFold, DecomposedAccentsAndCommonSigns)
{
    char out[32];
    foldToAscii("Ho\xCC\x82tel de Ville", 16, out, sizeof(out));  // o + combining circumflex
    EXPECT_STREQ(out, "Hotel de Ville");
    foldToAscii("Quai n\xC2\xB0" "5", 9, out, sizeof(out));
    EXPECT_STREQ(out, "Quai no5");
    foldToAscii("Paral\xC2\xB7lel 1\xC2\xBA 2\xC2\xAA", 18, out, sizeof(out));
    EXPECT_STREQ(out, "Paral.lel 1o 2a");
}
