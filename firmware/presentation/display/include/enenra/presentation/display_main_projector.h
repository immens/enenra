#pragma once

/// @file
/// @brief Allocation-free StationModel projection for the primary portrait 320x480 display.

#include <optional>

#include "enenra/core/station_model.h"
#include "enenra/history/trend_history.h"
#include "enenra/presentation/display_main_view.h"
#include "enenra/weather/weather.h"

namespace enenra::presentation {

class DisplayMainProjector final {
 public:
  [[nodiscard]] static DisplayStatusBar status_bar(
      std::optional<std::uint16_t> minute, bool connected, bool setup_active,
      const weather::WeatherSnapshot& forecast) noexcept;
  static void project(const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms,
                      const history::TrendHistoryService* history, DisplayMainView& output,
                      const DisplayMainView* same_history_view = nullptr,
                      const DisplayStatusBar& bar = {}) noexcept;
};

}  // namespace enenra::presentation
