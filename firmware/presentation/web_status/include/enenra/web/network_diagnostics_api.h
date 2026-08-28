#pragma once

/// @file
/// @brief Allocation-free JSON projection for bounded network diagnostics.

#include "enenra/network/network_runtime.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

[[nodiscard]] WebStatusApiStatus stream_network_diagnostics_json(
    const network::NetworkDiagnosticsSnapshot& snapshot, core::MonotonicTimeMs now_ms,
    JsonChunkSink sink) noexcept;

}  // namespace enenra::web
