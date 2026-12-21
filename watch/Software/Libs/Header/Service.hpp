#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <cstdint>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Glance/GlanceControl.hpp"

#include "Departures.hpp"

// Glance service: reads the departures file the companion app writes and shows
// when to leave for the next reachable departure.
class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    virtual ~Service() = default;

    void run();

private:
    bool configGui();
    void createGuiControls();
    void onGlanceTick();
    void reloadBoard();
    void refresh();
    void sendUpdate();

    static constexpr int16_t kTitleX = 10;
    static constexpr int16_t kTitleY = 0;
    static constexpr uint16_t kTitleH = 28;
    static constexpr int16_t kValueX = 10;
    static constexpr int16_t kValueY = 26;
    static constexpr uint16_t kValueH = 34;

    // Glance ticks arrive at 10 Hz; re-read the file every 5 s.
    static constexpr uint32_t kReloadEveryTicks = 50;

    const SDK::Kernel&       mKernel;
    SDK::Glance::Form        mGlanceUI;
    SDK::Glance::ControlText mTitle;
    SDK::Glance::ControlText mValue;
    int16_t                  mWidth;

    Transit::Board mBoard;
    bool           mHasBoard;
    uint32_t       mTicks;

    char    mShownTitle[GLANCE_TEXT_SIZE];
    char    mShownValue[GLANCE_TEXT_SIZE];
    uint8_t mShownColor;
};

#endif // SERVICE_HPP
