#pragma once

/// @file
/// @brief Fixed-capacity shared system-location configuration.

#include <cstdint>
#include <span>

#include "enenra/core/configuration.h"

namespace enenra::location {

inline constexpr std::int32_t kCoordinateScale = 1'000'000;

/// Shared WGS84 location consumed by weather, presentation, and future local solar logic.
struct LocationConfiguration {
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  bool configured{};

  friend bool operator==(const LocationConfiguration&, const LocationConfiguration&) = default;
};

[[nodiscard]] core::ConfigurationRegistryStatus register_location_configuration(
    core::ConfigurationRegistry& registry) noexcept;
[[nodiscard]] bool read_location_configuration(const core::ConfigurationSnapshot& snapshot,
                                               LocationConfiguration& output) noexcept;

[[nodiscard]] bool encode_coordinate(std::int32_t value,
                                     std::span<std::uint8_t, 4> output) noexcept;
[[nodiscard]] bool decode_coordinate(std::span<const std::uint8_t> value,
                                     std::int32_t& output) noexcept;

}  // namespace enenra::location
