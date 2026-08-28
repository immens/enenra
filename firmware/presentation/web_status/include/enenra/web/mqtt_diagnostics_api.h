#pragma once

/// @file
/// @brief Allocation-free JSON projection for the bounded MQTT publisher state.

#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

[[nodiscard]] WebStatusApiStatus stream_mqtt_diagnostics_json(
    const mqtt::PublisherDiagnostics& snapshot, core::MonotonicTimeMs now_ms,
    JsonChunkSink sink) noexcept;

}  // namespace enenra::web
