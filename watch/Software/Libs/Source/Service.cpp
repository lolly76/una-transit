#include "Service.hpp"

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
    mSettings = s;
    LOG_INFO("Settings %s: walk %d, margin %d, old after %d min\n",
             config.isLoaded() ? "loaded" : "default",
             static_cast<int>(mSettings.walkMinutes), static_cast<int>(mSettings.bufferMinutes),
             static_cast<int>(mSettings.staleMinutes));
}

void Service::reloadBoard()
{
    auto file = mKernel.fs.file(Transit::kFileName);
    if (!file || !file->exist() || !file->open()) {
        return;
    }

    static char buffer[Transit::kMaxFileSize];
    size_t read = 0;
    const size_t size = file->size();
    const bool ok = size <= sizeof(buffer) && file->read(buffer, size, read) && read == size;
    file->close();
    if (!ok) {
        LOG_WARNING("Cannot read %s (%u bytes)\n", Transit::kFileName, static_cast<unsigned>(size));
        return;
    }

    // A failed parse (e.g. a transfer in progress) keeps the last good board.
    Transit::Board board{};
    const Transit::ParseResult result = Transit::parseBoard(buffer, read, board);
    if (result != Transit::ParseResult::Ok) {
        LOG_WARNING("Ignoring %s: error %d\n", Transit::kFileName, static_cast<int>(result));
        return;
    }
    Transit::applySettings(mSettings, board);
    mBoard = board;
    mHasBoard = true;
}

void Service::refresh()
{
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    const Transit::Board* board = mHasBoard ? &mBoard : nullptr;
    const Transit::Advice advice = Transit::advise(board, now, Transit::staleAfterSec(mSettings));

    char place[GLANCE_TEXT_SIZE];
    char value[GLANCE_TEXT_SIZE];
    Transit::formatGlance(board, advice, place, sizeof(place), value, sizeof(value));

    // The badge shows the advised departure's line, which may be a variant.
    char line[Transit::kLineSize] = "";
    uint8_t badgeColor = Transit::kDefaultLineColor;
    if (board != nullptr) {
        const char* code = Transit::lineOf(*board, advice.departureIndex);
        Transit::foldToAscii(code, std::strlen(code), line, sizeof(line));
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
    Transit::formatAlternative(advice, altText, sizeof(altText));
    if (!mSettings.showNext) {
        altText[0] = '\0';
    }
    char altLine[Transit::kLineSize] = "";
    uint8_t altColor = Transit::kDefaultLineColor;
    if (board != nullptr && advice.alternativeIndex >= 0) {
        const char* code = Transit::lineOf(*board, advice.alternativeIndex);
        if (std::strcmp(code, Transit::lineOf(*board, advice.departureIndex)) != 0) {
            Transit::foldToAscii(code, std::strlen(code), altLine, sizeof(altLine));
            altColor = Transit::lineColorOf(*board, advice.alternativeIndex, Transit::kDefaultLineColor);
        }
    }
    showAdvice(value, colorFor(advice.action), altLine, altColor, altText);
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
}

void Service::sendUpdate()
{
    if (!mGlanceUI.isInvalid()) {
        return;
    }
    if (auto upd = SDK::make_msg<SDK::Message::RequestGlanceUpdate>(mKernel)) {
        upd->name           = APP_NAME;
        upd->controls       = mGlanceUI.data();
        upd->controlsNumber = static_cast<uint32_t>(mGlanceUI.size());
        upd.send(100);
    }
    mGlanceUI.setValid();
}
