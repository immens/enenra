#pragma once

/// @file
/// @brief Presentation-neutral bounded station snapshot.

#include "aqi/core/attention.h"
#include "aqi/core/sensor_driver.h"

namespace aqi::core {

struct StationSnapshot {
  MonotonicTimeMs created_at_ms{};
  DriverIdentity sensor_identity{};
  DriverDiagnosticSnapshot sensor_health{};
  Metric carbon_dioxide{};
  Metric temperature{};
  Metric relative_humidity{};
  AttentionSnapshot attention{};
};

}  // namespace aqi::core
