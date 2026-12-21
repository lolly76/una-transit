#include "Departures.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#include "SDK/JSON/JsonStreamReader.hpp"

#include "AsciiFold.hpp"
#include "LineBadge.hpp"

namespace Transit
{

namespace
{

bool readString(const SDK::JsonStreamReader& json, const char* key, char* dst, size_t dstSize)
{
    std::string_view value;
    if (!json.get(key, value)) {
        return false;
    }
    copyJsonText(dst, dstSize, value.data(), value.size());
    return true;
}

int64_t floorDays(int64_t seconds)
{
    return seconds >= 0 ? seconds / 86400 : -((-seconds + 86399) / 86400);
}

// "7h53" for a wait too long to count in minutes.
void formatHours(int64_t seconds, char* out, size_t size)
{
    const long long minutes = static_cast<long long>(displayMinutes(seconds));
    std::snprintf(out, size, "%lldh%02lld", minutes / 60, minutes % 60);
}

// The local time of @p at, @p inSec from now: "06:12" within a day, "Mon 06:12"
// within six days, else "31 Dec 06:12".
void formatWhen(int64_t at, int64_t inSec, int32_t utcOffset, char* out, size_t size)
{
    static const char* const kWeekdays[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};  // day 0: 1970-01-01
    static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int64_t local = at + utcOffset;
    const int64_t day = floorDays(local);
    const int minutes = static_cast<int>((local - day * 86400) / 60);
    const int hh = minutes / 60;
    const int mm = minutes % 60;
    if (inSec < 86400) {
        std::snprintf(out, size, "%02d:%02d", hh, mm);
    } else if (inSec < 6 * 86400) {
        std::snprintf(out, size, "%s %02d:%02d", kWeekdays[((day % 7) + 7) % 7], hh, mm);
    } else {
        // Civil date from days since 1970-01-01 (proleptic Gregorian).
        const int64_t z = day + 719468;
        const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
        const int64_t doe = z - era * 146097;
        const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const int64_t mp = (5 * doy + 2) / 153;
        const int dom = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
        const int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
        std::snprintf(out, size, "%d %s %02d:%02d", dom, kMonths[month - 1], hh, mm);
    }
}

// A wait so long that the departure is named by its day: the walk no longer matters.
bool namedByDay(const Board* board, const Advice& advice)
{
    return board != nullptr && board->hasLocalTime && advice.departsInSec >= 86400;
}

bool readOptionalSeconds(const SDK::JsonStreamReader& json, const char* key, int32_t max,
                         int32_t& out)
{
    // Absent means 0. Present but not a number in range is an error: taking
    // it for 0 would drop the walk and tell the rider to leave too late.
    std::string_view raw;
    int64_t value = 0;
    if (json.get(key, raw)) {
        bool digits = !raw.empty() && raw.size() <= 9;
        for (const char c : raw) {
            digits = digits && c >= '0' && c <= '9';
        }
        if (!digits || !json.get(key, value) || value < 0 || value > max) {
            return false;
        }
    }
    out = static_cast<int32_t>(value);
    return true;
}

// Optional "RRGGBB" colour. A malformed value is ignored rather than rejecting
// the whole board: the default colour is shown instead.
void readOptionalColor(const SDK::JsonStreamReader& json, const char* key, bool& has,
                       uint8_t& out)
{
    std::string_view value;
    has = json.get(key, value) && parseHexColor(value.data(), value.size(), out);
}

Mode readMode(const SDK::JsonStreamReader& json)
{
    static const struct { const char* name; Mode mode; } kModes[] = {
        {"tram", Mode::Tram}, {"metro", Mode::Metro}, {"train", Mode::Train}, {"ferry", Mode::Ferry},
    };
    std::string_view value;
    if (json.get("mode", value)) {
        for (const auto& m : kModes) {
            if (value == m.name) {
                return m.mode;
            }
        }
    }
    return Mode::Bus;
}

// Keep the earliest kMaxDepartures, sorted by time.
void insertDeparture(Board& board, const Departure& d)
{
    size_t pos = board.count;
    while (pos > 0 && board.departures[pos - 1].at > d.at) {
        --pos;
    }
    if (pos >= kMaxDepartures) {
        return;
    }
    const size_t last = board.count < kMaxDepartures ? board.count : kMaxDepartures - 1;
    for (size_t i = last; i > pos; --i) {
        board.departures[i] = board.departures[i - 1];
    }
    board.departures[pos] = d;
    if (board.count < kMaxDepartures) {
        ++board.count;
    }
}

int firstAfter(const Board& board, int64_t now)
{
    for (size_t i = 0; i < board.count; ++i) {
        if (board.departures[i].at > now) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The departure after the advised one, for a rider who may miss it.
void setAlternative(const Board& board, int64_t now, Advice& advice)
{
    const size_t i = static_cast<size_t>(advice.departureIndex) + 1;
    if (advice.departureIndex >= 0 && i < board.count) {
        advice.alternativeIndex = static_cast<int>(i);
        advice.alternativeInSec = board.departures[i].at - now;
        advice.alternativeLeaveInSec =
            advice.alternativeInSec - static_cast<int64_t>(board.walkSec) - board.bufferSec;
    }
}

} // namespace

const char* lineOf(const Board& board, int index)
{
    if (index >= 0 && static_cast<size_t>(index) < board.count &&
        board.departures[index].line[0] != '\0') {
        return board.departures[index].line;
    }
    return board.line;
}

uint8_t lineColorOf(const Board& board, int index, uint8_t fallback)
{
    if (index >= 0 && static_cast<size_t>(index) < board.count && board.departures[index].hasLineColor) {
        return board.departures[index].lineColor;
    }
    if (board.hasLineColor && std::strcmp(lineOf(board, index), board.line) == 0) {
        return board.lineColor;
    }
    return fallback;
}

void formatAlternative(const Advice& advice, char* out, size_t outSize, const Board* board)
{
    if (outSize == 0) {
        return;
    }
    out[0] = '\0';
    // Days ahead, the departure after the first one is of no use yet.
    if (advice.alternativeIndex >= 0 && !namedByDay(board, advice)) {
        const bool leave = advice.action == Action::Wait || advice.action == Action::LeaveNow;
        const int64_t sec = leave ? advice.alternativeLeaveInSec : advice.alternativeInSec;
        if (sec < kClockFromSec) {
            std::snprintf(out, outSize, "%lld min", static_cast<long long>(displayMinutes(sec)));
        } else if (board != nullptr && board->hasLocalTime) {
            if (sec < 86400) {  // a day away or more it would need its day: left out
                const Departure& d = board->departures[advice.alternativeIndex];
                formatWhen(d.at - (advice.alternativeInSec - sec), sec, d.utcOffset, out, outSize);
            }
        } else {
            formatHours(sec, out, outSize);
        }
    }
}

void copyJsonText(char* dst, size_t dstSize, const char* src, size_t srcLen)
{
    if (dstSize == 0) {
        return;
    }
    const auto hex4 = [&](size_t at, uint32_t& value) {
        if (at + 4 > srcLen) {
            return false;
        }
        value = 0;
        for (size_t k = 0; k < 4; ++k) {
            const char c = src[at + k];
            const int digit = c >= '0' && c <= '9' ? c - '0'
                            : c >= 'a' && c <= 'f' ? c - 'a' + 10
                            : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) {
                return false;
            }
            value = value * 16 + static_cast<uint32_t>(digit);
        }
        return true;
    };

    size_t out = 0;
    size_t i = 0;
    while (i < srcLen) {
        char bytes[4];
        size_t n = 1;
        if (src[i] != '\\' || i + 1 >= srcLen) {
            // One whole UTF-8 character, as written.
            while (n < 4 && i + n < srcLen && (static_cast<unsigned char>(src[i + n]) & 0xC0) == 0x80) {
                ++n;
            }
            std::memcpy(bytes, src + i, n);
            i += n;
        } else {
            uint32_t cp = static_cast<unsigned char>(src[i + 1]);
            i += 2;
            if (cp == 'n' || cp == 'r' || cp == 't' || cp == 'b' || cp == 'f') {
                cp = ' ';
            } else if (cp == 'u') {
                uint32_t low = 0;
                if (!hex4(i, cp)) {
                    cp = '?';
                } else {
                    i += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= srcLen && src[i] == '\\' && src[i + 1] == 'u' &&
                        hex4(i + 2, low) && low >= 0xDC00 && low <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        i += 6;
                    } else if (cp >= 0xD800 && cp <= 0xDFFF) {
                        cp = '?';  // half of a pair
                    } else if (cp < 0x20) {
                        cp = ' ';
                    }
                }
            }
            if (cp < 0x80) {
                bytes[0] = static_cast<char>(cp);
            } else if (cp < 0x800) {
                n = 2;
                bytes[0] = static_cast<char>(0xC0 | (cp >> 6));
                bytes[1] = static_cast<char>(0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                n = 3;
                bytes[0] = static_cast<char>(0xE0 | (cp >> 12));
                bytes[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                bytes[2] = static_cast<char>(0x80 | (cp & 0x3F));
            } else {
                n = 4;
                bytes[0] = static_cast<char>(0xF0 | (cp >> 18));
                bytes[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                bytes[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                bytes[3] = static_cast<char>(0x80 | (cp & 0x3F));
            }
        }
        if (out + n > dstSize - 1) {
            break;  // never keep part of a character
        }
        std::memcpy(dst + out, bytes, n);
        out += n;
    }
    dst[out] = '\0';
}

void copyUtf8(char* dst, size_t dstSize, const char* src, size_t srcLen)
{
    if (dstSize == 0) {
        return;
    }
    size_t n = srcLen < dstSize - 1 ? srcLen : dstSize - 1;
    if (n < srcLen) {
        // Step back over continuation bytes (10xxxxxx) so a character is never split.
        while (n > 0 && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80) {
            --n;
        }
    }
    std::memcpy(dst, src, n);
    dst[n] = '\0';
}

bool readBoardHeader(const SDK::JsonStreamReader& json, Board& board)
{
    if (!readString(json, "line", board.line, sizeof(board.line))) {
        return false;
    }
    board.mode = readMode(json);
    readString(json, "stop", board.stop, sizeof(board.stop));
    readString(json, "direction", board.direction, sizeof(board.direction));
    readOptionalColor(json, "lineColor", board.hasLineColor, board.lineColor);
    readOptionalColor(json, "lineTextColor", board.hasLineTextColor, board.lineTextColor);
    return true;
}

ParseResult parseBoard(const char* data, size_t len, Board& out)
{
    if (data == nullptr || len == 0 || len > kMaxFileSize) {
        return ParseResult::InvalidJson;
    }

    SDK::JsonStreamReader json(data, len);
    if (!json.validate()) {
        return ParseResult::InvalidJson;
    }

    int32_t schema = 0;
    if (!json.get("schema", schema)) {
        return ParseResult::MissingField;
    }
    if (schema != kSchemaVersion) {
        return ParseResult::UnsupportedSchema;
    }

    Board board{};
    if (!json.get("generatedAt", board.generatedAt)) {
        return ParseResult::MissingField;
    }
    if (!readBoardHeader(json, board)) {
        return ParseResult::MissingField;
    }

    if (!readOptionalSeconds(json, "walkSec", kMaxWalkSec, board.walkSec) ||
        !readOptionalSeconds(json, "bufferSec", kMaxBufferSec, board.bufferSec)) {
        return ParseResult::InvalidValue;
    }

    size_t total = 0;
    if (!json.getArrayLength("departures", total)) {
        return ParseResult::MissingField;
    }

    // Any number of entries, in any order (the file size bounds them). Those
    // already gone when the data was obtained do not take one of the four places.
    char query[40];
    for (size_t i = 0; i < total; ++i) {
        Departure d{};
        std::snprintf(query, sizeof(query), "departures[%u].at", static_cast<unsigned>(i));
        if (!json.get(query, d.at)) {
            return ParseResult::MissingField;
        }
        std::snprintf(query, sizeof(query), "departures[%u].live", static_cast<unsigned>(i));
        json.get(query, d.live);
        std::snprintf(query, sizeof(query), "departures[%u].line", static_cast<unsigned>(i));
        readString(json, query, d.line, sizeof(d.line));
        std::snprintf(query, sizeof(query), "departures[%u].lineColor", static_cast<unsigned>(i));
        readOptionalColor(json, query, d.hasLineColor, d.lineColor);
        if (d.at > board.generatedAt) {
            insertDeparture(board, d);
        }
    }

    out = board;
    return ParseResult::Ok;
}

bool isFresh(int64_t generatedAt, int64_t now, int64_t staleAfterSec)
{
    const int64_t age = now - generatedAt;
    return age <= staleAfterSec && age >= -staleAfterSec;
}

Advice advise(const Board* board, int64_t now, int64_t staleAfterSec)
{
    Advice advice{Action::NoData, 0, -1, 0, 0, -1, 0, 0};
    if (board == nullptr) {
        return advice;
    }

    advice.dataAgeSec = now > board->generatedAt ? now - board->generatedAt : 0;

    const int next = firstAfter(*board, now);
    const int64_t margin = static_cast<int64_t>(board->walkSec) + board->bufferSec;

    if (!isFresh(board->generatedAt, now, staleAfterSec)) {
        advice.action = Action::Stale;
        if (next >= 0) {
            advice.departureIndex = next;
            advice.departsInSec = board->departures[next].at - now;
        }
        return advice;
    }

    if (board->expired) {
        advice.action = Action::Expired;
        return advice;
    }

    if (next < 0) {
        advice.action = Action::NoService;
        return advice;
    }

    for (size_t i = static_cast<size_t>(next); i < board->count; ++i) {
        const int64_t leaveIn = board->departures[i].at - margin - now;
        if (leaveIn >= 0) {
            advice.departureIndex = static_cast<int>(i);
            advice.departsInSec = board->departures[i].at - now;
            advice.leaveInSec = leaveIn;
            advice.action = leaveIn < kLeaveNowWindowSec ? Action::LeaveNow : Action::Wait;
            setAlternative(*board, now, advice);
            return advice;
        }
    }

    advice.action = Action::TooLate;
    advice.departureIndex = next;
    advice.departsInSec = board->departures[next].at - now;
    setAlternative(*board, now, advice);
    return advice;
}

int64_t displayMinutes(int64_t seconds)
{
    return seconds > 0 ? seconds / 60 : 0;
}

void formatGlance(const Board* board, const Advice& advice,
                  char* place, size_t placeSize, char* value, size_t valueSize)
{
    if (placeSize > 0) {
        place[0] = '\0';
    }
    if (board != nullptr && placeSize > 0) {
        const char* name = board->direction[0] != '\0' ? board->direction : board->stop;
        // Operator names keep their accents in the file; the glance fonts are ASCII only.
        foldToAscii(name, std::strlen(name), place, placeSize);
    } else {
        copyUtf8(place, placeSize, "UNA Transit", 11);
    }

    const long long departs = static_cast<long long>(displayMinutes(advice.departsInSec));
    const long long leave = static_cast<long long>(displayMinutes(advice.leaveInSec));
    char when[20];

    switch (advice.action) {
        case Action::NoData:
            std::snprintf(value, valueSize, "No data yet");
            break;
        case Action::Stale:
            if (advice.departureIndex >= 0 && advice.departsInSec >= kClockFromSec) {
                formatHours(advice.departsInSec, when, sizeof(when));
                std::snprintf(value, valueSize, "%s? old data", when);
            } else if (advice.departureIndex >= 0) {
                std::snprintf(value, valueSize, "%lld min? old data", departs);
            } else {
                std::snprintf(value, valueSize, "Old data");
            }
            break;
        case Action::Expired:
            std::snprintf(value, valueSize, "Timetable expired");
            break;
        case Action::NoService:
            std::snprintf(value, valueSize, "No departures");
            break;
        case Action::TooLate:
            if (advice.departsInSec < kClockFromSec) {
                std::snprintf(value, valueSize, "Next in %lld min", departs);
            } else if (board != nullptr && board->hasLocalTime) {
                const Departure& d = board->departures[advice.departureIndex];
                formatWhen(d.at, advice.departsInSec, d.utcOffset, when, sizeof(when));
                std::snprintf(value, valueSize, namedByDay(board, advice) ? "Next %s" : "Next at %s", when);
            } else {
                formatHours(advice.departsInSec, when, sizeof(when));
                std::snprintf(value, valueSize, "Next in %s", when);
            }
            break;
        case Action::LeaveNow:
            std::snprintf(value, valueSize, "Leave now");
            break;
        case Action::Wait:
            if (advice.leaveInSec < kClockFromSec) {
                std::snprintf(value, valueSize, "Leave in %lld min", leave);
            } else if (namedByDay(board, advice)) {
                const Departure& d = board->departures[advice.departureIndex];
                formatWhen(d.at, advice.departsInSec, d.utcOffset, when, sizeof(when));
                std::snprintf(value, valueSize, "Next %s", when);
            } else if (board != nullptr && board->hasLocalTime) {
                const Departure& d = board->departures[advice.departureIndex];
                formatWhen(d.at - (advice.departsInSec - advice.leaveInSec), advice.leaveInSec, d.utcOffset,
                           when, sizeof(when));
                std::snprintf(value, valueSize, "Leave at %s", when);
            } else {
                formatHours(advice.leaveInSec, when, sizeof(when));
                std::snprintf(value, valueSize, "Leave in %s", when);
            }
            break;
    }
}

} // namespace Transit
