#pragma once

/// @file
/// @brief Runtime-configuration contribution for the shared system time zone.

#include "enenra/core/configuration.h"
#include "enenra/time/system_time.h"

namespace enenra::time {

[[nodiscard]] core::ConfigurationRegistryStatus register_time_configuration(
    core::ConfigurationRegistry& registry) noexcept;

[[nodiscard]] bool read_configured_time_zone(const core::ConfigurationSnapshot& snapshot,
                                             TimeZoneName& output) noexcept;

}  // namespace enenra::time
