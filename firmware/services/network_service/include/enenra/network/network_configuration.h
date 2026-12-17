#pragma once

/// @file
/// @brief Fixed-capacity persisted station-network configuration contract.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/bounded_text.h"
#include "enenra/core/configuration.h"
#include "enenra/network/network_profile.h"

namespace enenra::network {

inline constexpr std::size_t kMaximumStationSsidLength = 32;
inline constexpr std::size_t kMinimumStationPassphraseLength = 8;
inline constexpr std::size_t kMaximumStationPassphraseLength = 63;
inline constexpr std::size_t kMaximumEncodedStationProfileSize = 784;
inline constexpr std::size_t kNetworkConfigurationSettingCount = 4;
inline constexpr std::size_t kNetworkConfigurationValueCapacity =
    kMaximumStationSsidLength + kMaximumStationPassphraseLength + 1U +
    kMaximumEncodedStationProfileSize;

using StationSsid = BoundedNetworkText<kMaximumStationSsidLength>;
using StationPassphrase = core::BoundedText<kMaximumStationPassphraseLength>;

struct StationCredentials {
  StationSsid ssid{};
  StationPassphrase passphrase{};
  bool hidden{};

  [[nodiscard]] bool configured() const noexcept { return !ssid.empty() && !passphrase.empty(); }
};

struct StationNetworkConfiguration {
  StationCredentials credentials{};
  StationNetworkProfile profile{};
};

enum class NetworkConfigurationStatus : std::uint8_t {
  ok,
  missing_setting,
  invalid_credentials,
  invalid_profile,
  capacity_exceeded,
};

/// Validates one complete secret-bearing station configuration value.
/// Empty credentials are the only accepted unconfigured representation.
[[nodiscard]] NetworkConfigurationStatus validate_station_network_configuration(
    const StationNetworkConfiguration& configuration) noexcept;

/// Registers the four network settings and their credentials cross-validator.
[[nodiscard]] core::ConfigurationRegistryStatus register_network_configuration(
    core::ConfigurationRegistry& registry) noexcept;

/// Encodes the non-secret station IP/SNTP profile into caller-owned storage.
[[nodiscard]] NetworkConfigurationStatus encode_station_network_profile(
    const StationNetworkProfile& profile, std::span<std::uint8_t> output,
    std::size_t& encoded_size) noexcept;

/// Decodes and validates a complete non-secret station IP/SNTP profile.
[[nodiscard]] NetworkConfigurationStatus decode_station_network_profile(
    std::span<const std::uint8_t> encoded, StationNetworkProfile& output) noexcept;

/// Reads the internal secret-bearing configuration into caller-owned fixed storage.
/// This is not a Web/client projection; use `read_configuration_for_client` for disclosure.
[[nodiscard]] NetworkConfigurationStatus read_network_configuration(
    const core::ConfigurationSnapshot& snapshot, StationNetworkConfiguration& output) noexcept;

}  // namespace enenra::network
