#ifndef DEPARTURES_HPP
#define DEPARTURES_HPP

#include <cstddef>
#include <cstdint>

namespace SDK { class JsonStreamReader; }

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
constexpr int64_t kClockFromSec        = 90 * 60;  // longer waits are not counted in minutes
constexpr size_t  kMaxFileSize         = 1024;
constexpr const char* kFileName        = "departures.json";

/// Kind of vehicle, for the icon. Unknown or missing values mean Bus.
enum class Mode : uint8_t { Bus, Tram, Metro, Train, Ferry };

struct Departure {
    int64_t at;               // Unix seconds, UTC
    bool    live;             // real-time prediction rather than a scheduled time
    char    line[kLineSize];  // a variant or another line; empty: the board's line
    bool    hasLineColor;
    uint8_t lineColor;        // glance RGB222 byte
    int32_t utcOffset;        // local time at that moment, seconds east of UTC (see Board::hasLocalTime)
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
    bool      expired;  // from a timetable whose last day has passed
    bool      hasLocalTime;  // each departure's utcOffset is known (a timetable), so clock times can be shown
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

/// Read the fields a departures file and a timetable share: line (required),
/// mode, stop, direction and colours. Returns false without a line.
bool readBoardHeader(const SDK::JsonStreamReader& json, Board& board);

enum class Action {
    NoData,     // nothing usable has been received
    Stale,      // data too old, or dated too far ahead, to tell the rider to leave
    Expired,    // the timetable has run out: copy a new one to the watch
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
    int     alternativeIndex;  // departure after that one, in case it is missed; -1 when none
    int64_t alternativeInSec;       // seconds until the alternative departs
    int64_t alternativeLeaveInSec;  // seconds until the rider must leave for it
};

/// Whether data obtained at @p generatedAt is fresh at @p now: no older than
/// @p staleAfterSec, and dated no further ahead than that. The watch's clock
/// and the phone's may differ a little; a file dated well into the future
/// says nothing about how old it is, so it counts as old.
bool isFresh(int64_t generatedAt, int64_t now, int64_t staleAfterSec);

/// Decide what to tell the rider at @p now (Unix seconds). Pass nullptr when no
/// board has been received.
Advice advise(const Board* board, int64_t now, int64_t staleAfterSec = kDefaultStaleSec);

/// Line of a departure: its own when given, else the board's.
const char* lineOf(const Board& board, int index);

/// Badge colour of a departure: its own, else the board's when it is the
/// board's line, else @p fallback.
uint8_t lineColorOf(const Board& board, int index, uint8_t fallback);

/// Whole minutes for display, rounded down, never negative.
int64_t displayMinutes(int64_t seconds);

/// Glance text, ASCII only, each NUL-terminated and cut to fit: the place shown
/// beside the line badge (direction, else stop, else nothing; "UNA Transit"
/// without a board) and the instruction line. A wait of kClockFromSec or more
/// reads "Leave at 05:54" when the board knows the local time, else "Leave in
/// 7h53" (and "7h59? old data" for old data); a departure a day or more away reads "Next Mon 06:12", or "Next 31
/// Dec 06:12" from six days on.
void formatGlance(const Board* board, const Advice& advice,
                  char* place, size_t placeSize, char* value, size_t valueSize);

/// Text for the alternative departure, e.g. "19 min", in the same terms as the
/// instruction: time to leave after "Leave in"/"Leave now", time to departure
/// after "Next in"; a clock time ("06:24") or hours ("8h23") for a long
/// wait, as in formatGlance. Never holds a space but in "N min". Empty when
/// there is none, or when it or the advised departure is a day or more away.
void formatAlternative(const Advice& advice, char* out, size_t outSize, const Board* board = nullptr);

/// Copy a JSON string's raw text (as between its quotes), decoding its escapes
/// (\" \\ \/ \uXXXX with surrogate pairs; \n and the like become a space), into
/// at most dstSize - 1 bytes of UTF-8, never splitting a character.
void copyJsonText(char* dst, size_t dstSize, const char* src, size_t srcLen);

/// Copy at most dstSize - 1 bytes, never splitting a UTF-8 character.
void copyUtf8(char* dst, size_t dstSize, const char* src, size_t srcLen);

} // namespace Transit

#endif // DEPARTURES_HPP
