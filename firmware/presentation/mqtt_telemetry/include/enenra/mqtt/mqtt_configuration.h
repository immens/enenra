#pragma once

/// @file
/// @brief Fixed-capacity runtime MQTT configuration and registry integration.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/configuration.h"

namespace enenra::mqtt {

inline constexpr std::size_t kMaximumBrokerHostBytes = 253U;
inline constexpr std::size_t kMaximumUsernameBytes = 128U;
inline constexpr std::size_t kMaximumPasswordBytes = 256U;

using BrokerHost = core::BoundedText<kMaximumBrokerHostBytes>;
using Username = core::BoundedText<kMaximumUsernameBytes>;

/// Self-owned NUL-terminated secret text with a 16-bit length for the accepted 256-byte bound.
class Password final {
 public:
  [[nodiscard]] bool assign(std::string_view value) noexcept;
  [[nodiscard]] std::string_view view() const noexcept { return {storage_.data(), size_}; }
  [[nodiscard]] const char* c_str() const noexcept { return storage_.data(); }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0U; }

  friend bool operator==(const Password&, const Password&) noexcept = default;

 private:
  std::array<char, kMaximumPasswordBytes + 1U> storage_{};
  std::uint16_t size_{};
};

enum class PublishInterval : std::uint8_t {
  seconds_15,
  seconds_30,
  seconds_60,
  seconds_300,
};

struct MqttConfiguration {
  BrokerHost broker_host{};
  Username username{};
  Password password{};
  std::uint16_t broker_port{1883U};
  PublishInterval publish_interval{PublishInterval::seconds_60};
  bool enabled{};

  friend bool operator==(const MqttConfiguration&, const MqttConfiguration&) noexcept = default;
};

enum class ConfigurationStatus : std::uint8_t {
  ok,
  missing_setting,
  invalid_value,
};

[[nodiscard]] core::ConfigurationRegistryStatus register_mqtt_configuration(
    core::ConfigurationRegistry& registry) noexcept;
[[nodiscard]] ConfigurationStatus read_mqtt_configuration(
    const core::ConfigurationSnapshot& snapshot, MqttConfiguration& output) noexcept;
[[nodiscard]] core::MonotonicTimeMs publish_interval_ms(PublishInterval interval) noexcept;
[[nodiscard]] std::string_view to_string(PublishInterval interval) noexcept;

}  // namespace enenra::mqtt
