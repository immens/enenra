#pragma once

/// @file
/// @brief Temporary target composition entry point for the SCD41 walking skeleton.

namespace aqi::sensors {

// Runs the SCD41 walking-skeleton scheduler on the calling task. It returns only
// when bus initialization, positive identification, profile construction, or
// driver start fails.
void run_scd41_station() noexcept;

}  // namespace aqi::sensors
