#ifndef APP_CONFIG_FIELDS_HPP
#define APP_CONFIG_FIELDS_HPP

#include <cstddef>

#include "SDK/AppConfig/AppConfig.hpp"

namespace Transit
{

/// The declaration, mirroring "configFields" in watch/app-manifest.json.
extern const SDK::AppConfig::Field kConfigFields[];
extern const size_t kConfigFieldCount;

} // namespace Transit

#endif // APP_CONFIG_FIELDS_HPP
