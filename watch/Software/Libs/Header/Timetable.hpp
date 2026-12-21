#ifndef TIMETABLE_HPP
#define TIMETABLE_HPP

#include <cstddef>
#include <cstdint>

#include "Departures.hpp"

// Scheduled departures computed on the watch from a timetable file
// (docs/timetable-file.md), written by tools/make_timetable.py from an
// operator's GTFS feed. No phone and no network needed. No kernel dependency,
// so it is unit-tested on the PC.
namespace Transit
{

constexpr int32_t     kTimetableSchema    = 1;
constexpr size_t      kMaxTimetableSize   = 16 * 1024;
constexpr const char* kTimetableFile      = "timetable.json";         // the way out
constexpr const char* kReturnTimetableFile = "timetable-return.json";  // the way back
constexpr size_t      kMaxUtcOffsets      = 16;
constexpr size_t      kMaxTimetableLines  = 8;
constexpr int32_t     kTimetableWarnDays  = 3;   // days left when the glance asks for a new one

enum class TimetableResult {
    Ok,
    InvalidJson,
    UnsupportedSchema,
    MissingField,
    InvalidValue,
};

struct TimetableInfo {
    int64_t firstDay;   // days since 1970-01-01
    int64_t lastDay;
    int32_t daysLeft;   // after today; negative once expired
    int32_t utcOffset;  // local time at now, seconds east of UTC
    bool    started;    // today is the first day or later
};

/// Fill @p out with the next departures after @p now (Unix seconds, UTC), all
/// scheduled. Departures after midnight belong to the previous service day, as
/// in GTFS. The board holds the first departures the rider can still reach,
/// leaving at least @p leadSec (walk and margin) before each; when none can be
/// reached, the next ones after @p now. Once the last day and its departures
/// after midnight are over, out.expired is set and there are no departures.
/// @p out is only written when the result is Ok.
TimetableResult timetableBoard(const char* data, size_t len, int64_t now, Board& out,
                               TimetableInfo* info = nullptr, int64_t leadSec = 0);

/// Until when (Unix seconds, exclusive) a board that timetableBoard() gave at
/// @p now with @p leadSec stays what it would give again: until its first
/// departure can no longer be reached or has gone, and no later than the next
/// local midnight, when another day comes into view. Always after @p now.
int64_t timetableGoodUntil(const Board& board, const TimetableInfo& info, int64_t now, int64_t leadSec);

/// Text asking for a new timetable ("Update in 2d", "Update today") once
/// @p daysLeft is kTimetableWarnDays or less. False, and @p out empty, before.
bool renewalNotice(int32_t daysLeft, char* out, size_t outSize);

/// Whether the notice takes the direction's place at glance tick @p ticks
/// (10 a second): 2 s in every 6, starting with the notice. The direction
/// stays on screen most of the time, since it is the only sign of which way
/// the glance is showing.
bool renewalTurn(uint32_t ticks);

/// Days since 1970-01-01 for a date given as YYYYMMDD, or false if invalid.
bool daysFromYmd(int32_t ymd, int64_t& days);

} // namespace Transit

#endif // TIMETABLE_HPP
