#pragma once

/// @file
/// @brief Fixed-capacity persisted Open-Meteo weather configuration.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/configuration.h"
#include "enenra/time/system_time.h"

namespace enenra::weather {

inline constexpr std::size_t kMaximumLocationLabelBytes = 96U;
inline constexpr std::int32_t kCoordinateScale = 1'000'000;

using LocationLabel = core::BoundedText<kMaximumLocationLabelBytes>;

enum class RefreshInterval : std::uint8_t {
  minutes_15,
  minutes_30,
  hour_1,
  hours_3,
};

struct WeatherConfiguration {
  LocationLabel location_label{};
  time::TimeZoneName time_zone{};
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  RefreshInterval refresh_interval{RefreshInterval::hour_1};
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

[[nodiscard]] bool encode_coordinate(std::int32_t value,
                                     std::span<std::uint8_t, 4> output) noexcept;
[[nodiscard]] bool decode_coordinate(std::span<const std::uint8_t> value,
                                     std::int32_t& output) noexcept;

}  // namespace enenra::weather
