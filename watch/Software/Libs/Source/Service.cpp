#include "Service.hpp"

#include <cstring>
#include <ctime>

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"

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

} // namespace

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mGlanceUI()
    , mTitle()
    , mValue()
    , mWidth(240)
    , mBoard{}
    , mHasBoard(false)
    , mTicks(0)
    , mShownTitle{}
    , mShownValue{}
    , mShownColor(0xFF)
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
        if (gc.send(100) && gc.ok() && gc->maxControls >= 2) {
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
    const uint16_t w = static_cast<uint16_t>(mWidth - 2 * kTitleX);

    mTitle = mGlanceUI.createText();
    mTitle.pos({kTitleX, kTitleY}, {w, kTitleH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_20)
        .color(GlanceColor_t::GLANCE_COLOR_TEAL)
        .setText("UNA Transit")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);

    mValue = mGlanceUI.createText();
    mValue.pos({kValueX, kValueY}, {w, kValueH})
        .font(GlanceFont_t::GLANCE_FONT_POPPINS_SEMIBOLD_25)
        .color(GlanceColor_t::GLANCE_COLOR_GRAY)
        .setText("---")
        .alignment(GlanceAlignH_t::GLANCE_ALIGN_H_CENTER);
}

void Service::onGlanceTick()
{
    if (++mTicks % kReloadEveryTicks == 0) {
        reloadBoard();
    }
    refresh();
    sendUpdate();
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
    mBoard = board;
    mHasBoard = true;
}

void Service::refresh()
{
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    const Transit::Board* board = mHasBoard ? &mBoard : nullptr;
    const Transit::Advice advice = Transit::advise(board, now);

    char title[GLANCE_TEXT_SIZE];
    char value[GLANCE_TEXT_SIZE];
    Transit::formatGlance(board, advice, title, sizeof(title), value, sizeof(value));

    // setText() and color() invalidate the form, so only touch what changed.
    if (std::strcmp(mShownTitle, title) != 0) {
        mTitle.setText(title);
        std::strcpy(mShownTitle, title);
    }
    if (std::strcmp(mShownValue, value) != 0) {
        mValue.setText(value);
        std::strcpy(mShownValue, value);
    }
    const uint8_t color = colorFor(advice.action);
    if (mShownColor != color) {
        mValue.color(color);
        mShownColor = color;
    }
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
