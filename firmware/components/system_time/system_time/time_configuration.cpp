#include "enenra/time/time_configuration.h"

#include <array>
#include <span>
#include <string_view>

namespace enenra::time {
namespace {

constexpr std::string_view kDefaultTimeZone{"Etc/UTC"};
constexpr std::array<std::uint8_t, kDefaultTimeZone.size()> kDefaultTimeZoneBytes{
    'E', 't', 'c', '/', 'U', 'T', 'C'};

[[nodiscard]] bool valid_time_zone(const std::span<const std::uint8_t> value) noexcept {
  const std::string_view name{reinterpret_cast<const char*>(value.data()), value.size()};
  return lookup_time_zone(name).found;
}

constexpr core::SettingDescriptor kTimeZoneDescriptor{
    .id = core::SettingId::system_time_zone,
    .key = "system.time_zone",
    .type = core::SettingValueType::utf8_text,
    .default_value = kDefaultTimeZoneBytes,
    .minimum_size = 1U,
    .maximum_size = kMaximumTimeZoneNameBytes,
    .allowed_values = {},
    .value_validator = valid_time_zone,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

}  // namespace

core::ConfigurationRegistryStatus register_time_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  return registry.register_setting(kTimeZoneDescriptor);
}

bool read_configured_time_zone(const core::ConfigurationSnapshot& snapshot,
                               TimeZoneName& output) noexcept {
  const core::ConfigurationEntry* const entry =
      core::find_configuration_entry(snapshot, core::SettingId::system_time_zone);
  if (entry == nullptr) {
    return false;
  }
  const std::span<const std::uint8_t> value = snapshot.value(*entry);
  const std::string_view name{reinterpret_cast<const char*>(value.data()), value.size()};
  return lookup_time_zone(name).found && output.assign(name);
}

}  // namespace enenra::time
