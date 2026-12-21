#include <gtest/gtest.h>

#include <string>

#include "Timetable.hpp"

using namespace Transit;

namespace
{

constexpr int64_t kMidnightUtc = 1797811200;   // 2026-12-21 00:00 UTC, a Monday
constexpr int64_t kEightParis  = 1797836400;   // 2026-12-21 08:00 in Paris (UTC+1)

// Monday and Wednesday run pattern a, Tuesday b, Thursday nothing.
// Pattern a: 08:00, 08:10 and 01:00 after midnight (25:00), the last on C3b.
const std::string kTable = R"({
  "schema": 1, "generatedAt": 1, "line": "C3", "mode": "bus", "lineColor": "3FA435",
  "stop": "P. de Justice", "direction": "Amiral Mouchez", "lines": ["C3", "C3b"],
  "lineColors": ["3FA435", "E2001A"],
  "firstDay": 20261221, "days": "aba.",
  "utcOffsets": [[1797721200, 3600]],
  "patterns": [ {"t": [28800, 29400, 90000], "l": [0, 0, 1]}, {"t": [36000]} ]
})";

TimetableResult load(const std::string& json, int64_t now, Board& board, TimetableInfo* info = nullptr,
                     int64_t leadSec = 0)
{
    return timetableBoard(json.data(), json.size(), now, board, info, leadSec);
}

} // namespace

TEST(Timetable, ConvertsDates)
{
    int64_t days = 0;
    ASSERT_TRUE(daysFromYmd(19700101, days));
    EXPECT_EQ(days, 0);
    ASSERT_TRUE(daysFromYmd(20261221, days));
    EXPECT_EQ(days, 20808);
    ASSERT_TRUE(daysFromYmd(20000229, days));
    EXPECT_EQ(days, 11016);
    EXPECT_FALSE(daysFromYmd(20261301, days));
    EXPECT_FALSE(daysFromYmd(0, days));
}

TEST(Timetable, NextDeparturesInLocalTime)
{
    Board b{};
    TimetableInfo info{};
    ASSERT_EQ(load(kTable, kMidnightUtc + 3600, b, &info), TimetableResult::Ok);  // 02:00 in Paris
    EXPECT_STREQ(b.line, "C3");
    EXPECT_STREQ(b.direction, "Amiral Mouchez");
    EXPECT_TRUE(b.hasLineColor);
    EXPECT_FALSE(b.expired);
    EXPECT_EQ(info.daysLeft, 3);
    EXPECT_EQ(info.utcOffset, 3600);  // winter time in Paris
    ASSERT_EQ(b.count, 4u);
    EXPECT_EQ(b.departures[0].at, kEightParis);
    EXPECT_FALSE(b.departures[0].live);
    EXPECT_EQ(b.departures[1].at, kEightParis + 600);
    // Monday's 25:00 is Tuesday 01:00, on the variant.
    EXPECT_EQ(b.departures[2].at, kEightParis + 17 * 3600);
    EXPECT_STREQ(b.departures[2].line, "C3b");
    EXPECT_TRUE(b.departures[2].hasLineColor);
    EXPECT_EQ(b.departures[2].lineColor, 0x30);
    // Then Tuesday's pattern b at 10:00.
    EXPECT_EQ(b.departures[3].at, kEightParis + 26 * 3600);
    EXPECT_STREQ(b.departures[3].line, "");
}

TEST(Timetable, AfterMidnightBelongsToYesterday)
{
    // Tuesday 00:30 in Paris: Monday's 25:00 bus is still to come.
    Board b{};
    ASSERT_EQ(load(kTable, kEightParis + 16 * 3600 + 1800, b), TimetableResult::Ok);
    ASSERT_GE(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 17 * 3600);
}

TEST(Timetable, NoServiceDayAndExpiry)
{
    Board b{};
    // Thursday noon: no service that day, nothing after (last day).
    const int64_t thursdayNoon = kEightParis + 3 * 86400 + 4 * 3600;
    ASSERT_EQ(load(kTable, thursdayNoon, b), TimetableResult::Ok);
    EXPECT_EQ(b.count, 0u);
    EXPECT_FALSE(b.expired);
    EXPECT_EQ(advise(&b, thursdayNoon).action, Action::NoService);

    // Friday: past the last day.
    TimetableInfo info{};
    ASSERT_EQ(load(kTable, thursdayNoon + 86400, b, &info), TimetableResult::Ok);
    EXPECT_TRUE(b.expired);
    EXPECT_EQ(info.daysLeft, -1);
    const Advice a = advise(&b, thursdayNoon + 86400);
    EXPECT_EQ(a.action, Action::Expired);
    char place[32];
    char value[32];
    formatGlance(&b, a, place, sizeof(place), value, sizeof(value));
    EXPECT_STREQ(value, "Timetable expired");
}

TEST(Timetable, KeepsTheFirstReachableDepartureOnAFrequentLine)
{
    // Monday only, every two minutes from 08:02 to 08:12: more departures
    // within the walk than the board holds.
    const std::string table = R"({"schema":1,"line":"T","firstDay":20261221,"days":"a",)"
                              R"("utcOffsets":[[1797721200,3600]],)"
                              R"("patterns":[{"t":[28920,29040,29160,29280,29400,29520]}]})";
    Board b{};
    ASSERT_EQ(load(table, kEightParis, b, nullptr, 600), TimetableResult::Ok);
    b.walkSec = 480;
    b.bufferSec = 120;
    ASSERT_EQ(b.count, 2u);
    const Advice a = advise(&b, kEightParis);
    EXPECT_EQ(a.action, Action::LeaveNow);
    EXPECT_EQ(b.departures[a.departureIndex].at, kEightParis + 600);       // 08:10
    ASSERT_GE(a.alternativeIndex, 0);
    EXPECT_EQ(b.departures[a.alternativeIndex].at, kEightParis + 720);     // 08:12

    // At 08:05 none can be reached any more: the next ones, too late.
    const int64_t later = kEightParis + 300;
    ASSERT_EQ(load(table, later, b, nullptr, 600), TimetableResult::Ok);
    b.walkSec = 480;
    b.bufferSec = 120;
    ASSERT_EQ(b.count, 4u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 360);                      // 08:06
    const Advice late = advise(&b, later);
    EXPECT_EQ(late.action, Action::TooLate);
    EXPECT_EQ(late.departureIndex, 0);
}

TEST(Timetable, LastDayRunsPastMidnight)
{
    // Monday is the last day, with a bus at 25:10 (Tuesday 01:10).
    const std::string table = R"({"schema":1,"line":"T","firstDay":20261221,"days":"a",)"
                              R"("utcOffsets":[[1797721200,3600]],)"
                              R"("patterns":[{"t":[28800,90600]}]})";
    const int64_t tuesday0030 = kEightParis + 16 * 3600 + 1800;
    const int64_t tuesday0110 = kEightParis + 17 * 3600 + 600;
    Board b{};
    TimetableInfo info{};
    ASSERT_EQ(load(table, tuesday0030, b, &info, 300), TimetableResult::Ok);
    b.walkSec = 300;
    EXPECT_FALSE(b.expired);
    EXPECT_EQ(info.daysLeft, -1);
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, tuesday0110);
    const Advice a = advise(&b, tuesday0030);
    EXPECT_EQ(a.action, Action::Wait);
    EXPECT_EQ(a.leaveInSec, 35 * 60);

    // Once it has left, the timetable is over.
    ASSERT_EQ(load(table, tuesday0110 + 60, b, &info, 300), TimetableResult::Ok);
    EXPECT_TRUE(b.expired);
    EXPECT_EQ(b.count, 0u);
    EXPECT_EQ(advise(&b, tuesday0110 + 60).action, Action::Expired);
}

TEST(Timetable, NoServiceAtAll)
{
    // What make_timetable.py writes for days without any service.
    const std::string table = R"({"schema":1,"line":"T","firstDay":20261221,"days":".",)"
                              R"("utcOffsets":[[1797721200,3600]],"patterns":[]})";
    Board b{};
    ASSERT_EQ(load(table, kEightParis, b), TimetableResult::Ok);
    EXPECT_EQ(b.count, 0u);
    EXPECT_FALSE(b.expired);
    EXPECT_EQ(advise(&b, kEightParis).action, Action::NoService);
}

TEST(Timetable, NeverStale)
{
    Board b{};
    const int64_t now = kEightParis - 3600;
    ASSERT_EQ(load(kTable, now, b), TimetableResult::Ok);
    b.walkSec = 300;
    EXPECT_EQ(advise(&b, now).action, Action::Wait);
}

TEST(Timetable, FollowsTheClockChange)
{
    // 2027-03-28: Paris moves from UTC+1 to UTC+2 at 01:00 UTC.
    const std::string table = R"({"schema":1,"line":"T","firstDay":20270328,"days":"a",)"
                              R"("utcOffsets":[[1806109200,3600],[1806195600,7200]],)"
                              R"("patterns":[{"t":[5400,28800]}]})";
    Board b{};
    ASSERT_EQ(load(table, 1806109200 + 3600, b), TimetableResult::Ok);
    ASSERT_EQ(b.count, 2u);
    EXPECT_EQ(b.departures[0].at, 1806193800);  // 01:30, still winter time
    EXPECT_EQ(b.departures[1].at, 1806213600);  // 08:00 summer time
}

TEST(Timetable, RejectsBadFiles)
{
    Board b{};
    b.count = 3;
    EXPECT_EQ(load("not json", 0, b), TimetableResult::InvalidJson);
    EXPECT_EQ(load(R"({"schema":2})", 0, b), TimetableResult::UnsupportedSchema);
    EXPECT_EQ(load(R"({"schema":1,"line":"C3"})", 0, b), TimetableResult::MissingField);
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","firstDay":20261399,"days":"a",)"
                   R"("utcOffsets":[[0,0]],"patterns":[]})", 0, b),
              TimetableResult::InvalidValue);
    // A day letter with no pattern behind it.
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","firstDay":20261221,"days":"c",)"
                   R"("utcOffsets":[[0,3600]],"patterns":[{"t":[1]}]})", kMidnightUtc, b),
              TimetableResult::InvalidValue);
    EXPECT_EQ(b.count, 3u);  // untouched
}

TEST(Timetable, RenewalNoticeAlternatesWithTheDirection)
{
    char text[32] = "x";
    EXPECT_FALSE(renewalNotice(4, text, sizeof(text)));
    EXPECT_STREQ(text, "");
    ASSERT_TRUE(renewalNotice(3, text, sizeof(text)));
    EXPECT_STREQ(text, "Update in 3d");
    ASSERT_TRUE(renewalNotice(1, text, sizeof(text)));
    EXPECT_STREQ(text, "Update in 1d");
    ASSERT_TRUE(renewalNotice(0, text, sizeof(text)));
    EXPECT_STREQ(text, "Update today");
    ASSERT_TRUE(renewalNotice(-1, text, sizeof(text)));  // night buses after the last day
    EXPECT_STREQ(text, "Update today");

    // Two seconds of notice, then four of direction, at ten ticks a second.
    int notice = 0;
    for (uint32_t tick = 0; tick < 60; ++tick) {
        notice += renewalTurn(tick) ? 1 : 0;
    }
    EXPECT_EQ(notice, 20);
    EXPECT_TRUE(renewalTurn(0));
    EXPECT_TRUE(renewalTurn(19));
    EXPECT_FALSE(renewalTurn(20));
    EXPECT_FALSE(renewalTurn(59));
    EXPECT_TRUE(renewalTurn(60));
}
