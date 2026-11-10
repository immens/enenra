#include "enenra/weather/weather_configuration.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "enenra/time/time_configuration.h"
#include "enenra/weather/forecast_protocol.h"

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

constexpr std::array<core::SettingOption, kWeatherProviderCount> kProviderOptions{{
    {.value = static_cast<std::uint8_t>(ProviderId::open_meteo), .token = "open_meteo"},
    {.value = static_cast<std::uint8_t>(ProviderId::weatherapi), .token = "weatherapi"},
    {.value = static_cast<std::uint8_t>(ProviderId::yandex), .token = "yandex"},
}};

constexpr std::array<WeatherProviderChoice, kWeatherProviderCount> kProviderChoices{{
    {.id = ProviderId::open_meteo, .name = "Open-Meteo.com", .credential_key = {}},
    {.id = ProviderId::weatherapi,
     .name = "WeatherAPI.com",
     .credential_key = "weather.weatherapi.api_key",
     .credential_id = core::SettingId::weather_weatherapi_api_key},
    {.id = ProviderId::yandex,
     .name = "Yandex Weather",
     .credential_key = "weather.yandex.api_key",
     .credential_id = core::SettingId::weather_yandex_api_key},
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

constexpr std::array<std::uint8_t, 1> kDefaultProvider{kProviderOptions.front().value};
constexpr core::SettingDescriptor kProviderDescriptor{
    .id = core::SettingId::weather_provider,
    .key = "weather.provider",
    .type = core::SettingValueType::enumerated_u8,
    .default_value = kDefaultProvider,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = kProviderOptions,
};

[[nodiscard]] bool valid_api_key(const std::span<const std::uint8_t> bytes) noexcept {
  return std::ranges::all_of(
      bytes, [](const std::uint8_t byte) { return byte >= 0x20U && byte <= 0x7EU; });
}

[[nodiscard]] constexpr core::SettingDescriptor key_descriptor(
    const WeatherProviderChoice& choice) noexcept {
  return {
      .id = choice.credential_id,
      .key = choice.credential_key,
      .type = core::SettingValueType::utf8_text,
      .default_value = {},
      .maximum_size = kMaximumWeatherKeyBytes,
      .allowed_values = {},
      .value_validator = valid_api_key,
      .sensitivity = core::SettingSensitivity::secret,
  };
}

constexpr auto kWeatherApiKeyDescriptor = key_descriptor(kProviderChoices[1]);
constexpr auto kYandexKeyDescriptor = key_descriptor(kProviderChoices[2]);

[[nodiscard]] bool valid_complete_weather(const core::ConfigurationSnapshot& snapshot) noexcept {
  WeatherConfiguration configuration{};
  return read_weather_configuration(snapshot, configuration);
}

}  // namespace

std::span<const WeatherProviderChoice> weather_provider_choices() noexcept {
  return kProviderChoices;
}

std::string_view to_string(const ProviderId provider) noexcept {
  const auto index = static_cast<std::size_t>(provider);
  return index < kProviderOptions.size() ? kProviderOptions[index].token : "invalid";
}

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
       std::array{&kEnabledDescriptor, &kRefreshDescriptor, &kProviderDescriptor,
                  &kWeatherApiKeyDescriptor, &kYandexKeyDescriptor}) {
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
  std::uint8_t provider{};
  location::LocationConfiguration location{};
  time::TimeZoneName time_zone{};
  if (!core::read_configuration_u8(snapshot, core::SettingId::weather_enabled, enabled) ||
      !core::read_configuration_u8(snapshot, core::SettingId::weather_refresh_interval, refresh) ||
      !core::read_configuration_u8(snapshot, core::SettingId::weather_provider, provider) ||
      enabled > 1U || refresh > static_cast<std::uint8_t>(RefreshInterval::hours_3) ||
      provider >= kProviderChoices.size() ||
      !location::read_location_configuration(snapshot, location) ||
      (enabled != 0U && location.label.view().empty()) ||
      !time::read_configured_time_zone(snapshot, time_zone)) {
    return false;
  }
  WeatherConfiguration decoded{};
  decoded.enabled = enabled != 0U;
  decoded.provider = static_cast<ProviderId>(provider);
  decoded.latitude_e6 = location.latitude_e6;
  decoded.longitude_e6 = location.longitude_e6;
  decoded.location_label = location.label;
  decoded.refresh_interval = static_cast<RefreshInterval>(refresh);
  decoded.time_zone = time_zone;
  if (decoded.enabled) {
    const auto* protocol = find_weather_protocol(decoded.provider);
    if (protocol == nullptr) {
      return false;
    }
    if (protocol->profile().requires_key) {
      const auto* entry =
          core::find_configuration_entry(snapshot, kProviderChoices[provider].credential_id);
      if (entry == nullptr) {
        return false;
      }
      const auto key = snapshot.value(*entry);
      if (key.empty() || !valid_api_key(key) ||
          !decoded.api_key.assign({reinterpret_cast<const char*>(key.data()), key.size()})) {
        return false;
      }
    }
  }
  output = decoded;
  return true;
}

}  // namespace enenra::weather
