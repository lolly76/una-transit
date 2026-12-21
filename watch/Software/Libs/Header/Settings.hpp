#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <cstdint>

#include "Departures.hpp"

// Rider settings, entered in the UNA phone app (app-manifest.json
// "configFields") and read on the watch with SDK::AppConfig. This part has no
// kernel dependency, so it is unit-tested on the PC.
namespace Transit
{

constexpr const char* kSettingsFile = "app_config.json";

// Field ids. Never rename one: the UNA app stores the rider's value under it.
constexpr const char* kWalkMinutesId   = "walkMinutes";
constexpr const char* kBufferMinutesId = "bufferMinutes";
constexpr const char* kStaleMinutesId  = "staleMinutes";
constexpr const char* kLineColorId     = "lineColor";
constexpr const char* kShowNextId      = "showNext";
constexpr const char* kReturnFromId    = "returnFrom";
constexpr const char* kSwapLegsId      = "swapLegs";

constexpr size_t kColorTextSize = 8;  // "#RRGGBB" + NUL
constexpr size_t kClockTextSize = 6;  // "HH:MM" + NUL
constexpr int32_t kDefaultReturnFrom = 12 * 60;  // minutes after midnight

// Which timetable the glance follows: the way out (timetable.json) or the
// way back (timetable-return.json).
enum class Leg : uint8_t { Outbound, Return };

struct Settings {
    bool    hasWalk;        // the rider set a walking time
    int32_t walkMinutes;
    bool    hasBuffer;      // the rider set a margin
    int32_t bufferMinutes;
    int32_t staleMinutes;
    char    lineColor[kColorTextSize];  // "" keeps the network's colour
    bool    showNext;
    int32_t returnFrom;     // local time, minutes after midnight, when the way back starts
    bool    swapLegs;       // way back in the morning, way out in the afternoon
};

/// Settings when the rider has set nothing: the departures file decides.
Settings defaultSettings();

/// Apply the rider's settings to a board: a walking time or margin they set
/// replaces the departures file's, and their line colour replaces the
/// network's for the board's line (variants keep theirs). A timetable carries
/// no walking time, so with @p fromTimetable the settings (or their defaults)
/// always apply.
void applySettings(const Settings& settings, Board& board, bool fromTimetable = false);

/// Minutes after midnight for "HH:MM" (24-hour clock), or false if invalid.
bool parseClock(const char* text, int32_t& minutes);

/// The leg to show at @p now (Unix seconds) where the local time is
/// @p utcOffset seconds east of UTC: the way out from midnight, the way back
/// from settings.returnFrom, or the other way round with settings.swapLegs.
Leg legAt(const Settings& settings, int64_t now, int32_t utcOffset);

/// What is known of a leg's timetable file.
enum class LegFile : uint8_t {
    Missing,  // not on the watch: the rider uses a single timetable
    Usable,   // present, and readable as far as is known
    Broken,   // present but unreadable, too large or not a timetable
};

struct LegChoice {
    bool show;        // show the timetable of @c leg
    Leg  leg;
    bool unreadable;  // the timetable to show is on the watch but cannot be used
};

/// Which timetable to show when @p wanted is the leg for the time of day.
/// With a single file on the watch, it is shown all day. A broken file is
/// never replaced by the other direction: the rider would be told to leave
/// for the opposite trip.
LegChoice chooseLeg(Leg wanted, LegFile outbound, LegFile back);

/// Walk and margin, in seconds, as applySettings() sets them on a timetable board.
int64_t timetableLeadSec(const Settings& settings);

/// Seconds after which data counts as old.
int64_t staleAfterSec(const Settings& settings);

} // namespace Transit

#endif // SETTINGS_HPP
