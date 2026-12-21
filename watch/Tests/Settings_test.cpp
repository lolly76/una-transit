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
