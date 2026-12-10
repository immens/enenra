#pragma once

/// @file
/// @brief Allocation-free StationModel projection for the primary portrait 320x480 display.

#include "enenra/core/station_model.h"
#include "enenra/history/trend_history.h"
#include "enenra/presentation/display_main_view.h"

namespace enenra::presentation {

class DisplayMainProjector final {
 public:
  static void project(const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms,
                      const history::TrendHistoryService* history, DisplayMainView& output,
                      const DisplayMainView* same_history_view = nullptr) noexcept;
};

}  // namespace enenra::presentation
