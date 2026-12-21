#include "Settings.hpp"

#include <cstring>

#include "LineBadge.hpp"

namespace Transit
{

Settings defaultSettings()
{
    Settings s{};
    s.walkMinutes = 5;
    s.bufferMinutes = 1;
    s.staleMinutes = 2;
    s.showNext = true;
    return s;
}

void applySettings(const Settings& settings, Board& board, bool fromTimetable)
{
    if (settings.hasWalk || fromTimetable) {
        board.walkSec = settings.walkMinutes * 60;
    }
    if (settings.hasBuffer || fromTimetable) {
        board.bufferSec = settings.bufferMinutes * 60;
    }

    uint8_t color = 0;
    if (parseHexColor(settings.lineColor, std::strlen(settings.lineColor), color)) {
        board.hasLineColor = true;
        board.lineColor = color;
        // Departures on the board's line follow it; a variant with a colour of
        // its own keeps it.
        for (size_t i = 0; i < board.count; ++i) {
            Departure& d = board.departures[i];
            if (d.line[0] == '\0' || std::strcmp(d.line, board.line) == 0) {
                d.hasLineColor = false;
            }
        }
    }
}

int64_t staleAfterSec(const Settings& settings)
{
    return static_cast<int64_t>(settings.staleMinutes) * 60;
}

} // namespace Transit
