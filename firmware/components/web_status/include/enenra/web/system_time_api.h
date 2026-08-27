#pragma once

/// @file
/// @brief Allocation-free JSON projection for shared wall-clock state.

#include "enenra/time/system_time.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

[[nodiscard]] WebStatusApiStatus stream_system_time_json(const time::WallClockSnapshot& snapshot,
                                                         JsonChunkSink sink) noexcept;
/// Streams the complete sorted build-pinned IANA-name catalogue without a response-sized buffer.
[[nodiscard]] WebStatusApiStatus stream_time_zone_catalog_json(JsonChunkSink sink) noexcept;

}  // namespace enenra::web
