#include <gtest/gtest.h>

#include <cstring>

#include "LineBadge.hpp"
#include "Settings.hpp"

using namespace Transit;

namespace
{

Board makeBoard()
{
    Board b{};
    std::strcpy(b.line, "C3");
    b.walkSec = 300;
    b.bufferSec = 60;
    b.hasLineColor = true;
    b.lineColor = 0x1D;
    b.count = 3;
    b.departures[0].at = 100;
    b.departures[1].at = 200;
    std::strcpy(b.departures[1].line, "C3b");
    b.departures[1].hasLineColor = true;
    b.departures[1].lineColor = 0x0B;
    b.departures[2].at = 300;
    std::strcpy(b.departures[2].line, "C3");
    b.departures[2].hasLineColor = true;
    b.departures[2].lineColor = 0x0B;
    return b;
}

} // namespace

TEST(Settings, DefaultsLeaveTheBoardAlone)
{
    Board b = makeBoard();
    const Settings s = defaultSettings();
    applySettings(s, b);
    EXPECT_EQ(b.walkSec, 300);
    EXPECT_EQ(b.bufferSec, 60);
    EXPECT_EQ(b.lineColor, 0x1D);
    EXPECT_EQ(staleAfterSec(s), kDefaultStaleSec);
    EXPECT_TRUE(s.showNext);
}

TEST(Settings, RiderTimesReplaceTheFile)
{
    Board b = makeBoard();
    Settings s = defaultSettings();
    s.hasWalk = true;
    s.walkMinutes = 12;
    s.hasBuffer = true;
    s.bufferMinutes = 0;
    s.staleMinutes = 10;
    applySettings(s, b);
    EXPECT_EQ(b.walkSec, 720);
    EXPECT_EQ(b.bufferSec, 0);
    EXPECT_EQ(staleAfterSec(s), 600);
}

TEST(Settings, RiderColourRecoloursTheLineButNotItsVariants)
{
    Board b = makeBoard();
    Settings s = defaultSettings();
    std::strcpy(s.lineColor, "#E2001A");
    applySettings(s, b);
    EXPECT_TRUE(b.hasLineColor);
    EXPECT_EQ(b.lineColor, 0x30);
    EXPECT_EQ(lineColorOf(b, 0, kDefaultLineColor), 0x30);
    EXPECT_EQ(lineColorOf(b, 1, kDefaultLineColor), 0x0B);  // C3b keeps its own
    EXPECT_EQ(lineColorOf(b, 2, kDefaultLineColor), 0x30);  // same line as the board
}

TEST(Settings, EmptyOrMalformedColourKeepsTheNetworks)
{
    for (const char* text : {"", "red", "12345"}) {
        Board b = makeBoard();
        Settings s = defaultSettings();
        std::strcpy(s.lineColor, text);
        applySettings(s, b);
        EXPECT_EQ(b.lineColor, 0x1D) << text;
    }
}

TEST(Settings, TimetableAlwaysTakesTheRiderTimes)
{
    Board b{};
    applySettings(defaultSettings(), b, true);
    EXPECT_EQ(b.walkSec, 300);
    EXPECT_EQ(b.bufferSec, 60);
}

TEST(Settings, ReadsTheSwitchTime)
{
    int32_t minutes = -1;
    ASSERT_TRUE(parseClock("16:30", minutes));
    EXPECT_EQ(minutes, 16 * 60 + 30);
    ASSERT_TRUE(parseClock("00:00", minutes));
    EXPECT_EQ(minutes, 0);
    ASSERT_TRUE(parseClock("23:59", minutes));
    EXPECT_EQ(minutes, 23 * 60 + 59);
    for (const char* text : {"", "9:30", "24:00", "12:60", "12-30", "12:300", "ab:cd"}) {
        EXPECT_FALSE(parseClock(text, minutes)) << text;
    }
    EXPECT_FALSE(parseClock(nullptr, minutes));
}

TEST(Settings, WayOutInTheMorningWayBackFromTheSwitchTime)
{
    Settings s = defaultSettings();
    ASSERT_TRUE(parseClock("16:30", s.returnFrom));
    // 2026-12-21 00:00 UTC; Paris is one hour ahead in winter.
    const int64_t midnightUtc = 1797811200;
    const int32_t paris = 3600;
    EXPECT_EQ(legAt(s, midnightUtc + 7 * 3600, paris), Leg::Outbound);             // 08:00
    EXPECT_EQ(legAt(s, midnightUtc + 15 * 3600 + 1799, paris), Leg::Outbound);     // 16:29:59
    EXPECT_EQ(legAt(s, midnightUtc + 15 * 3600 + 1800, paris), Leg::Return);       // 16:30
    EXPECT_EQ(legAt(s, midnightUtc + 22 * 3600 + 3599, paris), Leg::Return);       // 23:59:59
    EXPECT_EQ(legAt(s, midnightUtc + 23 * 3600, paris), Leg::Outbound);            // 00:00 next day
    // The local time, not UTC, decides: 16:00 UTC is 17:00 in Paris.
    EXPECT_EQ(legAt(s, midnightUtc + 16 * 3600, 0), Leg::Outbound);
    EXPECT_EQ(legAt(s, midnightUtc + 16 * 3600, paris), Leg::Return);
    // West of UTC.
    EXPECT_EQ(legAt(s, midnightUtc + 3600, -5 * 3600), Leg::Return);               // 20:00 the day before

    s.swapLegs = true;
    EXPECT_EQ(legAt(s, midnightUtc + 7 * 3600, paris), Leg::Return);
    EXPECT_EQ(legAt(s, midnightUtc + 20 * 3600, paris), Leg::Outbound);
}

TEST(Settings, ABrokenTimetableIsNeverReplacedByTheOtherDirection)
{
    using F = LegFile;
    // Both files: the leg for the time of day.
    LegChoice c = chooseLeg(Leg::Return, F::Usable, F::Usable);
    EXPECT_TRUE(c.show);
    EXPECT_EQ(c.leg, Leg::Return);
    c = chooseLeg(Leg::Outbound, F::Usable, F::Usable);
    EXPECT_TRUE(c.show);
    EXPECT_EQ(c.leg, Leg::Outbound);

    // A single file on purpose: shown all day.
    c = chooseLeg(Leg::Return, F::Usable, F::Missing);
    EXPECT_TRUE(c.show);
    EXPECT_EQ(c.leg, Leg::Outbound);
    EXPECT_FALSE(c.unreadable);
    c = chooseLeg(Leg::Outbound, F::Missing, F::Usable);
    EXPECT_TRUE(c.show);
    EXPECT_EQ(c.leg, Leg::Return);

    // The file for this time of day is broken: no instruction for the other trip.
    c = chooseLeg(Leg::Return, F::Usable, F::Broken);
    EXPECT_FALSE(c.show);
    EXPECT_TRUE(c.unreadable);
    c = chooseLeg(Leg::Outbound, F::Broken, F::Usable);
    EXPECT_FALSE(c.show);
    EXPECT_TRUE(c.unreadable);

    // The other file is broken, this one is fine: it is shown.
    c = chooseLeg(Leg::Outbound, F::Usable, F::Broken);
    EXPECT_TRUE(c.show);
    EXPECT_EQ(c.leg, Leg::Outbound);

    // A single broken file, or nothing at all.
    c = chooseLeg(Leg::Return, F::Broken, F::Missing);
    EXPECT_FALSE(c.show);
    EXPECT_TRUE(c.unreadable);
    c = chooseLeg(Leg::Return, F::Missing, F::Missing);
    EXPECT_FALSE(c.show);
    EXPECT_FALSE(c.unreadable);
}

TEST(Settings, TheRidersColourDropsTheNetworksTextColour)
{
    Board b{};
    std::strcpy(b.line, "C3");
    b.hasLineColor = true;
    b.lineColor = 0x00;
    b.hasLineTextColor = true;
    b.lineTextColor = 0x3F;  // white, chosen for the network's black badge
    Settings s = defaultSettings();
    std::strcpy(s.lineColor, "FFFF00");
    applySettings(s, b, true);
    EXPECT_EQ(b.lineColor, 0x3C);
    EXPECT_FALSE(b.hasLineTextColor);  // the glance then picks black by contrast
    EXPECT_EQ(contrastingText(b.lineColor), kColorBlack);

    // Without a rider's colour the network's pair is kept.
    Board keep{};
    keep.hasLineColor = keep.hasLineTextColor = true;
    applySettings(defaultSettings(), keep, true);
    EXPECT_TRUE(keep.hasLineTextColor);
}
