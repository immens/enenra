#pragma once

/// @file
/// @brief Allocation-free JSON projection for volatile external weather.

#include "enenra/weather/weather.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

/// Streams one caller-owned coherent weather snapshot.
///
/// Stale values remain explicit. Expired/unavailable current values are null and expired forecast
/// arrays are empty, so presentation cannot accidentally render old numeric data as current.
/// Include startup evidence only on explicit diagnostic reads.
[[nodiscard]] WebStatusApiStatus stream_weather_json(const weather::WeatherSnapshot& snapshot,
                                                     JsonChunkSink sink,
                                                     bool include_startup = false) noexcept;

}  // namespace enenra::web
