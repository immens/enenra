#pragma once

/// @file
/// @brief Target composition entry point for the current headless sensor station.

namespace aqi::station {

// Runs the bounded multi-driver scheduler on the calling task. It returns only
// after target initialization failure.
void run_sensor_station() noexcept;

}  // namespace aqi::station
