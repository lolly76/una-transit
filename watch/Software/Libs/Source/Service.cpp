#include "Service.hpp"

#include <cstdio>
#include <cstring>
#include <ctime>

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"

#include "SDK/AppConfig/AppConfig.hpp"

#include "AppConfigFields.hpp"
#include "AsciiFold.hpp"
#include "ModeIcons.h"

namespace
{

uint8_t colorFor(Transit::Action action)
{
    switch (action) {
        case Transit::Action::LeaveNow: return GlanceColor_t::GLANCE_COLOR_GREEN;
        case Transit::Action::Wait:     return GlanceColor_t::GLANCE_COLOR_WHITE;
        case Transit::Action::TooLate:  return GlanceColor_t::GLANCE_COLOR_YELLOW_DARK;
        case Transit::Action::Stale:    return GlanceColor_t::GLANCE_COLOR_BROWN;
        case Transit::Action::Expired:  return GlanceColor_t::GLANCE_COLOR_BROWN;
        default:                        return GlanceColor_t::GLANCE_COLOR_GRAY;
    }
}

const uint8_t* iconFor(Transit::Mode mode)
{
    switch (mode) {
        case Transit::Mode::Tram:  return MODE_TRAM_ABGR2222;
        case Transit::Mode::Metro: return MODE_METRO_ABGR2222;
        case Transit::Mode::Train: return MODE_TRAIN_ABGR2222;
        case Transit::Mode::Ferry: return MODE_FERRY_ABGR2222;
        default:                   return MODE_BUS_ABGR2222;
    }
}

// All icons share one size, so the title layout does not depend on the mode.
static_assert(MODE_BUS_WIDTH == MODE_TRAM_WIDTH && MODE_BUS_WIDTH == MODE_METRO_WIDTH &&
              MODE_BUS_WIDTH == MODE_TRAIN_WIDTH && MODE_BUS_WIDTH == MODE_FERRY_WIDTH &&
              MODE_BUS_HEIGHT == MODE_TRAM_HEIGHT && MODE_BUS_HEIGHT == MODE_METRO_HEIGHT &&
              MODE_BUS_HEIGHT == MODE_TRAIN_HEIGHT && MODE_BUS_HEIGHT == MODE_FERRY_HEIGHT,
              "mode icons must have the same size");

// The timetable stays in memory while the glance is open; the next departures
// are worked out from it every few seconds.
char sTimetable[Transit::kMaxTimetableSize];

const char* legFile(Transit::Leg leg)
{
    return leg == Transit::Leg::Return ? Transit::kReturnTimetableFile : Transit::kTimetableFile;
}

size_t legIndex(Transit::Leg leg)
{
    return leg == Transit::Leg::Return ? 1 : 0;
}

bool fileExists(const SDK::Kernel& kernel, const char* name)
{
    auto file = kernel.fs.file(name);
    return file && file->exist();
}

// Size of a file, 0 when it is missing or cannot be opened.
size_t fileSize(const SDK::Kernel& kernel, const char* name)
{
    auto file = kernel.fs.file(name);
    if (!file || !file->exist() || !file->open()) {
        return 0;
    }
    const size_t size = file->size();
    file->close();
    return size;
}

// Read a whole file into @p buffer. False if it is missing, too large or unreadable.
bool readFile(const SDK::Kernel& kernel, const char* name, char* buffer, size_t capacity, size_t& size)
{
    auto file = kernel.fs.file(name);
    if (!file || !file->exist() || !file->open()) {
        return false;
    }
    size = file->size();
    size_t read = 0;
    const bool ok = size <= capacity && file->read(buffer, size, read) && read == size;
    file->close();
    if (!ok) {
        LOG_WARNING("Cannot read %s (%u bytes)\n", name, static_cast<unsigned>(size));
    }
    return ok;
}

} // namespace

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mGlanceUI()
    , mIcon()
    , mBadge()
    , mBadgeText()
    , mPlace()
    , mValue()
    , mSeparator(nullptr, 0)  // ControlLine has no default constructor; bound in createGuiControls()
    , mAltBadge()
    , mAltBadgeText()
    , mAltText()
    , mWidth(240)
    , mSettings(Transit::defaultSettings())
    , mBoard{}
    , mHasBoard(false)
    , mBoardFromTimetable(false)
    , mLiveBoard{}
    , mHasLiveBoard(false)
    , mTimetableSize(0)
    , mTimetableLeg(Transit::Leg::Outbound)
    , mLegFile{Transit::LegFile::Missing, Transit::LegFile::Missing}
    , mBrokenSize{0, 0}
    , mTimetableBoard{}
    , mTimetableGoodFrom(0)
    , mTimetableGoodUntil(0)
    , mTimetableOffset(0)
    , mTimetableWanted(Transit::Leg::Outbound)
    , mLiveSize(SIZE_MAX)
    , mLiveParsed(false)
    , mTimetableUnreadable(false)
    , mTimetableDaysLeft(0)
    , mTicks(0)
    , mBadgePixels{}
    , mBadgeBuffer(0)
    , mAltBadgePixels{}
    , mAltBadgeBuffer(0)
    , mShownIcon(nullptr)
    , mShownLine{}
    , mShownPlace{}
    , mShownBadgeColor(0xFF)
    , mShownBadgeText(0xFF)
    , mShownValue{}
    , mShownColor(0xFF)
    , mShownAltLine{}
    , mShownAltColor(0xFF)
    , mShownAltText{"-"}
{
}

void Service::run()
{
    LOG_INFO("Started\n");

    while (true) {
        SDK::MessageBase* msg;
        if (!mKernel.comm.getMessage(msg)) {
            continue;
        }

        switch (msg->getType()) {
            case SDK::MessageType::EVENT_GLANCE_START:
                if (configGui()) {
                    createGuiControls();
                    loadSettings();
                    loadTimetable();
                    reloadBoard();
                    refresh();
                } else {
                    mKernel.comm.releaseMessage(msg);
                    mKernel.sys.exit(0);  // no return
                }
                break;

            case SDK::MessageType::COMMAND_APP_STOP:
            case SDK::MessageType::EVENT_GLANCE_STOP:
                LOG_INFO("Stopped\n");
                mKernel.comm.releaseMessage(msg);
                return;

            case SDK::MessageType::EVENT_GLANCE_TICK:
                onGlanceTick();
                break;

            default:
                break;
        }

        mKernel.comm.releaseMessage(msg);
    }
}

bool Service::configGui()
{
    if (auto gc = SDK::make_msg<SDK::Message::RequestGlanceConfig>(mKernel)) {
        if (gc.send(100) && gc.ok() && gc->maxControls >= kControlsUsed) {
            mGlanceUI.setWidth(gc->width);
            mGlanceUI.setHeight(gc->height);
            mWidth = static_cast<int16_t>(gc->width);
            return true;
        }
    }
    return false;
}

void Service::createGuiControls()
{
    mIcon = mGlanceUI.createImage();
    mIcon.init({0, static_cast<uint16_t>(kTitleY)}, {MODE_BUS_WIDTH, MODE_BUS_HEIGHT}, MODE_BUS_ABGR2222);

    mBadge = mGlanceUI.createImage();
    mBadge.init({0, static_cast<uint16_t>(kTitleY)}, {Transit::kBadgeMinWidth, Transit::kBadgeHeight},
                mBadgePixels[0]);
    mBadge.hide();

    mBadgeText = mGlanceUI.createText();
    mBadgeText.pos({0, static_cast<uint16_t>(kTitleY + kTextDy)}, {Transit::kBadgeMinWidth, kTextH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_18)
        .color(Transit::kColorWhite)
        .setText("")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);
    mBadgeText.hide();

    mPlace = mGlanceUI.createText();
    mPlace.pos({0, static_cast<uint16_t>(kTitleY + kTextDy)}, {1, kTextH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_18)
        .color(GlanceColor_t::GLANCE_COLOR_WHITE)
        .setText("")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_LEFT);

    const uint16_t w = static_cast<uint16_t>(mWidth - 2 * kMarginX);
    mValue = mGlanceUI.createText();
    mValue.pos({kMarginX, kValueY}, {w, kValueH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_25)
        .color(GlanceColor_t::GLANCE_COLOR_GRAY)
        .setText("---")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);

    mSeparator = mGlanceUI.createLine();
    mSeparator.init({0, static_cast<uint16_t>(kSplitBadgeY)},
                    {0, static_cast<uint16_t>(kSplitBadgeY + Transit::kSmallBadgeHeight)},
                    GlanceColor_t::GLANCE_COLOR_GRAY_DARK);
    mSeparator.hide();

    mAltBadge = mGlanceUI.createImage();
    mAltBadge.init({0, static_cast<uint16_t>(kSplitBadgeY)},
                   {Transit::kSmallBadgeHeight, Transit::kSmallBadgeHeight}, mAltBadgePixels[0]);
    mAltBadge.hide();

    mAltBadgeText = mGlanceUI.createText();
    mAltBadgeText.pos({0, static_cast<uint16_t>(kSplitBadgeY - 2)}, {1, kTextH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_18)
        .color(Transit::kColorWhite)
        .setText("")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);
    mAltBadgeText.hide();

    mAltText = mGlanceUI.createText();
    mAltText.pos({0, static_cast<uint16_t>(kSplitTextY + 1)}, {1, kTextH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_18)
        .color(GlanceColor_t::GLANCE_COLOR_GRAY)
        .setText("")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_LEFT);
    mAltText.hide();
}

void Service::onGlanceTick()
{
    if (++mTicks % kReloadEveryTicks == 0) {
        reloadBoard();
    }
    refresh();
    sendUpdate();
}

void Service::loadSettings()
{
    // Read when the glance opens, on the service thread (not in the
    // constructor: the simulator's logger does not exist yet). A change made in
    // the UNA app applies the next time the glance opens.
    SDK::AppConfig config(mKernel, Transit::kSettingsFile, Transit::kConfigFields,
                          Transit::kConfigFieldCount);
    Transit::Settings s = Transit::defaultSettings();
    s.hasWalk = config.has(Transit::kWalkMinutesId);
    s.walkMinutes = config.getInt(Transit::kWalkMinutesId);
    s.hasBuffer = config.has(Transit::kBufferMinutesId);
    s.bufferMinutes = config.getInt(Transit::kBufferMinutesId);
    s.staleMinutes = config.getInt(Transit::kStaleMinutesId);
    config.getString(Transit::kLineColorId, s.lineColor, sizeof(s.lineColor));
    s.showNext = config.getBool(Transit::kShowNextId);
    char clock[Transit::kClockTextSize] = "";
    config.getString(Transit::kReturnFromId, clock, sizeof(clock));
    if (!Transit::parseClock(clock, s.returnFrom)) {
        s.returnFrom = Transit::kDefaultReturnFrom;
    }
    s.swapLegs = config.getBool(Transit::kSwapLegsId);
    mSettings = s;
    LOG_INFO("Settings %s: walk %d, margin %d, old after %d min, way back from %02d:%02d%s\n",
             config.isLoaded() ? "loaded" : "default",
             static_cast<int>(mSettings.walkMinutes), static_cast<int>(mSettings.bufferMinutes),
             static_cast<int>(mSettings.staleMinutes), static_cast<int>(mSettings.returnFrom / 60),
             static_cast<int>(mSettings.returnFrom % 60), mSettings.swapLegs ? ", swapped" : "");
}

void Service::loadTimetable()
{
    mLegFile[0] = fileExists(mKernel, Transit::kTimetableFile) ? Transit::LegFile::Usable
                                                               : Transit::LegFile::Missing;
    mLegFile[1] = fileExists(mKernel, Transit::kReturnTimetableFile) ? Transit::LegFile::Usable
                                                                     : Transit::LegFile::Missing;
    mTimetableSize = 0;
    // The glance has just opened: the files and the settings may be new.
    mTimetableGoodUntil = 0;
    mLiveSize = SIZE_MAX;
}

bool Service::loadLeg(Transit::Leg leg)
{
    size_t size = 0;
    if (readFile(mKernel, legFile(leg), sTimetable, sizeof(sTimetable), size) && size > 0) {
        mTimetableSize = size;
        mTimetableLeg = leg;
        LOG_INFO("Timetable: %u bytes from %s\n", static_cast<unsigned>(size), legFile(leg));
        return true;
    }
    mBrokenSize[legIndex(leg)] = size;
    mLegFile[legIndex(leg)] = Transit::LegFile::Broken;
    mTimetableSize = 0;
    return false;
}

void Service::markBroken(Transit::Leg leg)
{
    // Not parsed again every few seconds; recheckBrokenLegs() notices a new copy.
    mBrokenSize[legIndex(leg)] = mTimetableSize;
    mLegFile[legIndex(leg)] = Transit::LegFile::Broken;
    mTimetableSize = 0;
}

bool Service::recheckBrokenLegs()
{
    const Transit::LegFile before[2] = {mLegFile[0], mLegFile[1]};
    for (Transit::Leg leg : {Transit::Leg::Outbound, Transit::Leg::Return}) {
        const size_t i = legIndex(leg);
        const bool exists = fileExists(mKernel, legFile(leg));
        if (mLegFile[i] == Transit::LegFile::Missing) {
            if (exists) {
                mLegFile[i] = Transit::LegFile::Usable;  // copied while the glance is open
            }
        } else if (mLegFile[i] == Transit::LegFile::Broken) {
            // A new copy usually has another size; one of the same size is found
            // by reading the file again now and then.
            const bool retry = (mTicks / kReloadEveryTicks) % kRetryBrokenEvery == 0;
            if (!exists) {
                mLegFile[i] = Transit::LegFile::Missing;
            } else if (retry || fileSize(mKernel, legFile(leg)) != mBrokenSize[i]) {
                mLegFile[i] = Transit::LegFile::Usable;
            }
        }
    }
    return mLegFile[0] != before[0] || mLegFile[1] != before[1];
}

Service::TimetableState Service::timetableBoardAt(int64_t now, Transit::Board& board,
                                                  Transit::TimetableInfo& info)
{
    using Transit::Leg;
    using Transit::LegFile;
    // Any readable file gives the local time, which decides the leg to show.
    // At most: a first file, a switch to the other, and a broken one on the way.
    for (int attempt = 0; attempt < 4; ++attempt) {
        if (mTimetableSize == 0) {
            const Leg first = mLegFile[legIndex(mTimetableLeg)] == LegFile::Usable ? mTimetableLeg
                              : (mTimetableLeg == Leg::Outbound ? Leg::Return : Leg::Outbound);
            if (mLegFile[legIndex(first)] != LegFile::Usable) {
                break;  // nothing left to read
            }
            if (!loadLeg(first)) {
                continue;
            }
        }
        board = Transit::Board{};
        const Transit::TimetableResult result =
            Transit::timetableBoard(sTimetable, mTimetableSize, now, board, &info,
                                    Transit::timetableLeadSec(mSettings));
        if (result != Transit::TimetableResult::Ok) {
            LOG_WARNING("Ignoring %s: error %d\n", legFile(mTimetableLeg), static_cast<int>(result));
            markBroken(mTimetableLeg);
            continue;
        }
        const Transit::LegChoice choice =
            Transit::chooseLeg(Transit::legAt(mSettings, now, info.utcOffset), mLegFile[0], mLegFile[1]);
        if (!choice.show) {
            break;
        }
        if (choice.leg == mTimetableLeg) {
            return TimetableState::Shown;
        }
        loadLeg(choice.leg);  // a failure marks it broken; the next turn decides again
    }
    const bool broken = mLegFile[0] == LegFile::Broken || mLegFile[1] == LegFile::Broken;
    return broken ? TimetableState::Unreadable : TimetableState::None;
}

bool Service::readLiveBoard()
{
    static char buffer[Transit::kMaxFileSize];
    static char parsed[Transit::kMaxFileSize];  // the bytes last parsed
    size_t size = 0;
    if (!readFile(mKernel, Transit::kFileName, buffer, sizeof(buffer), size)) {
        mLiveSize = SIZE_MAX;
        return false;
    }
    // The same bytes give the same board: parse only a file that changed.
    if (size == mLiveSize && std::memcmp(buffer, parsed, size) == 0) {
        return mLiveParsed;
    }
    std::memcpy(parsed, buffer, size);
    mLiveSize = size;
    mLiveParsed = false;
    // A failed parse (e.g. a transfer in progress) keeps the last good board.
    Transit::Board board{};
    const Transit::ParseResult result = Transit::parseBoard(buffer, size, board);
    if (result != Transit::ParseResult::Ok) {
        LOG_WARNING("Ignoring %s: error %d\n", Transit::kFileName, static_cast<int>(result));
        return false;
    }
    Transit::applySettings(mSettings, board);
    mLiveBoard = board;
    mHasLiveBoard = true;
    mLiveParsed = true;
    return true;
}

void Service::reloadBoard()
{
    readLiveBoard();
    if (recheckBrokenLegs()) {
        mTimetableGoodUntil = 0;
    }

    // Fresh real-time data first, then the timetable, then old real-time data.
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    const bool liveFresh = mHasLiveBoard &&
                           Transit::isFresh(mLiveBoard.generatedAt, now, Transit::staleAfterSec(mSettings));
    mTimetableUnreadable = false;
    if (!liveFresh) {
        // The board kept from the last time still holds until its first
        // departure passes, the day or the leg changes, or a file does. The
        // clock set back, or forward past that moment, also ends it.
        const bool kept = mTimetableGoodUntil != 0 && now >= mTimetableGoodFrom && now < mTimetableGoodUntil &&
                          Transit::legAt(mSettings, now, mTimetableOffset) == mTimetableWanted;
        if (!kept) {
            mTimetableGoodUntil = 0;
            Transit::Board board{};
            Transit::TimetableInfo info{};
            const TimetableState state = timetableBoardAt(now, board, info);
            if (state == TimetableState::Shown) {
                Transit::applySettings(mSettings, board, true);
                mTimetableBoard = board;
                // No renewal notice for a timetable that has not started yet.
                mTimetableDaysLeft = info.started ? info.daysLeft : INT32_MAX;
                mTimetableOffset = info.utcOffset;
                mTimetableWanted = Transit::legAt(mSettings, now, info.utcOffset);
                mTimetableGoodFrom = now;
                int64_t until = Transit::timetableGoodUntil(board, info, now, Transit::timetableLeadSec(mSettings));
                if (until > now + kTimetableKeepMaxSec) {
                    until = now + kTimetableKeepMaxSec;
                }
                mTimetableGoodUntil = until;
                LOG_INFO("Departures worked out, kept for %d s\n", static_cast<int>(until - now));
            } else {
                // Nothing was parsed, or a file was just marked broken: cheap to ask again.
                mTimetableUnreadable = state == TimetableState::Unreadable;
            }
        }
        if (mTimetableGoodUntil != 0) {
            mBoard = mTimetableBoard;
            mHasBoard = true;
            mBoardFromTimetable = true;
            return;
        }
    }
    if (mHasLiveBoard) {
        mBoard = mLiveBoard;
        mHasBoard = true;
        mBoardFromTimetable = false;
    } else {
        mHasBoard = false;  // never keep the board of a timetable that is no longer shown
    }
}

void Service::refresh()
{
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    const Transit::Board* board = mHasBoard ? &mBoard : nullptr;
    const Transit::Advice advice = Transit::advise(board, now, Transit::staleAfterSec(mSettings));

    char place[GLANCE_TEXT_SIZE];
    char value[GLANCE_TEXT_SIZE];
    Transit::formatGlance(board, advice, place, sizeof(place), value, sizeof(value));
    // A timetable that is on the watch but cannot be used is not the same as none.
    const bool unreadable = board == nullptr && mTimetableUnreadable;
    if (unreadable) {
        std::snprintf(value, sizeof(value), "Timetable error");
    }

    // A timetable about to run out: the notice alternates with the direction,
    // which stays the only sign of the way the glance is showing.
    char notice[GLANCE_TEXT_SIZE];
    if (board != nullptr && mBoardFromTimetable && !board->expired &&
        Transit::renewalNotice(mTimetableDaysLeft, notice, sizeof(notice)) && Transit::renewalTurn(mTicks)) {
        std::snprintf(place, sizeof(place), "%s", notice);
    }

    // The badge shows the advised departure's line, which may be a variant.
    char line[Transit::kLineSize] = "";
    uint8_t badgeColor = Transit::kDefaultLineColor;
    if (board != nullptr) {
        const char* code = Transit::lineOf(*board, advice.departureIndex);
        Transit::foldToAscii(code, std::strlen(code), line, sizeof(line));
        Transit::fitBadgeCode(line, sizeof(line), false);
        badgeColor = Transit::lineColorOf(*board, advice.departureIndex, Transit::kDefaultLineColor);
    }
    const uint8_t badgeText = (board != nullptr && board->hasLineTextColor &&
                               std::strcmp(Transit::lineOf(*board, advice.departureIndex), board->line) == 0)
                                  ? board->lineTextColor
                                  : Transit::contrastingText(badgeColor);
    showTitle(line, place, badgeColor, badgeText);

    // A new buffer pointer makes the kernel redraw the icon.
    const uint8_t* icon = iconFor(board != nullptr ? board->mode : Transit::Mode::Bus);
    if (icon != mShownIcon) {
        mIcon.setImage(icon);
        mShownIcon = icon;
    }

    // The departure after the advised one, with its badge when it is another
    // line or a variant.
    char altText[GLANCE_TEXT_SIZE];
    Transit::formatAlternative(advice, altText, sizeof(altText), board);
    if (!mSettings.showNext) {
        altText[0] = '\0';
    }
    char altLine[Transit::kLineSize] = "";
    uint8_t altColor = Transit::kDefaultLineColor;
    if (board != nullptr && advice.alternativeIndex >= 0) {
        const char* code = Transit::lineOf(*board, advice.alternativeIndex);
        if (std::strcmp(code, Transit::lineOf(*board, advice.departureIndex)) != 0) {
            Transit::foldToAscii(code, std::strlen(code), altLine, sizeof(altLine));
            Transit::fitBadgeCode(altLine, sizeof(altLine), true);
            altColor = Transit::lineColorOf(*board, advice.alternativeIndex, Transit::kDefaultLineColor);
        }
    }
    showAdvice(value, unreadable ? colorFor(Transit::Action::Expired) : colorFor(advice.action),
               altLine, altColor, altText);
}

void Service::showAdvice(const char* value, uint8_t color, const char* altLine, uint8_t altColor,
                         const char* altText)
{
    // setText(), color() and pos() invalidate the form, so only touch what changed.
    if (std::strcmp(mShownValue, value) == 0 && mShownColor == color &&
        std::strcmp(mShownAltLine, altLine) == 0 && mShownAltColor == altColor &&
        std::strcmp(mShownAltText, altText) == 0) {
        return;
    }
    std::strcpy(mShownValue, value);
    mShownColor = color;
    std::strcpy(mShownAltLine, altLine);
    mShownAltColor = altColor;
    std::strcpy(mShownAltText, altText);

    const uint16_t row = static_cast<uint16_t>(mWidth - 2 * kMarginX);
    char alt[GLANCE_TEXT_SIZE];
    std::strcpy(alt, altText);
    const Transit::AdviceLayout layout = Transit::layoutAdvice(value, altLine, alt, row);

    mValue.setText(value).color(color);
    if (!layout.split) {
        mValue.pos({kMarginX, kValueY}, {row, kValueH})
            .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_25)
            .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);
        mSeparator.hide();
        mSeparator.invalidate();
        mAltBadge.hide();
        mAltBadge.invalidate();
        mAltBadgeText.hide();
        mAltBadgeText.invalidate();
        mAltText.hide();
        mAltText.invalidate();
        LOG_INFO("Advice: %s\n", value);
        return;
    }

    const bool big = layout.mainFont == Transit::TextFont::SemiBold20;
    // A few pixels of slack: the simulator draws a slightly wider font.
    mValue.pos({static_cast<uint16_t>(kMarginX + layout.mainX), static_cast<uint16_t>(big ? kSplitTextY : kSplitTextY + 1)},
               {static_cast<uint16_t>(layout.mainWidth + 4), kTextH})
        .font(big ? GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_20 : GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_18)
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_LEFT);

    const uint16_t sepX = static_cast<uint16_t>(kMarginX + layout.separatorX);
    mSeparator.pos({sepX, static_cast<uint16_t>(kSplitBadgeY)})
        .to({sepX, static_cast<uint16_t>(kSplitBadgeY + Transit::kSmallBadgeHeight)});
    mSeparator.show();

    if (layout.altBadgeWidth > 0) {
        mAltBadgeBuffer ^= 1;
        uint8_t* pixels = mAltBadgePixels[mAltBadgeBuffer];
        Transit::renderBadge(altColor, layout.altBadgeWidth, pixels, Transit::kSmallBadgeHeight,
                             Transit::kSmallBadgeRadius);
        const uint16_t x = static_cast<uint16_t>(kMarginX + layout.altBadgeX);
        mAltBadge.init({x, static_cast<uint16_t>(kSplitBadgeY)}, {layout.altBadgeWidth, Transit::kSmallBadgeHeight},
                       pixels);
        mAltBadge.show();
        mAltBadgeText.pos({x, static_cast<uint16_t>(kSplitBadgeY - 2)}, {layout.altBadgeWidth, kTextH})
            .color(Transit::contrastingText(altColor))
            .setText(altLine);
        mAltBadgeText.show();
    } else {
        mAltBadge.hide();
        mAltBadge.invalidate();
        mAltBadgeText.hide();
        mAltBadgeText.invalidate();
    }

    mAltText.pos({static_cast<uint16_t>(kMarginX + layout.altTextX), static_cast<uint16_t>(kSplitTextY + 1)},
                 {static_cast<uint16_t>(layout.altTextWidth + 4), kTextH})
        .setText(alt);
    mAltText.show();
    LOG_INFO("Advice: %s | %s%s%s\n", value, altLine, altLine[0] != '\0' ? " " : "", alt);
}

void Service::showTitle(const char* line, const char* place, uint8_t badgeColor, uint8_t badgeText)
{
    if (std::strcmp(mShownLine, line) == 0 && std::strcmp(mShownPlace, place) == 0 &&
        mShownBadgeColor == badgeColor && mShownBadgeText == badgeText) {
        return;
    }
    std::strcpy(mShownLine, line);
    std::strcpy(mShownPlace, place);
    mShownBadgeColor = badgeColor;
    mShownBadgeText = badgeText;

    char text[GLANCE_TEXT_SIZE];
    std::strcpy(text, place);
    const uint16_t row = static_cast<uint16_t>(mWidth - 2 * kMarginX);
    const Transit::TitleLayout layout = Transit::layoutTitle(line, text, sizeof(text), MODE_BUS_WIDTH, row);
    const uint16_t textY = static_cast<uint16_t>(kTitleY + kTextDy);

    mIcon.pos({static_cast<uint16_t>(kMarginX + layout.iconX), static_cast<uint16_t>(kTitleY)});

    if (layout.badgeWidth > 0) {
        mBadgeBuffer ^= 1;
        uint8_t* pixels = mBadgePixels[mBadgeBuffer];
        Transit::renderBadge(badgeColor, layout.badgeWidth, pixels);
        const uint16_t x = static_cast<uint16_t>(kMarginX + layout.badgeX);
        mBadge.init({x, static_cast<uint16_t>(kTitleY)}, {layout.badgeWidth, Transit::kBadgeHeight}, pixels);
        mBadge.show();
        mBadgeText.pos({x, textY}, {layout.badgeWidth, kTextH}).color(badgeText).setText(line);
        mBadgeText.show();
    } else {
        mBadge.hide();
        mBadge.invalidate();
        mBadgeText.hide();
        mBadgeText.invalidate();
    }

    const uint16_t textW = layout.textWidth > 0 ? layout.textWidth : 1;
    // A few pixels of slack: the simulator draws a slightly wider font.
    mPlace.pos({static_cast<uint16_t>(kMarginX + layout.textX), textY}, {static_cast<uint16_t>(textW + 4), kTextH})
        .setText(text);
    // The simulator tests read these two log lines to check what is on screen.
    LOG_INFO("Title: %s%s%s\n", line, line[0] != '\0' ? " " : "", text);
}

void Service::sendUpdate()
{
    if (!mGlanceUI.isInvalid()) {
        return;
    }
    // The form stays invalid until the kernel has taken the update, so a failed
    // send is tried again on the next tick instead of leaving an old instruction.
    bool sent = false;
    if (auto upd = SDK::make_msg<SDK::Message::RequestGlanceUpdate>(mKernel)) {
        upd->name           = APP_NAME;
        upd->controls       = mGlanceUI.data();
        upd->controlsNumber = static_cast<uint32_t>(mGlanceUI.size());
        sent = upd.send(100);
    }
    if (sent) {
        mGlanceUI.setValid();
    } else {
        LOG_WARNING("Glance update not sent; trying again on the next tick\n");
    }
}
