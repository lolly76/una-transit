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
    copyUtf8(dst, dstSize, value.data(), value.size());
    return true;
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

void formatAlternative(const Advice& advice, char* out, size_t outSize)
{
    if (outSize == 0) {
        return;
    }
    out[0] = '\0';
    if (advice.alternativeIndex >= 0) {
        const bool leave = advice.action == Action::Wait || advice.action == Action::LeaveNow;
        const int64_t sec = leave ? advice.alternativeLeaveInSec : advice.alternativeInSec;
        std::snprintf(out, outSize, "%lld min", static_cast<long long>(displayMinutes(sec)));
    }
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

    switch (advice.action) {
        case Action::NoData:
            std::snprintf(value, valueSize, "No data yet");
            break;
        case Action::Stale:
            if (advice.departureIndex >= 0) {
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
            std::snprintf(value, valueSize, "Next in %lld min", departs);
            break;
        case Action::LeaveNow:
            std::snprintf(value, valueSize, "Leave now");
            break;
        case Action::Wait:
            std::snprintf(value, valueSize, "Leave in %lld min", leave);
            break;
    }
}

} // namespace Transit
