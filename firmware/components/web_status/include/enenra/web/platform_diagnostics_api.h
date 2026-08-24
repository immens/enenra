#pragma once

/// @file
/// @brief Bounded JSON projection for request-time platform diagnostics.

#include "enenra/core/platform_diagnostics.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

/// Streams one complete secret-free platform snapshot without allocating a response document.
[[nodiscard]] WebStatusApiStatus stream_platform_diagnostics_json(
    const core::PlatformDiagnosticsSnapshot& snapshot, JsonChunkSink sink) noexcept;

}  // namespace enenra::web
