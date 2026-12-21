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

TEST(Timetable, CountsFromNoonMinusTwelveHoursOnClockChangeDays)
{
    // 2027-03-28: Paris moves from UTC+1 to UTC+2 at 01:00 UTC. Noon is
    // 10:00 UTC, so the service day starts at 22:00 UTC the day before and
    // GTFS 01:30:00 is 23:30 UTC, 00:30 on the clock.
    const std::string spring = R"({"schema":1,"line":"T","firstDay":20270328,"days":"a",)"
                               R"("utcOffsets":[[1806109200,3600],[1806195600,7200]],)"
                               R"("patterns":[{"t":[5400,28800]}]})";
    Board b{};
    ASSERT_EQ(load(spring, 1806109200 + 3600, b), TimetableResult::Ok);
    ASSERT_EQ(b.count, 2u);
    EXPECT_EQ(b.departures[0].at, 1806190200);  // 23:30 UTC on the 27th
    EXPECT_EQ(b.departures[1].at, 1806213600);  // 08:00 summer time: unchanged after the change

    // 2027-10-31: back to UTC+1 at 01:00 UTC. The service day starts at
    // 23:00 UTC the day before; 01:30:00 is 00:30 UTC.
    const std::string autumn = R"({"schema":1,"line":"T","firstDay":20271031,"days":"a",)"
                               R"("utcOffsets":[[1824800000,7200],[1824944400,3600]],)"
                               R"("patterns":[{"t":[5400,28800]}]})";
    ASSERT_EQ(load(autumn, 1824937200 - 3600, b), TimetableResult::Ok);
    ASSERT_EQ(b.count, 2u);
    EXPECT_EQ(b.departures[0].at, 1824942600);  // 00:30 UTC
    EXPECT_EQ(b.departures[1].at, 1824966000);  // 08:00 winter time

    // The day before the change, a departure at 25:00 is 01:00 on the clock
    // of the 31st, still summer time: an ordinary day counts from midnight.
    const std::string night = R"({"schema":1,"line":"T","firstDay":20271030,"days":"a",)"
                              R"("utcOffsets":[[1824800000,7200],[1824944400,3600]],)"
                              R"("patterns":[{"t":[28800,90000]}]})";
    ASSERT_EQ(load(night, 1824937200 - 1800, b), TimetableResult::Ok);  // 00:30 on the 31st
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, 1824937200);
}

TEST(Timetable, TheNightBeforeTheFirstCoveredDayIsServed)
{
    // The tool puts the eve in front, with only its departures after midnight.
    const std::string table = R"({"schema":1,"line":"C3","firstDay":20261220,"days":"ab",)"
                              R"("utcOffsets":[[0,3600]],"patterns":[{"t":[88200]},{"t":[28800]}]})";
    Board b{};
    ASSERT_EQ(load(table, kMidnightUtc - 3600 + 600, b), TimetableResult::Ok);  // 00:10 on the 21st in Paris
    ASSERT_EQ(b.count, 2u);
    EXPECT_EQ(b.departures[0].at, kMidnightUtc - 3600 + 1800);  // 00:30
    EXPECT_EQ(b.departures[1].at, kEightParis);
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
    // Pattern arrays must hold plain non-negative integers.
    for (const char* t : {R"([99999999999999999999999999])", R"([28800.5,30000])", R"([3e4])", R"("28800,30000")",
                          R"([[28800],[30000]])", R"(["08:00","09:00"])", R"([-5])", R"({"a":1})"}) {
        const std::string table = std::string(R"({"schema":1,"line":"C3","firstDay":20261221,"days":"a",)") +
                                  R"("utcOffsets":[[0,3600]],"patterns":[{"t":)" + t + "}]}";
        EXPECT_EQ(load(table, kMidnightUtc, b), TimetableResult::InvalidValue) << t;
    }
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","lines":["C3","X"],"firstDay":20261221,"days":"a",)"
                   R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800],"l":["1"]}]})", kMidnightUtc, b),
              TimetableResult::InvalidValue);
    // Day letters, and clock changes in order.
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","firstDay":20261221,"days":12,)"
                   R"("utcOffsets":[[0,3600]],"patterns":[{"t":[1]}]})", kMidnightUtc, b),
              TimetableResult::InvalidValue);
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","firstDay":20261221,"days":"a?",)"
                   R"("utcOffsets":[[0,3600]],"patterns":[{"t":[1]}]})", kMidnightUtc, b),
              TimetableResult::InvalidValue);
    EXPECT_EQ(load(R"({"schema":1,"line":"C3","firstDay":20261221,"days":"a",)"
                   R"("utcOffsets":[[1900000000,7200],[0,3600]],"patterns":[{"t":[1]}]})", kMidnightUtc, b),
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

TEST(Timetable, LooksAheadToTheNextDayWithADeparture)
{
    // Monday to Saturday, nothing on Sunday, then Monday again.
    const std::string week = R"({"schema":1,"line":"C3","firstDay":20261221,"days":"aaaaaa.a",)"
                             R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800]}]})";
    const int64_t saturdayNight = kMidnightUtc + 5 * 86400 + 22 * 3600;  // 23:00 in Paris
    Board b{};
    TimetableInfo info{};
    ASSERT_EQ(load(week, saturdayNight, b, &info), TimetableResult::Ok);
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 7 * 86400);
    EXPECT_TRUE(b.hasLocalTime);
    EXPECT_EQ(b.departures[0].utcOffset, 3600);
    EXPECT_TRUE(info.started);
    char place[32], value[32];
    formatGlance(&b, advise(&b, saturdayNight), place, sizeof(place), value, sizeof(value));
    EXPECT_STREQ(value, "Next Mon 08:00");

    // The last bus can no longer be reached (six minutes are needed, four are
    // left): Monday's is looked for all the same.
    const std::string late = R"({"schema":1,"line":"C3","firstDay":20261221,"days":"aaaaaa.a",)"
                             R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800,85800]}]})";
    ASSERT_EQ(timetableBoard(late.data(), late.size(), saturdayNight + 46 * 60, b, nullptr, 360), TimetableResult::Ok);
    ASSERT_GE(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 7 * 86400);

    // A holiday in the middle of the week: Wednesday evening, nothing on Thursday.
    const std::string holiday = R"({"schema":1,"line":"C3","firstDay":20261221,"days":"aaa.a",)"
                                R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800]}]})";
    ASSERT_EQ(load(holiday, kMidnightUtc + 2 * 86400 + 22 * 3600, b), TimetableResult::Ok);
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 4 * 86400);

    // Nothing in the rest of the timetable: still no departures, and not expired.
    const std::string last = R"({"schema":1,"line":"C3","firstDay":20261221,"days":"aaaaaa.",)"
                             R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800]}]})";
    ASSERT_EQ(load(last, saturdayNight, b), TimetableResult::Ok);
    EXPECT_EQ(b.count, 0u);
    EXPECT_FALSE(b.expired);
}

TEST(Timetable, ATimetableThatHasNotStartedGivesItsFirstDeparture)
{
    const std::string later = R"({"schema":1,"line":"C3","firstDay":20261226,"days":"aa",)"
                              R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800]}]})";
    Board b{};
    TimetableInfo info{};
    ASSERT_EQ(load(later, kMidnightUtc + 3600, b, &info), TimetableResult::Ok);  // Monday, five days before
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.departures[0].at, kEightParis + 5 * 86400);
    EXPECT_FALSE(info.started);  // so the glance does not ask for a new timetable
    char place[32], value[32];
    formatGlance(&b, advise(&b, kMidnightUtc + 3600), place, sizeof(place), value, sizeof(value));
    EXPECT_STREQ(value, "Next Sat 08:00");
}

TEST(Timetable, LineCodesDecodeJsonEscapes)
{
    const std::string table = R"({"schema":1,"line":"T\u00e9","lines":["T\u00e9","T\"b"],"firstDay":20261221,)"
                              R"("days":"a","utcOffsets":[[0,3600]],"patterns":[{"t":[28800],"l":[1]}]})";
    Board b{};
    ASSERT_EQ(load(table, kMidnightUtc, b), TimetableResult::Ok);
    EXPECT_STREQ(b.line, "T\xC3\xA9");
    EXPECT_STREQ(b.departures[0].line, "T\"b");
}

TEST(Timetable, ABoardIsKeptOnlyWhileItWouldComeOutTheSame)
{
    // Three days, 08:00, 08:20, 12:00 and 25:10, with a holiday in the middle.
    const std::string table = R"({"schema":1,"line":"C3","firstDay":20261221,"days":"a.a",)"
                              R"("utcOffsets":[[0,3600]],"patterns":[{"t":[28800,30000,43200,90600]}]})";
    const auto same = [](const Board& a, const Board& b) {
        if (a.count != b.count || a.expired != b.expired) {
            return false;
        }
        for (size_t i = 0; i < a.count; ++i) {
            if (a.departures[i].at != b.departures[i].at) {
                return false;
            }
        }
        return true;
    };
    for (const int64_t lead : {int64_t{0}, int64_t{360}, int64_t{7200}}) {
        int recomputed = 0;
        // From the day before to the day after, as the glance would: keep the board, then work it out again.
        for (int64_t now = kMidnightUtc - 30 * 3600; now < kMidnightUtc + 4 * 86400;) {
            Board kept{};
            TimetableInfo info{};
            ASSERT_EQ(timetableBoard(table.data(), table.size(), now, kept, &info, lead), TimetableResult::Ok);
            const int64_t until = timetableGoodUntil(kept, info, now, lead);
            ASSERT_GT(until, now);
            ASSERT_LE(until, now + 86400);
            // Unchanged at every moment tried inside the span, the last second included.
            for (const int64_t at : {now + (until - now > 1 ? 1 : 0), now + (until - now) / 2, until - 1}) {
                Board again{};
                TimetableInfo later{};
                ASSERT_EQ(timetableBoard(table.data(), table.size(), at, again, &later, lead), TimetableResult::Ok);
                ASSERT_TRUE(same(kept, again)) << "lead " << lead << " now " << now << " at " << at;
                ASSERT_EQ(info.daysLeft, later.daysLeft);
            }
            now = until;
            ++recomputed;
        }
        EXPECT_LT(recomputed, 40) << lead;  // a handful a day, not one every five seconds
    }
}
