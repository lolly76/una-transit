#include "AppConfigFields.hpp"

namespace Transit
{

using SDK::AppConfig;

// Every value here must match "configFields" in watch/app-manifest.json. Check with
// validate_app_config.py --check watch/app-manifest.json --check-bounds <this file>.
// Plain literals only: the checker reads this file as text.
const AppConfig::Field kConfigFields[] = {
    AppConfig::intField("walkMinutes", 5, 0, 120),
    AppConfig::intField("bufferMinutes", 1, 0, 30),
    AppConfig::intField("staleMinutes", 2, 1, 60),
    AppConfig::stringField("lineColor", "", 0, 7),
    AppConfig::boolField("showNext", true),
    AppConfig::stringField("returnFrom", "12:00", 5, 5),
    AppConfig::boolField("swapLegs", false),
};

const size_t kConfigFieldCount = sizeof(kConfigFields) / sizeof(kConfigFields[0]);

} // namespace Transit
