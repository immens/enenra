#pragma once

/// @file
/// @brief ESP-IDF/newlib adapter for applying the shared POSIX time-zone rule.

#include "enenra/time/system_time.h"

namespace enenra::station {

class PosixWallClockPlatform final : public time::IWallClockPlatform {
 public:
  [[nodiscard]] time::TimePlatformResult apply_time_zone(
      std::string_view posix_rule) noexcept override;
};

}  // namespace enenra::station
