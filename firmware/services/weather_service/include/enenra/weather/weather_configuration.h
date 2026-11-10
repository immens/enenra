#pragma once

/// @file
/// @brief Fixed-capacity effective weather configuration composed from shared settings.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/configuration.h"
#include "enenra/location/location_configuration.h"
#include "enenra/time/system_time.h"

namespace enenra::weather {

enum class ProviderId : std::uint8_t { open_meteo, weatherapi, yandex, count };

inline constexpr std::size_t kWeatherProviderCount = static_cast<std::size_t>(ProviderId::count);
inline constexpr std::size_t kMaximumWeatherKeyBytes = 256U;
using WeatherApiKey = core::BoundedText<kMaximumWeatherKeyBytes>;

/// Selection catalogue includes staged profiles even before their protocol is admitted.
struct WeatherProviderChoice {
  ProviderId id{};
  std::string_view name;
  std::string_view credential_key;
  core::SettingId credential_id{};
};

[[nodiscard]] std::span<const WeatherProviderChoice> weather_provider_choices() noexcept;
[[nodiscard]] std::string_view to_string(ProviderId provider) noexcept;

enum class RefreshInterval : std::uint8_t {
  minutes_15,
  minutes_30,
  hour_1,
  hours_3,
};

struct WeatherConfiguration {
  location::LocationLabel location_label{};
  time::TimeZoneName time_zone{};
  WeatherApiKey api_key{};  ///< Only the selected provider's enabled credential is decoded.
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  RefreshInterval refresh_interval{RefreshInterval::hour_1};
  ProviderId provider{ProviderId::open_meteo};
  bool enabled{};

  friend bool operator==(const WeatherConfiguration&, const WeatherConfiguration&) = default;
};

[[nodiscard]] core::ConfigurationRegistryStatus register_weather_configuration(
    core::ConfigurationRegistry& registry) noexcept;
[[nodiscard]] bool read_weather_configuration(const core::ConfigurationSnapshot& snapshot,
                                              WeatherConfiguration& output) noexcept;
[[nodiscard]] std::string_view to_string(RefreshInterval interval) noexcept;
[[nodiscard]] constexpr core::MonotonicTimeMs refresh_interval_ms(
    const RefreshInterval interval) noexcept {
  switch (interval) {
    case RefreshInterval::minutes_15:
      return core::MonotonicTimeMs{15U} * 60U * 1'000U;
    case RefreshInterval::minutes_30:
      return core::MonotonicTimeMs{30U} * 60U * 1'000U;
    case RefreshInterval::hour_1:
      return core::MonotonicTimeMs{60U} * 60U * 1'000U;
    case RefreshInterval::hours_3:
      return core::MonotonicTimeMs{3U} * 60U * 60U * 1'000U;
  }
  return core::MonotonicTimeMs{60U} * 60U * 1'000U;
}

}  // namespace enenra::weather
