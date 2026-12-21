#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "Departures.hpp"

using namespace Transit;

namespace
{

constexpr int64_t kNow = 1766300000;

ParseResult parse(const std::string& json, Board& board)
{
    return parseBoard(json.data(), json.size(), board);
}

Board makeBoard(int64_t generatedAt, int32_t walkSec, int32_t bufferSec,
                std::initializer_list<int64_t> times)
{
    Board board{};
    board.generatedAt = generatedAt;
    std::strcpy(board.line, "C3");
    std::strcpy(board.direction, "Amiral Mouchez");
    board.walkSec = walkSec;
    board.bufferSec = bufferSec;
    for (int64_t t : times) {
        Departure& d = board.departures[board.count++];
        d.at = t;
        d.live = true;
    }
    return board;
}

} // namespace

TEST(ParseBoard, ReadsSampleFile)
{
    const std::string json = R"({
        "schema": 1, "generatedAt": 1766300000, "line": "C3",
        "stop": "Palais de Justice", "direction": "Amiral Mouchez",
        "walkSec": 300, "bufferSec": 60,
        "departures": [ {"at": 1766300900, "live": false}, {"at": 1766300420, "live": true} ]
    })";
    Board board{};
    ASSERT_EQ(parse(json, board), ParseResult::Ok);
    EXPECT_EQ(board.generatedAt, 1766300000);
    EXPECT_STREQ(board.line, "C3");
    EXPECT_STREQ(board.stop, "Palais de Justice");
    EXPECT_STREQ(board.direction, "Amiral Mouchez");
    EXPECT_EQ(board.walkSec, 300);
    EXPECT_EQ(board.bufferSec, 60);
    ASSERT_EQ(board.count, 2u);
    // Sorted by time.
    EXPECT_EQ(board.departures[0].at, 1766300420);
    EXPECT_TRUE(board.departures[0].live);
    EXPECT_EQ(board.departures[1].at, 1766300900);
    EXPECT_FALSE(board.departures[1].live);
}

TEST(ParseBoard, OptionalFieldsDefault)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"T1","departures":[{"at":10}]})", board),
              ParseResult::Ok);
    EXPECT_STREQ(board.stop, "");
    EXPECT_STREQ(board.direction, "");
    EXPECT_EQ(board.walkSec, 0);
    EXPECT_EQ(board.bufferSec, 0);
    EXPECT_FALSE(board.hasLineColor);
    EXPECT_FALSE(board.hasLineTextColor);
    EXPECT_EQ(board.mode, Mode::Bus);
    ASSERT_EQ(board.count, 1u);
    EXPECT_FALSE(board.departures[0].live);
}

TEST(ParseBoard, EmptyDeparturesMeansNoService)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","departures":[]})", board),
              ParseResult::Ok);
    EXPECT_EQ(board.count, 0u);
}

TEST(ParseBoard, KeepsAtMostFourDepartures)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":0,"line":"C3","departures":
        [{"at":1},{"at":2},{"at":3},{"at":4},{"at":5},{"at":6}]})", board), ParseResult::Ok);
    EXPECT_EQ(board.count, kMaxDepartures);
    EXPECT_EQ(board.departures[3].at, 4);
}

TEST(ParseBoard, KeepsTheFourEarliestWhateverTheirOrder)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":1000,"line":"C3","departures":
        [{"at":5000},{"at":6000},{"at":7000},{"at":8000},{"at":2000,"line":"C3b"}]})", board),
              ParseResult::Ok);
    ASSERT_EQ(board.count, kMaxDepartures);
    EXPECT_EQ(board.departures[0].at, 2000);
    EXPECT_STREQ(board.departures[0].line, "C3b");
    EXPECT_EQ(board.departures[3].at, 7000);
}

TEST(ParseBoard, DeparturesAlreadyGoneDoNotTakeAPlace)
{
    // Four entries that had left when the data was obtained, then two to come.
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":1000,"line":"C3","walkSec":60,"departures":
        [{"at":900},{"at":950},{"at":980},{"at":990},{"at":2000},{"at":2600}]})", board),
              ParseResult::Ok);
    ASSERT_EQ(board.count, 2u);
    EXPECT_EQ(board.departures[0].at, 2000);
    const Advice a = advise(&board, 1000);
    EXPECT_EQ(a.action, Action::Wait);
    EXPECT_EQ(a.departureIndex, 0);
    EXPECT_EQ(a.alternativeIndex, 1);
}

TEST(ParseBoard, RejectsBadInput)
{
    Board board{};
    board.walkSec = 42;
    EXPECT_EQ(parse("", board), ParseResult::InvalidJson);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","depar)", board),
              ParseResult::InvalidJson);
    EXPECT_EQ(parse(R"({"schema":2,"generatedAt":5,"line":"C3","departures":[]})", board),
              ParseResult::UnsupportedSchema);
    EXPECT_EQ(parse(R"({"generatedAt":5,"line":"C3","departures":[]})", board),
              ParseResult::MissingField);
    EXPECT_EQ(parse(R"({"schema":1,"line":"C3","departures":[]})", board),
              ParseResult::MissingField);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"departures":[]})", board),
              ParseResult::MissingField);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3"})", board),
              ParseResult::MissingField);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","departures":[{"live":true}]})",
                    board), ParseResult::MissingField);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","walkSec":-1,"departures":[]})",
                    board), ParseResult::InvalidValue);
    EXPECT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","bufferSec":99999,"departures":[]})",
                    board), ParseResult::InvalidValue);
    // Untouched on failure.
    EXPECT_EQ(board.walkSec, 42);
}

TEST(ParseBoard, CutsLongNamesOnCharacterBoundary)
{
    // 30 ASCII bytes then "é" (2 bytes): 32 bytes do not fit in 31.
    const std::string name = std::string(30, 'a') + "\xC3\xA9";
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","stop":")" + name +
                    R"(","departures":[]})", board), ParseResult::Ok);
    EXPECT_EQ(std::string(board.stop), std::string(30, 'a'));
}

TEST(Advise, NoBoardMeansNoData)
{
    const Advice a = advise(nullptr, kNow);
    EXPECT_EQ(a.action, Action::NoData);
    EXPECT_EQ(a.departureIndex, -1);
}

TEST(Advise, WaitsUntilTimeToLeave)
{
    // Departs in 10 min, 5 min walk + 1 min buffer: leave in 4 min.
    const Board b = makeBoard(kNow, 300, 60, {kNow + 600, kNow + 1200});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::Wait);
    EXPECT_EQ(a.departureIndex, 0);
    EXPECT_EQ(a.departsInSec, 600);
    EXPECT_EQ(a.leaveInSec, 240);
}

TEST(Advise, LeaveNowInsideLastMinute)
{
    const Board b = makeBoard(kNow, 300, 60, {kNow + 400});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::LeaveNow);
    EXPECT_EQ(a.leaveInSec, 40);
}

TEST(Advise, SkipsUnreachableDepartureForNextOne)
{
    // First bus in 3 min cannot be reached with a 6 min margin.
    const Board b = makeBoard(kNow, 300, 60, {kNow + 180, kNow + 900});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::Wait);
    EXPECT_EQ(a.departureIndex, 1);
    EXPECT_EQ(a.leaveInSec, 540);
}

TEST(Advise, IgnoresDeparturesInThePast)
{
    const Board b = makeBoard(kNow - 60, 0, 0, {kNow - 30, kNow + 300});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.departureIndex, 1);
    EXPECT_EQ(a.departsInSec, 300);
}

TEST(Advise, TooLateWhenNoDepartureIsReachable)
{
    const Board b = makeBoard(kNow, 300, 60, {kNow + 120, kNow + 200});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::TooLate);
    EXPECT_EQ(a.departureIndex, 0);
    EXPECT_EQ(a.departsInSec, 120);
}

TEST(Advise, NoServiceWhenNothingLeft)
{
    const Board empty = makeBoard(kNow, 0, 0, {});
    EXPECT_EQ(advise(&empty, kNow).action, Action::NoService);
    const Board past = makeBoard(kNow - 30, 0, 0, {kNow - 10});
    EXPECT_EQ(advise(&past, kNow).action, Action::NoService);
}

TEST(Advise, StaleDataHidesInstructionToLeave)
{
    const Board b = makeBoard(kNow - 121, 0, 0, {kNow + 600});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::Stale);
    EXPECT_EQ(a.dataAgeSec, 121);
    EXPECT_EQ(a.departureIndex, 0);
    EXPECT_EQ(a.leaveInSec, 0);

    // Exactly at the threshold is still fresh.
    const Board fresh = makeBoard(kNow - 120, 0, 0, {kNow + 600});
    EXPECT_EQ(advise(&fresh, kNow).action, Action::Wait);
}

TEST(Advise, FutureTimestampCountsAsFresh)
{
    const Board b = makeBoard(kNow + 30, 0, 0, {kNow + 600});
    EXPECT_EQ(advise(&b, kNow).dataAgeSec, 0);
    EXPECT_EQ(advise(&b, kNow).action, Action::Wait);
}

TEST(Advise, DataDatedTooFarAheadIsNotTrusted)
{
    // Up to the stale threshold ahead is clock skew; beyond, the age is unknown.
    const Board edge = makeBoard(kNow + 120, 0, 0, {kNow + 600});
    EXPECT_EQ(advise(&edge, kNow).action, Action::Wait);
    const Board ahead = makeBoard(kNow + 121, 0, 0, {kNow + 600});
    EXPECT_EQ(advise(&ahead, kNow).action, Action::Stale);
    const Board tomorrow = makeBoard(kNow + 86400, 0, 0, {});
    EXPECT_EQ(advise(&tomorrow, kNow).action, Action::Stale);
    // The rider's own threshold applies both ways.
    EXPECT_EQ(advise(&ahead, kNow, 600).action, Action::Wait);

    EXPECT_TRUE(isFresh(kNow, kNow, 120));
    EXPECT_TRUE(isFresh(kNow - 120, kNow, 120));
    EXPECT_FALSE(isFresh(kNow - 121, kNow, 120));
    EXPECT_TRUE(isFresh(kNow + 120, kNow, 120));
    EXPECT_FALSE(isFresh(kNow + 121, kNow, 120));
}

TEST(FormatGlance, Texts)
{
    char title[32];
    char value[32];
    const Board b = makeBoard(kNow, 300, 60, {kNow + 600});

    formatGlance(&b, advise(&b, kNow), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(title, "Amiral Mouchez");
    EXPECT_STREQ(value, "Leave in 4 min");

    formatGlance(&b, advise(&b, kNow + 200, 3600), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(value, "Leave now");

    formatGlance(&b, advise(&b, kNow + 400, 3600), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(value, "Next in 3 min");

    const Board old = makeBoard(kNow - 600, 0, 0, {kNow + 300});
    formatGlance(&old, advise(&old, kNow), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(value, "5 min? old data");

    formatGlance(nullptr, advise(nullptr, kNow), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(title, "UNA Transit");
    EXPECT_STREQ(value, "No data yet");
}

TEST(FormatGlance, TitleFallsBackToStopAndFitsBuffer)
{
    char title[32];
    char value[32];
    Board b = makeBoard(kNow, 0, 0, {});
    b.direction[0] = '\0';
    std::strcpy(b.stop, "Palais de Justice");
    formatGlance(&b, advise(&b, kNow), title, sizeof(title), value, sizeof(value));
    EXPECT_STREQ(title, "Palais de Justice");
    EXPECT_STREQ(value, "No departures");

    std::strcpy(b.direction, "0123456789012345678901234567890");  // 31 bytes
    formatGlance(&b, advise(&b, kNow), title, sizeof(title), value, sizeof(value));
    EXPECT_EQ(std::strlen(title), 31u);
}

TEST(ParseBoard, ReadsLineColors)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","lineColor":"3FA435",)"
                    R"("lineTextColor":"#FFFFFF","departures":[]})", board),
              ParseResult::Ok);
    ASSERT_TRUE(board.hasLineColor);
    EXPECT_EQ(board.lineColor, 0x1D);
    ASSERT_TRUE(board.hasLineTextColor);
    EXPECT_EQ(board.lineTextColor, 0x3F);
}

TEST(ParseBoard, IgnoresMalformedLineColor)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","lineColor":"green",)"
                    R"("lineTextColor":"","departures":[]})", board),
              ParseResult::Ok);
    EXPECT_FALSE(board.hasLineColor);
    EXPECT_FALSE(board.hasLineTextColor);
}

TEST(ParseBoard, ReadsMode)
{
    const struct { const char* json; Mode mode; } cases[] = {
        {"bus", Mode::Bus}, {"tram", Mode::Tram}, {"metro", Mode::Metro},
        {"train", Mode::Train}, {"ferry", Mode::Ferry}, {"cable car", Mode::Bus}, {"Train", Mode::Bus},
    };
    for (const auto& c : cases) {
        Board board{};
        const std::string json = std::string(R"({"schema":1,"generatedAt":5,"line":"K","mode":")") +
                                 c.json + R"(","departures":[]})";
        ASSERT_EQ(parse(json, board), ParseResult::Ok) << c.json;
        EXPECT_EQ(board.mode, c.mode) << c.json;
    }
}

TEST(ParseBoard, ReadsDepartureVariants)
{
    Board board{};
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","lineColor":"3FA435","departures":[)"
                    R"({"at":30,"line":"C3b"},{"at":20},{"at":40,"line":"4","lineColor":"E2001A"}]})",
                    board),
              ParseResult::Ok);
    ASSERT_EQ(board.count, 3u);
    EXPECT_STREQ(board.departures[0].line, "");
    EXPECT_STREQ(board.departures[1].line, "C3b");
    EXPECT_STREQ(board.departures[2].line, "4");
    EXPECT_STREQ(lineOf(board, 0), "C3");
    EXPECT_STREQ(lineOf(board, 1), "C3b");
    EXPECT_STREQ(lineOf(board, -1), "C3");
    EXPECT_EQ(lineColorOf(board, 0, 0x0A), 0x1D);  // the board's line and colour
    EXPECT_EQ(lineColorOf(board, 1, 0x0A), 0x0A);  // a variant without a colour
    EXPECT_EQ(lineColorOf(board, 2, 0x0A), 0x30);
}

TEST(Advise, OffersTheNextDepartureAsAlternative)
{
    // Leave in 4 min for the bus in 10 min; for the one after (25 min), leave in 19.
    const Board b = makeBoard(kNow, 300, 60, {kNow + 600, kNow + 1500});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.action, Action::Wait);
    EXPECT_EQ(a.departureIndex, 0);
    EXPECT_EQ(a.alternativeIndex, 1);
    EXPECT_EQ(a.alternativeInSec, 1500);
    EXPECT_EQ(a.alternativeLeaveInSec, 1140);
    char text[16];
    formatAlternative(a, text, sizeof(text));
    EXPECT_STREQ(text, "19 min");
}

TEST(Advise, NoAlternativeAfterTheLastDepartureOrWhenStale)
{
    const Board one = makeBoard(kNow, 0, 0, {kNow + 600});
    Advice a = advise(&one, kNow);
    EXPECT_EQ(a.alternativeIndex, -1);
    char text[16];
    formatAlternative(a, text, sizeof(text));
    EXPECT_STREQ(text, "");

    const Board old = makeBoard(kNow - 600, 0, 0, {kNow + 300, kNow + 900});
    a = advise(&old, kNow);
    EXPECT_EQ(a.action, Action::Stale);
    EXPECT_EQ(a.alternativeIndex, -1);
}

TEST(Advise, AlternativeFollowsAMissedDeparture)
{
    // The first bus cannot be reached: advise the second, offer the third.
    const Board b = makeBoard(kNow, 300, 0, {kNow + 120, kNow + 900, kNow + 1800});
    const Advice a = advise(&b, kNow);
    EXPECT_EQ(a.departureIndex, 1);
    EXPECT_EQ(a.alternativeIndex, 2);
}

TEST(Advise, AlternativeCountsToDepartureWhenTooLate)
{
    // Neither bus can be reached: both numbers are times to departure.
    const Board b = makeBoard(kNow, 600, 0, {kNow + 120, kNow + 300});
    const Advice a = advise(&b, kNow);
    ASSERT_EQ(a.action, Action::TooLate);
    char text[16];
    formatAlternative(a, text, sizeof(text));
    EXPECT_STREQ(text, "5 min");
}

TEST(ParseBoard, RejectsAMalformedWalkOrMarginInsteadOfDroppingIt)
{
    Board board{};
    board.walkSec = 42;
    for (const char* bad : {R"("wrong")", R"("")", "300.5", "true", "null", "[300]", "-5", "1e3"}) {
        const std::string walk = std::string(R"({"schema":1,"generatedAt":5,"line":"C3","walkSec":)") + bad +
                                 R"(,"departures":[]})";
        EXPECT_EQ(parse(walk, board), ParseResult::InvalidValue) << bad;
        const std::string margin = std::string(R"({"schema":1,"generatedAt":5,"line":"C3","bufferSec":)") +
                                   bad + R"(,"departures":[]})";
        EXPECT_EQ(parse(margin, board), ParseResult::InvalidValue) << bad;
    }
    EXPECT_EQ(board.walkSec, 42);  // the last good board is kept

    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","walkSec":0,"bufferSec":3600,"departures":[]})",
                    board), ParseResult::Ok);
    EXPECT_EQ(board.walkSec, 0);
    EXPECT_EQ(board.bufferSec, 3600);
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","departures":[]})", board), ParseResult::Ok);
    EXPECT_EQ(board.walkSec, 0);  // omitted: the documented default
    // A number written as a string still gives the value that was meant.
    ASSERT_EQ(parse(R"({"schema":1,"generatedAt":5,"line":"C3","walkSec":"300","departures":[]})", board),
              ParseResult::Ok);
    EXPECT_EQ(board.walkSec, 300);
}

TEST(Departures, JsonEscapesAreDecodedBeforeCutting)
{
    Board b{};
    const std::string json = R"({"schema":1,"generatedAt":5,"line":"C\u0033","stop":"Gare \"Centre\" A\/B",)"
                             R"("direction":"H\u00f4tel \"Dieu\"","departures":[{"at":100,"line":"T\u00e9"}]})";
    ASSERT_EQ(parseBoard(json.data(), json.size(), b), ParseResult::Ok);
    EXPECT_STREQ(b.line, "C3");
    EXPECT_STREQ(b.stop, "Gare \"Centre\" A/B");
    EXPECT_STREQ(b.direction, "H\xC3\xB4tel \"Dieu\"");
    EXPECT_STREQ(b.departures[0].line, "T\xC3\xA9");

    char out[8];
    copyJsonText(out, sizeof(out), R"(a\\b\n\ud83d\ude8c!)", 19);  // backslash, newline, a bus emoji
    EXPECT_STREQ(out, "a\\b ");  // the four-byte emoji does not fit whole in what is left
    char wide[16];
    copyJsonText(wide, sizeof(wide), R"(\ud83d\ude8c\ud83dx\u12)", 24);
    EXPECT_STREQ(wide, "\xF0\x9F\x9A\x8C?x?12");  // a pair, half a pair, a cut escape
}

namespace
{
// 22:01 in Paris on Sunday 2026-12-20; the next departures are at 06:00 and 06:30.
constexpr int64_t kLateEvening = 1797800460;

Board nightBoard(int64_t first, bool localTime)
{
    Board b{};
    std::strcpy(b.line, "C3");
    b.walkSec = 300;
    b.bufferSec = 60;
    b.generatedAt = kLateEvening;
    b.count = 2;
    b.departures[0].at = first;
    b.departures[1].at = first + 1800;
    b.hasLocalTime = localTime;
    b.departures[0].utcOffset = b.departures[1].utcOffset = 3600;
    return b;
}

void texts(const Board& b, std::string& value, std::string& alt)
{
    char place[32], v[32], a[32];
    const Advice advice = advise(&b, kLateEvening);
    formatGlance(&b, advice, place, sizeof(place), v, sizeof(v));
    formatAlternative(advice, a, sizeof(a), &b);
    value = v;
    alt = a;
}
}

TEST(Format, LongWaitsAreNotCountedInMinutes)
{
    std::string value, alt;
    texts(nightBoard(1797829200, true), value, alt);  // 06:00 on Monday
    EXPECT_EQ(value, "Leave at 05:54");
    EXPECT_EQ(alt, "06:24");
    texts(nightBoard(1797829200, false), value, alt);  // a departures file: no local time
    EXPECT_EQ(value, "Leave in 7h53");
    EXPECT_EQ(alt, "8h23");
    texts(nightBoard(kLateEvening + 95 * 60, true), value, alt);  // leave in 89 min: still minutes
    EXPECT_EQ(value, "Leave in 89 min");
    EXPECT_EQ(alt, "00:00");  // leave at midnight for the 00:06
    texts(nightBoard(1798002720, true), value, alt);  // Wednesday 06:12
    EXPECT_EQ(value, "Next Wed 06:12");
    EXPECT_EQ(alt, "");  // days ahead, one departure is enough
    texts(nightBoard(1798693920, true), value, alt);  // eleven days on
    EXPECT_EQ(value, "Next 31 Dec 06:12");
    EXPECT_EQ(alt, "");
    texts(nightBoard(1798866720, true), value, alt);
    EXPECT_EQ(value, "Next 2 Jan 06:12");

    // The clock goes back an hour between the two: each has its own offset.
    Board change = nightBoard(1797829200, true);
    change.departures[0].utcOffset = 7200;
    texts(change, value, alt);
    EXPECT_EQ(value, "Leave at 06:54");
    EXPECT_EQ(alt, "06:24");

    // The one after is a day away or more: it would need its day, so it is left out.
    Board gap = nightBoard(kLateEvening + 20 * 60, true);
    gap.departures[1].at = kLateEvening + 30 * 3600;
    texts(gap, value, alt);
    EXPECT_EQ(value, "Leave in 14 min");
    EXPECT_EQ(alt, "");

    // Old data keeps the same units.
    Board old = nightBoard(1797829200, false);
    old.generatedAt = kLateEvening - 600;
    texts(old, value, alt);
    EXPECT_EQ(value, "7h59? old data");

    // Too late for the first, which leaves in more than 90 minutes: a two-hour walk.
    Board far = nightBoard(kLateEvening + 100 * 60, true);
    far.walkSec = 2 * 3600;
    far.count = 1;
    texts(far, value, alt);
    EXPECT_EQ(value, "Next at 23:41");
}
