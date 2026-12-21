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
    s.returnFrom = kDefaultReturnFrom;
    s.swapLegs = false;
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
        // The file's text colour was chosen for the network's badge colour.
        board.hasLineTextColor = false;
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

bool parseClock(const char* text, int32_t& minutes)
{
    if (text == nullptr || std::strlen(text) != 5 || text[2] != ':') {
        return false;
    }
    for (int i = 0; i < 5; ++i) {
        if (i != 2 && (text[i] < '0' || text[i] > '9')) {
            return false;
        }
    }
    const int32_t h = (text[0] - '0') * 10 + (text[1] - '0');
    const int32_t m = (text[3] - '0') * 10 + (text[4] - '0');
    if (h > 23 || m > 59) {
        return false;
    }
    minutes = h * 60 + m;
    return true;
}

Leg legAt(const Settings& settings, int64_t now, int32_t utcOffset)
{
    int64_t local = (now + utcOffset) % 86400;
    if (local < 0) {
        local += 86400;
    }
    const bool afternoon = local / 60 >= settings.returnFrom;
    return afternoon != settings.swapLegs ? Leg::Return : Leg::Outbound;
}

LegChoice chooseLeg(Leg wanted, LegFile outbound, LegFile back)
{
    const LegFile wantedFile = wanted == Leg::Return ? back : outbound;
    const LegFile otherFile = wanted == Leg::Return ? outbound : back;
    const Leg other = wanted == Leg::Return ? Leg::Outbound : Leg::Return;

    if (wantedFile == LegFile::Usable) {
        return {true, wanted, false};
    }
    if (wantedFile == LegFile::Broken) {
        return {false, wanted, true};
    }
    // No file for this time of day: the other one, if any, is shown all day.
    if (otherFile == LegFile::Usable) {
        return {true, other, false};
    }
    return {false, other, otherFile == LegFile::Broken};
}

int64_t timetableLeadSec(const Settings& settings)
{
    return static_cast<int64_t>(settings.walkMinutes + settings.bufferMinutes) * 60;
}

int64_t staleAfterSec(const Settings& settings)
{
    return static_cast<int64_t>(settings.staleMinutes) * 60;
}

} // namespace Transit
