#include "enenra/weather/weather_configuration.h"

#include <array>
#include <span>
#include <string_view>

#include "enenra/time/time_configuration.h"

namespace enenra::weather {
namespace {

constexpr std::array<std::uint8_t, 1> kDisabled{0U};
constexpr std::array<std::uint8_t, 1> kDefaultRefresh{
    static_cast<std::uint8_t>(RefreshInterval::hour_1)};
constexpr std::array<core::SettingOption, 4> kRefreshOptions{{
    {.value = static_cast<std::uint8_t>(RefreshInterval::minutes_15), .token = "15_minutes"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::minutes_30), .token = "30_minutes"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::hour_1), .token = "1_hour"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::hours_3), .token = "3_hours"},
}};

constexpr core::SettingDescriptor kEnabledDescriptor{
    .id = core::SettingId::weather_enabled,
    .key = "weather.enabled",
    .type = core::SettingValueType::boolean,
    .default_value = kDisabled,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = {},
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kRefreshDescriptor{
    .id = core::SettingId::weather_refresh_interval,
    .key = "weather.refresh_interval",
    .type = core::SettingValueType::enumerated_u8,
    .default_value = kDefaultRefresh,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = kRefreshOptions,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::expert,
};

[[nodiscard]] bool valid_complete_weather(const core::ConfigurationSnapshot& snapshot) noexcept {
  std::uint8_t enabled{};
  location::LocationConfiguration location{};
  return core::read_configuration_u8(snapshot, core::SettingId::weather_enabled, enabled) &&
         enabled <= 1U && location::read_location_configuration(snapshot, location) &&
         (enabled == 0U || !location.label.view().empty());
}

}  // namespace

std::string_view to_string(const RefreshInterval interval) noexcept {
  switch (interval) {
    case RefreshInterval::minutes_15:
      return "15_minutes";
    case RefreshInterval::minutes_30:
      return "30_minutes";
    case RefreshInterval::hour_1:
      return "1_hour";
    case RefreshInterval::hours_3:
      return "3_hours";
  }
  return "invalid";
}

core::ConfigurationRegistryStatus register_weather_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  for (const core::SettingDescriptor* const descriptor :
       std::array{&kEnabledDescriptor, &kRefreshDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(valid_complete_weather);
}

bool read_weather_configuration(const core::ConfigurationSnapshot& snapshot,
                                WeatherConfiguration& output) noexcept {
  std::uint8_t enabled{};
  std::uint8_t refresh{};
  location::LocationConfiguration location{};
  time::TimeZoneName time_zone{};
  if (!core::read_configuration_u8(snapshot, core::SettingId::weather_enabled, enabled) ||
      !core::read_configuration_u8(snapshot, core::SettingId::weather_refresh_interval, refresh) ||
      enabled > 1U || refresh > static_cast<std::uint8_t>(RefreshInterval::hours_3) ||
      !location::read_location_configuration(snapshot, location) ||
      (enabled != 0U && location.label.view().empty()) ||
      !time::read_configured_time_zone(snapshot, time_zone)) {
    return false;
  }
  WeatherConfiguration decoded{};
  decoded.enabled = enabled != 0U;
  decoded.latitude_e6 = location.latitude_e6;
  decoded.longitude_e6 = location.longitude_e6;
  decoded.location_label = location.label;
  decoded.refresh_interval = static_cast<RefreshInterval>(refresh);
  decoded.time_zone = time_zone;
  output = decoded;
  return true;
}

}  // namespace enenra::weather
