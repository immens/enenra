#pragma once

/// @file
/// @brief Bounded JSON projection of applied driver-input diagnostics.

#include "enenra/core/driver_input.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

/// Streams one caller-owned stable station-task copy, or the explicit startup state.
/// The serializer performs no driver access, allocation, locking, or I/O other than the sink.
[[nodiscard]] WebStatusApiStatus stream_driver_input_diagnostics_json(
    const core::DriverInputDiagnosticsSnapshot* snapshot, JsonChunkSink sink) noexcept;

}  // namespace enenra::web
