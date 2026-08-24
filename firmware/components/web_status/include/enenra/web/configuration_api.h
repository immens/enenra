#pragma once

/// @file
/// @brief Secret-redacted streamed projection of the enabled configuration registry.

#include <cstdint>

#include "enenra/core/configuration.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

enum class WebConfigurationApiStatus : std::uint8_t {
  ok,
  invalid_argument,
  invalid_snapshot,
  write_failed,
};

[[nodiscard]] WebEntityTag configuration_entity_tag(std::uint64_t generation) noexcept;

/// Streams one complete enabled registry and caller-owned stable active snapshot copy.
///
/// A null snapshot produces an explicit startup response. Secret values and defaults are never
/// emitted; only configured/unconfigured state is exposed. Structured settings are decoded by
/// their owning component adapter rather than exposed as internal persisted bytes.
[[nodiscard]] WebConfigurationApiStatus stream_configuration_json(
    const core::ConfigurationRegistry& registry, const core::ConfigurationSnapshot* snapshot,
    JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(WebConfigurationApiStatus status) noexcept;

}  // namespace enenra::web
