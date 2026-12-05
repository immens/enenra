#pragma once

/// @file
/// @brief Station-owned publication of significant events.

#include "enenra/core/significant_events.h"

namespace enenra::station {

void record_significant_event(core::SignificantEventRing& ring,
                              const core::SignificantEvent& event) noexcept;

}  // namespace enenra::station
