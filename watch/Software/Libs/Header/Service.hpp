#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <cstdint>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Glance/GlanceControl.hpp"

#include "Departures.hpp"
#include "LineBadge.hpp"
#include "Settings.hpp"
#include "Timetable.hpp"

// Glance service: reads the timetables on the watch, the rider's settings and
// the departures file sent by a phone, and shows when to leave for the
// next reachable departure. Top row: vehicle icon, line badge, direction. Bottom
// row: the instruction.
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
    void loadSettings();
    void loadTimetable();
    bool loadLeg(Transit::Leg leg);
    enum class TimetableState { None, Shown, Unreadable };
    TimetableState timetableBoardAt(int64_t now, Transit::Board& board, Transit::TimetableInfo& info);
    void markBroken(Transit::Leg leg);
    bool recheckBrokenLegs();  // true when a file's state changed
    void reloadBoard();
    bool readLiveBoard();
    void refresh();
    void showTitle(const char* line, const char* place, uint8_t badgeColor, uint8_t badgeText);
    void showAdvice(const char* value, uint8_t color, const char* altLine, uint8_t altColor,
                    const char* altText);
    void sendUpdate();

    static constexpr int16_t  kMarginX = 10;
    static constexpr int16_t  kTitleY  = 2;    // icon and badge top
    static constexpr int16_t  kTextDy  = 0;    // text box offset inside the 24 px row
    static constexpr uint16_t kTextH   = 26;
    static constexpr int16_t  kValueY  = 27;
    static constexpr uint16_t kValueH  = 33;
    // Second row when it also shows the alternative departure.
    static constexpr int16_t  kSplitBadgeY = 33;
    static constexpr int16_t  kSplitTextY  = 31;
    static constexpr uint32_t kControlsUsed = 9;

    // Glance ticks arrive at 10 Hz; re-read the file every 5 s.
    static constexpr uint32_t kReloadEveryTicks = 50;
    static constexpr int64_t  kTimetableKeepMaxSec = 600;  // worked out again at least this often
    static constexpr uint32_t kRetryBrokenEvery = 6;  // reloads: a broken timetable is read again every 30 s

    const SDK::Kernel&       mKernel;
    SDK::Glance::Form        mGlanceUI;
    SDK::Glance::ControlImage mIcon;
    SDK::Glance::ControlImage mBadge;
    SDK::Glance::ControlText  mBadgeText;
    SDK::Glance::ControlText  mPlace;
    SDK::Glance::ControlText  mValue;
    SDK::Glance::ControlLine  mSeparator;
    SDK::Glance::ControlImage mAltBadge;
    SDK::Glance::ControlText  mAltBadgeText;
    SDK::Glance::ControlText  mAltText;
    int16_t                  mWidth;

    Transit::Settings mSettings;
    Transit::Board    mBoard;      // what the glance shows
    bool           mHasBoard;
    bool           mBoardFromTimetable;
    Transit::Board mLiveBoard;     // last good departures file
    bool           mHasLiveBoard;
    size_t         mTimetableSize; // bytes in the timetable buffer, 0 when none
    Transit::Leg   mTimetableLeg;  // which file is in the buffer
    Transit::LegFile mLegFile[2];     // timetable.json, timetable-return.json
    size_t           mBrokenSize[2];  // size of a broken file, to notice a new copy
    bool             mTimetableUnreadable;  // the timetable to show cannot be used
    int32_t        mTimetableDaysLeft;
    // The board worked out from the timetable is kept until something can
    // change it, instead of parsing the file again every few seconds.
    Transit::Board mTimetableBoard;
    int64_t        mTimetableGoodFrom;   // when it was worked out
    int64_t        mTimetableGoodUntil;  // 0: work it out again
    int32_t        mTimetableOffset;     // local time then, to watch for the change of leg
    Transit::Leg   mTimetableWanted;     // the leg the time of day asked for then
    size_t         mLiveSize;            // bytes of the departures file last parsed; SIZE_MAX: none
    bool           mLiveParsed;          // whether those bytes gave a board
    uint32_t       mTicks;

    // The kernel redraws an image only when its buffer pointer changes, so a
    // new badge is drawn into the buffer that is not on screen.
    uint8_t mBadgePixels[2][Transit::kBadgePixels];
    uint8_t mBadgeBuffer;
    uint8_t mAltBadgePixels[2][Transit::kSmallBadgePixels];
    uint8_t mAltBadgeBuffer;

    const uint8_t* mShownIcon;
    char    mShownLine[Transit::kLineSize];
    char    mShownPlace[GLANCE_TEXT_SIZE];
    uint8_t mShownBadgeColor;
    uint8_t mShownBadgeText;
    char    mShownValue[GLANCE_TEXT_SIZE];
    uint8_t mShownColor;
    char    mShownAltLine[Transit::kLineSize];
    uint8_t mShownAltColor;
    char    mShownAltText[GLANCE_TEXT_SIZE];
};

#endif // SERVICE_HPP
