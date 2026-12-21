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

constexpr size_t kColorTextSize = 8;  // "#RRGGBB" + NUL

struct Settings {
    bool    hasWalk;        // the rider set a walking time
    int32_t walkMinutes;
    bool    hasBuffer;      // the rider set a margin
    int32_t bufferMinutes;
    int32_t staleMinutes;
    char    lineColor[kColorTextSize];  // "" keeps the network's colour
    bool    showNext;
};

/// Settings when the rider has set nothing: the departures file decides.
Settings defaultSettings();

/// Apply the rider's settings to a board: a walking time or margin they set
/// replaces the departures file's, and their line colour replaces the
/// network's for the board's line (variants keep theirs). A timetable carries
/// no walking time, so with @p fromTimetable the settings (or their defaults)
/// always apply.
void applySettings(const Settings& settings, Board& board, bool fromTimetable = false);

/// Seconds after which data counts as old.
int64_t staleAfterSec(const Settings& settings);

} // namespace Transit

#endif // SETTINGS_HPP
