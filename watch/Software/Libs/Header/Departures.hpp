#ifndef DEPARTURES_HPP
#define DEPARTURES_HPP

#include <cstddef>
#include <cstdint>

// Departure board sent by the companion apps (docs/departures-file.md) and the
// logic that turns it into an instruction for the rider. No kernel dependency,
// so it is unit-tested on the PC.
namespace Transit
{

constexpr int32_t kSchemaVersion       = 1;
constexpr size_t  kMaxDepartures       = 4;
constexpr size_t  kLineSize            = 8;   // 7 bytes + NUL
constexpr size_t  kNameSize            = 32;  // 31 bytes + NUL
constexpr int32_t kMaxWalkSec          = 2 * 3600;
constexpr int32_t kMaxBufferSec        = 3600;
constexpr int64_t kDefaultStaleSec     = 120;
constexpr int64_t kLeaveNowWindowSec   = 60;
constexpr size_t  kMaxFileSize         = 1024;
constexpr const char* kFileName        = "departures.json";

/// Kind of vehicle, for the icon. Unknown or missing values mean Bus.
enum class Mode : uint8_t { Bus, Tram, Metro, Train, Ferry };

struct Departure {
    int64_t at;    // Unix seconds, UTC
    bool    live;  // real-time prediction rather than a scheduled time
};

struct Board {
    int64_t   generatedAt;
    char      line[kLineSize];
    Mode      mode;
    char      stop[kNameSize];
    char      direction[kNameSize];
    bool      hasLineColor;      // lineColor was given
    uint8_t   lineColor;         // glance RGB222 byte (RRGGBB, 2 bits each)
    bool      hasLineTextColor;  // lineTextColor was given
    uint8_t   lineTextColor;
    int32_t   walkSec;
    int32_t   bufferSec;
    Departure departures[kMaxDepartures];  // sorted by time
    size_t    count;
};

enum class ParseResult {
    Ok,
    InvalidJson,
    UnsupportedSchema,
    MissingField,
    InvalidValue,
};

/// Parse a departures file. @p out is only written when the result is Ok.
ParseResult parseBoard(const char* data, size_t len, Board& out);

enum class Action {
    NoData,     // nothing usable has been received
    Stale,      // data too old to tell the rider to leave
    NoService,  // no departure after now
    TooLate,    // upcoming departures exist, none can be reached in time
    LeaveNow,
    Wait,
};

struct Advice {
    Action  action;
    int64_t dataAgeSec;      // now - generatedAt, never negative
    int     departureIndex;  // departure the advice is about, -1 when none
    int64_t departsInSec;    // seconds until that departure
    int64_t leaveInSec;      // seconds until the rider must leave for it
};

/// Decide what to tell the rider at @p now (Unix seconds). Pass nullptr when no
/// board has been received.
Advice advise(const Board* board, int64_t now, int64_t staleAfterSec = kDefaultStaleSec);

/// Whole minutes for display, rounded down, never negative.
int64_t displayMinutes(int64_t seconds);

/// Glance text, ASCII only, each NUL-terminated and cut to fit: the place shown
/// beside the line badge (direction, else stop, else nothing; "UNA Transit"
/// without a board) and the instruction line.
void formatGlance(const Board* board, const Advice& advice,
                  char* place, size_t placeSize, char* value, size_t valueSize);

/// Copy at most dstSize - 1 bytes, never splitting a UTF-8 character.
void copyUtf8(char* dst, size_t dstSize, const char* src, size_t srcLen);

} // namespace Transit

#endif // DEPARTURES_HPP
