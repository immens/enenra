#pragma once

/// @file
/// @brief Allocation-free JSON projection for startup and persistent-subsystem health.

#include <cstdint>

#include "enenra/core/metric.h"
#include "enenra/core/system_health.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

[[nodiscard]] WebEntityTag system_health_entity_tag(std::uint64_t boot_id,
                                                    std::uint64_t revision) noexcept;

/// Serializes one caller-owned stable system-health copy.
///
/// Uptime is supplied by the target adapter at request time. No stored payload, configuration
/// value, credential, or sensor-private state is included.
[[nodiscard]] WebStatusApiStatus stream_system_health_json(
    const core::SystemHealthSnapshot& snapshot, core::MonotonicTimeMs uptime_ms,
    JsonChunkSink sink) noexcept;

}  // namespace enenra::web
