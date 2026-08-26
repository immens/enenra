#pragma once

/// @file
/// @brief Bounded JSON projection of accepted-versus-observed inventory diagnostics.

#include "enenra/core/inventory_diagnostics.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

/// Streams one caller-owned stable station-task copy, or the explicit startup state.
/// The serializer performs no repository, discovery, control, allocation, locking, or platform I/O.
[[nodiscard]] WebStatusApiStatus stream_inventory_diagnostics_json(
    const core::InventoryDiagnosticsSnapshot* snapshot, JsonChunkSink sink) noexcept;

}  // namespace enenra::web
