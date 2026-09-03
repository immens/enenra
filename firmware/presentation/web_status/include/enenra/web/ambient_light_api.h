#pragma once

/// @file
/// @brief Bounded read-only local-system light diagnostics JSON projection.

#include "enenra/core/ambient_light.h"
#include "enenra/web/status_api.h"

namespace enenra::web {
[[nodiscard]] WebStatusApiStatus stream_ambient_light_json(
    const core::AmbientLightSnapshot& snapshot, core::MonotonicTimeMs now_ms,
    JsonChunkSink sink) noexcept;
}  // namespace enenra::web
