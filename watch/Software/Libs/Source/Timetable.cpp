#include "Timetable.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#include "SDK/JSON/JsonStreamReader.hpp"

#include "LineBadge.hpp"

namespace Transit
{

namespace
{

struct Offset {
    int64_t from;    // Unix seconds
    int32_t offset;  // seconds east of UTC
};

int64_t floorDiv(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) {
        --q;
    }
    return q;
}

int32_t offsetAt(const Offset* offsets, size_t count, int64_t utc)
{
    int32_t result = offsets[0].offset;
    for (size_t i = 0; i < count && offsets[i].from <= utc; ++i) {
        result = offsets[i].offset;
    }
    return result;
}

// Next integer in a raw JSON array such as "[18297,20877]".
bool nextInt(const char*& p, const char* end, int64_t& value)
{
    while (p < end && !((*p >= '0' && *p <= '9') || *p == '-')) {
        ++p;
    }
    if (p >= end) {
        return false;
    }
    bool negative = false;
    if (*p == '-') {
        negative = true;
        ++p;
    }
    value = 0;
    while (p < end && *p >= '0' && *p <= '9') {
        value = value * 10 + (*p - '0');
        ++p;
    }
    if (negative) {
        value = -value;
    }
    return true;
}

// A flat JSON array of plain non-negative integers of at most nine digits,
// which is all a pattern holds. Anything else (a string, decimals, exponents,
// nested arrays, a number too long to be a time) is a damaged file.
bool isIntArray(std::string_view text)
{
    if (text.size() < 2 || text.front() != '[' || text.back() != ']') {
        return false;
    }
    size_t digits = 0;
    for (size_t i = 1; i + 1 < text.size(); ++i) {
        const char c = text[i];
        if (c >= '0' && c <= '9') {
            if (++digits > 9) {
                return false;
            }
        } else if (c == ',' || c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            digits = 0;
        } else {
            return false;
        }
    }
    return true;
}

constexpr int kLookAheadDays = 7;

int patternIndex(char letter)
{
    if (letter >= 'a' && letter <= 'z') return letter - 'a';
    if (letter >= 'A' && letter <= 'Z') return 26 + (letter - 'A');
    return -1;
}

struct LineInfo {
    char    code[kLineSize];
    bool    hasColor;
    uint8_t color;
};

// Keep the earliest kMaxDepartures, sorted.
void insert(Board& board, int64_t at, uint8_t line, const LineInfo* lines, int32_t utcOffset)
{
    size_t pos = board.count;
    while (pos > 0 && board.departures[pos - 1].at > at) {
        --pos;
    }
    if (pos >= kMaxDepartures) {
        return;
    }
    const size_t last = board.count < kMaxDepartures ? board.count : kMaxDepartures - 1;
    for (size_t i = last; i > pos; --i) {
        board.departures[i] = board.departures[i - 1];
    }
    Departure d{};
    d.at = at;
    d.live = false;
    d.utcOffset = utcOffset;
    if (line > 0) {
        std::memcpy(d.line, lines[line].code, kLineSize);
        d.hasLineColor = lines[line].hasColor;
        d.lineColor = lines[line].color;
    }
    board.departures[pos] = d;
    if (board.count < kMaxDepartures) {
        ++board.count;
    }
}

} // namespace

bool renewalNotice(int32_t daysLeft, char* out, size_t outSize)
{
    if (outSize == 0) {
        return false;
    }
    out[0] = '\0';
    if (daysLeft > kTimetableWarnDays) {
        return false;
    }
    if (daysLeft <= 0) {
        std::snprintf(out, outSize, "Update today");
    } else {
        std::snprintf(out, outSize, "Update in %dd", static_cast<int>(daysLeft));
    }
    return true;
}

bool renewalTurn(uint32_t ticks)
{
    return (ticks / 20) % 3 == 0;
}

bool daysFromYmd(int32_t ymd, int64_t& days)
{
    int64_t y = ymd / 10000;
    const int64_t m = ymd / 100 % 100;
    const int64_t d = ymd % 100;
    if (y < 1970 || y > 9999 || m < 1 || m > 12 || d < 1 || d > 31) {
        return false;
    }
    // Howard Hinnant's days_from_civil.
    y -= m <= 2 ? 1 : 0;
    const int64_t era = y / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    days = era * 146097 + doe - 719468;
    return true;
}

TimetableResult timetableBoard(const char* data, size_t len, int64_t now, Board& out,
                               TimetableInfo* info, int64_t leadSec)
{
    if (data == nullptr || len == 0 || len > kMaxTimetableSize) {
        return TimetableResult::InvalidJson;
    }
    SDK::JsonStreamReader json(data, len);
    if (!json.validate()) {
        return TimetableResult::InvalidJson;
    }
    int32_t schema = 0;
    if (!json.get("schema", schema)) {
        return TimetableResult::MissingField;
    }
    if (schema != kTimetableSchema) {
        return TimetableResult::UnsupportedSchema;
    }

    Board board{};
    // A frequent line can have more unreachable departures than the board
    // holds; keep the reachable ones apart, so the advice finds the first one.
    Board reachable{};
    if (!readBoardHeader(json, board)) {
        return TimetableResult::MissingField;
    }

    int32_t firstYmd = 0;
    std::string_view days;
    if (!json.get("firstDay", firstYmd) || !json.get("days", days)) {
        return TimetableResult::MissingField;
    }
    int64_t firstDay = 0;
    if (!daysFromYmd(firstYmd, firstDay) || days.empty()) {
        return TimetableResult::InvalidValue;
    }
    for (const char c : days) {
        if (patternIndex(c) < 0 && c != '.') {
            return TimetableResult::InvalidValue;
        }
    }
    const int64_t lastDay = firstDay + static_cast<int64_t>(days.size()) - 1;

    Offset offsets[kMaxUtcOffsets];
    size_t offsetCount = 0;
    if (!json.getArrayLength("utcOffsets", offsetCount) || offsetCount == 0) {
        return TimetableResult::MissingField;
    }
    if (offsetCount > kMaxUtcOffsets) {
        offsetCount = kMaxUtcOffsets;
    }
    char query[40];
    for (size_t i = 0; i < offsetCount; ++i) {
        std::snprintf(query, sizeof(query), "utcOffsets[%u][0]", static_cast<unsigned>(i));
        bool ok = json.get(query, offsets[i].from);
        std::snprintf(query, sizeof(query), "utcOffsets[%u][1]", static_cast<unsigned>(i));
        ok = ok && json.get(query, offsets[i].offset);
        if (!ok || offsets[i].offset < -14 * 3600 || offsets[i].offset > 14 * 3600 ||
            (i > 0 && offsets[i].from <= offsets[i - 1].from)) {
            return TimetableResult::InvalidValue;
        }
    }

    // Line codes of variants: index 0 is the board's line.
    LineInfo lines[kMaxTimetableLines] = {};
    size_t lineCount = 0;
    if (json.getArrayLength("lines", lineCount)) {
        if (lineCount > kMaxTimetableLines) {
            lineCount = kMaxTimetableLines;
        }
        for (size_t i = 0; i < lineCount; ++i) {
            std::string_view text;
            std::snprintf(query, sizeof(query), "lines[%u]", static_cast<unsigned>(i));
            if (json.get(query, text)) {
                copyJsonText(lines[i].code, kLineSize, text.data(), text.size());
            }
            // Optional colour per line, "" when the network gives none.
            std::snprintf(query, sizeof(query), "lineColors[%u]", static_cast<unsigned>(i));
            lines[i].hasColor = json.get(query, text) && parseHexColor(text.data(), text.size(), lines[i].color);
        }
    }

    size_t patternCount = 0;
    if (!json.getArrayLength("patterns", patternCount)) {
        return TimetableResult::MissingField;
    }

    const int64_t today = floorDiv(now + offsetAt(offsets, offsetCount, now), 86400);

    const auto scanDay = [&](int64_t day) -> TimetableResult {
        if (day < firstDay || day > lastDay) {
            return TimetableResult::Ok;
        }
        const int p = patternIndex(days[static_cast<size_t>(day - firstDay)]);
        if (p < 0) {
            return TimetableResult::Ok;  // no service that day
        }
        if (static_cast<size_t>(p) >= patternCount) {
            return TimetableResult::InvalidValue;
        }
        std::string_view times;
        std::snprintf(query, sizeof(query), "patterns[%d].t", p);
        if (!json.get(query, times)) {
            return TimetableResult::MissingField;
        }
        std::string_view lineIdx;
        std::snprintf(query, sizeof(query), "patterns[%d].l", p);
        const bool hasLines = json.get(query, lineIdx);
        if (!isIntArray(times) || (hasLines && !isIntArray(lineIdx))) {
            return TimetableResult::InvalidValue;
        }

        // GTFS counts times from "noon minus 12 h" of the service day: midnight,
        // except on the two days a year the clock changes before noon.
        const int64_t noonLocal = day * 86400 + 12 * 3600;
        const int64_t noonGuess = noonLocal - offsetAt(offsets, offsetCount, noonLocal);
        const int64_t origin = noonLocal - offsetAt(offsets, offsetCount, noonGuess) - 12 * 3600;

        const char* tp = times.data();
        const char* tend = tp + times.size();
        const char* lp = hasLines ? lineIdx.data() : nullptr;
        const char* lend = hasLines ? lp + lineIdx.size() : nullptr;
        int64_t t = 0;
        while (nextInt(tp, tend, t)) {
            int64_t l = 0;
            if (hasLines && !nextInt(lp, lend, l)) {
                return TimetableResult::InvalidValue;
            }
            if (t < 0 || t > 48 * 3600 || l < 0 || static_cast<size_t>(l) >= kMaxTimetableLines) {
                return TimetableResult::InvalidValue;
            }
            const int64_t at = origin + t;
            // The offset at the departure itself: the clock may change before it.
            const int32_t offset = at > now ? static_cast<int32_t>(offsetAt(offsets, offsetCount, at)) : 0;
            if (at >= now + leadSec) {
                insert(reachable, at, static_cast<uint8_t>(l), lines, offset);
            }
            if (at > now) {
                insert(board, at, static_cast<uint8_t>(l), lines, offset);
            }
        }
        return TimetableResult::Ok;
    };

    // Yesterday's service runs past midnight; tomorrow's starts after tonight's last bus.
    for (int64_t day = today - 1; day <= today + 1; ++day) {
        const TimetableResult result = scanDay(day);
        if (result != TimetableResult::Ok) {
            return result;
        }
    }
    // Nothing the rider can reach in those three days (a Sunday without service,
    // a timetable that starts later): the next day that has a departure, a week
    // of days at most.
    int64_t ahead = today + 2 > firstDay ? today + 2 : firstDay;
    for (int tried = 0; tried < kLookAheadDays && reachable.count == 0 && ahead <= lastDay; ++tried, ++ahead) {
        const TimetableResult result = scanDay(ahead);
        if (result != TimetableResult::Ok) {
            return result;
        }
    }

    if (reachable.count > 0) {
        board.count = reachable.count;
        std::memcpy(board.departures, reachable.departures, sizeof(board.departures));
    }
    board.generatedAt = now;  // a timetable does not go stale like real-time data
    board.hasLocalTime = true;
    // The last day's departures after midnight still run the day after.
    board.expired = today > lastDay && board.count == 0;
    if (info != nullptr) {
        info->firstDay = firstDay;
        info->lastDay = lastDay;
        info->daysLeft = static_cast<int32_t>(lastDay - today);
        info->utcOffset = offsetAt(offsets, offsetCount, now);
        info->started = today >= firstDay;
    }
    out = board;
    return TimetableResult::Ok;
}

int64_t timetableGoodUntil(const Board& board, const TimetableInfo& info, int64_t now, int64_t leadSec)
{
    int64_t until = (floorDiv(now + info.utcOffset, 86400) + 1) * 86400 - info.utcOffset;
    if (board.count > 0) {
        const int64_t first = board.departures[0].at;
        // Reachable while now <= first - lead; otherwise the board lists what is
        // left after now, and changes when the first has gone.
        const int64_t change = first - leadSec >= now ? first - leadSec + 1 : first;
        if (change < until) {
            until = change;
        }
    }
    return until > now ? until : now + 1;
}

} // namespace Transit
