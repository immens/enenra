#include "enenra/mqtt/mqtt_configuration.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/host_address.h"
#include "enenra/core/utf8.h"

namespace enenra::mqtt {
namespace {

constexpr std::array<std::uint8_t, 1> kDisabled{0U};
constexpr std::array<std::uint8_t, 0> kEmpty{};
constexpr std::array<std::uint8_t, 4> kDefaultPort{'1', '8', '8', '3'};
constexpr std::array<std::uint8_t, 1> kDefaultInterval{
    static_cast<std::uint8_t>(PublishInterval::seconds_60)};
constexpr std::array<core::SettingOption, 4> kIntervalOptions{{
    {.value = static_cast<std::uint8_t>(PublishInterval::seconds_15), .token = "15_seconds"},
    {.value = static_cast<std::uint8_t>(PublishInterval::seconds_30), .token = "30_seconds"},
    {.value = static_cast<std::uint8_t>(PublishInterval::seconds_60), .token = "60_seconds"},
    {.value = static_cast<std::uint8_t>(PublishInterval::seconds_300), .token = "300_seconds"},
}};

[[nodiscard]] bool valid_host(const std::span<const std::uint8_t> value) noexcept {
  if (value.empty()) {
    return true;
  }
  if (value.size() > kMaximumBrokerHostBytes || value.front() == '.' || value.back() == '.') {
    return false;
  }
  core::HostAddress host{};
  if (!core::parse_host_address({reinterpret_cast<const char*>(value.data()), value.size()},
                                host)) {
    return false;
  }
  std::size_t label_size{};
  bool previous_hyphen{};
  for (const std::uint8_t byte : value) {
    const bool alpha_numeric = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
                               (byte >= '0' && byte <= '9');
    if (byte == '.') {
      if (label_size == 0U || previous_hyphen) {
        return false;
      }
      label_size = 0U;
      previous_hyphen = false;
      continue;
    }
    if (!alpha_numeric && byte != '-') {
      return false;
    }
    if (label_size == 0U && byte == '-') {
      return false;
    }
    ++label_size;
    if (label_size > 63U) {
      return false;
    }
    previous_hyphen = byte == '-';
  }
  return label_size != 0U && !previous_hyphen;
}

[[nodiscard]] bool valid_utf8_text(const std::span<const std::uint8_t> value) noexcept {
  return core::is_valid_utf8(value, core::Utf8NulPolicy::reject) &&
         std::none_of(value.begin(), value.end(),
                      [](const std::uint8_t byte) { return byte < 0x20U || byte == 0x7FU; });
}

[[nodiscard]] bool parse_port(const std::span<const std::uint8_t> value,
                              std::uint16_t& output) noexcept {
  if (value.empty() || value.size() > 5U) {
    return false;
  }
  std::uint32_t port{};
  for (const std::uint8_t byte : value) {
    if (byte < '0' || byte > '9') {
      return false;
    }
    port = (port * 10U) + static_cast<std::uint32_t>(byte - '0');
  }
  if (port == 0U || port > 65'535U) {
    return false;
  }
  output = static_cast<std::uint16_t>(port);
  return true;
}

[[nodiscard]] bool valid_port(const std::span<const std::uint8_t> value) noexcept {
  std::uint16_t ignored{};
  return parse_port(value, ignored);
}

constexpr core::SettingDescriptor kEnabledDescriptor{
    .id = core::SettingId::mqtt_enabled,
    .key = "mqtt.enabled",
    .type = core::SettingValueType::boolean,
    .default_value = kDisabled,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = {},
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kHostDescriptor{
    .id = core::SettingId::mqtt_broker_host,
    .key = "mqtt.broker_host",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmpty,
    .minimum_size = 0U,
    .maximum_size = kMaximumBrokerHostBytes,
    .allowed_values = {},
    .value_validator = valid_host,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kPortDescriptor{
    .id = core::SettingId::mqtt_broker_port,
    .key = "mqtt.broker_port",
    .type = core::SettingValueType::utf8_text,
    .default_value = kDefaultPort,
    .minimum_size = 1U,
    .maximum_size = 5U,
    .allowed_values = {},
    .value_validator = valid_port,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kUsernameDescriptor{
    .id = core::SettingId::mqtt_username,
    .key = "mqtt.username",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmpty,
    .minimum_size = 0U,
    .maximum_size = kMaximumUsernameBytes,
    .allowed_values = {},
    .value_validator = valid_utf8_text,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kPasswordDescriptor{
    .id = core::SettingId::mqtt_password,
    .key = "mqtt.password",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmpty,
    .minimum_size = 0U,
    .maximum_size = kMaximumPasswordBytes,
    .allowed_values = {},
    .value_validator = valid_utf8_text,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kIntervalDescriptor{
    .id = core::SettingId::mqtt_publish_interval,
    .key = "mqtt.publish_interval",
    .type = core::SettingValueType::enumerated_u8,
    .default_value = kDefaultInterval,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = kIntervalOptions,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::expert,
};

[[nodiscard]] std::span<const std::uint8_t> value(const core::ConfigurationSnapshot& snapshot,
                                                  const core::SettingId id) noexcept {
  const core::ConfigurationEntry* const entry = core::find_configuration_entry(snapshot, id);
  return entry == nullptr ? std::span<const std::uint8_t>{} : snapshot.value(*entry);
}

[[nodiscard]] bool valid_complete_configuration(
    const core::ConfigurationSnapshot& snapshot) noexcept {
  std::uint8_t enabled{};
  const std::span<const std::uint8_t> host = value(snapshot, core::SettingId::mqtt_broker_host);
  const std::span<const std::uint8_t> username = value(snapshot, core::SettingId::mqtt_username);
  const std::span<const std::uint8_t> password = value(snapshot, core::SettingId::mqtt_password);
  return core::read_configuration_u8(snapshot, core::SettingId::mqtt_enabled, enabled) &&
         enabled <= 1U && (enabled == 0U || (!host.empty() && valid_host(host))) &&
         (password.empty() || !username.empty());
}

}  // namespace

core::ConfigurationRegistryStatus register_mqtt_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  for (const core::SettingDescriptor* const descriptor :
       std::array{&kEnabledDescriptor, &kHostDescriptor, &kPortDescriptor, &kUsernameDescriptor,
                  &kPasswordDescriptor, &kIntervalDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(valid_complete_configuration);
}

ConfigurationStatus read_mqtt_configuration(const core::ConfigurationSnapshot& snapshot,
                                            MqttConfiguration& output) noexcept {
  std::uint8_t enabled{};
  std::uint8_t interval{};
  const std::span<const std::uint8_t> host = value(snapshot, core::SettingId::mqtt_broker_host);
  const std::span<const std::uint8_t> port = value(snapshot, core::SettingId::mqtt_broker_port);
  const std::span<const std::uint8_t> username = value(snapshot, core::SettingId::mqtt_username);
  const std::span<const std::uint8_t> password = value(snapshot, core::SettingId::mqtt_password);
  if (!core::read_configuration_u8(snapshot, core::SettingId::mqtt_enabled, enabled) ||
      !core::read_configuration_u8(snapshot, core::SettingId::mqtt_publish_interval, interval)) {
    return ConfigurationStatus::missing_setting;
  }
  std::uint16_t broker_port{};
  if (enabled > 1U || interval > static_cast<std::uint8_t>(PublishInterval::seconds_300) ||
      !parse_port(port, broker_port) || (enabled != 0U && (host.empty() || !valid_host(host))) ||
      !valid_utf8_text(username) || !valid_utf8_text(password) ||
      (!password.empty() && username.empty())) {
    return ConfigurationStatus::invalid_value;
  }
  MqttConfiguration decoded{};
  const std::string_view host_text{reinterpret_cast<const char*>(host.data()), host.size()};
  const std::string_view username_text{reinterpret_cast<const char*>(username.data()),
                                       username.size()};
  const std::string_view password_text{reinterpret_cast<const char*>(password.data()),
                                       password.size()};
  core::HostAddress address{};
  if ((!host_text.empty() && !core::parse_host_address(host_text, address)) ||
      !decoded.broker_host.assign(address.normalized(host_text)) ||
      !decoded.username.assign(username_text) || !decoded.password.assign(password_text)) {
    return ConfigurationStatus::invalid_value;
  }
  decoded.enabled = enabled != 0U;
  decoded.broker_port = broker_port;
  decoded.publish_interval = static_cast<PublishInterval>(interval);
  output = decoded;
  decoded.password.clear_sensitive();
  return ConfigurationStatus::ok;
}

core::MonotonicTimeMs publish_interval_ms(const PublishInterval interval) noexcept {
  switch (interval) {
    case PublishInterval::seconds_15:
      return 15'000U;
    case PublishInterval::seconds_30:
      return 30'000U;
    case PublishInterval::seconds_60:
      return 60'000U;
    case PublishInterval::seconds_300:
      return 300'000U;
  }
  return 60'000U;
}

std::string_view to_string(const PublishInterval interval) noexcept {
  switch (interval) {
    case PublishInterval::seconds_15:
      return "15_seconds";
    case PublishInterval::seconds_30:
      return "30_seconds";
    case PublishInterval::seconds_60:
      return "60_seconds";
    case PublishInterval::seconds_300:
      return "300_seconds";
  }
  return "60_seconds";
}

}  // namespace enenra::mqtt
