#pragma once

/// @file
/// @brief Bounded Open-Meteo Forecast request and response mapping.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/weather/weather.h"

namespace enenra::weather {

inline constexpr std::size_t kMaximumForecastUrlBytes = 512U;
inline constexpr std::size_t kMaximumForecastPayloadBytes = 4U * 1'024U;

struct ForecastUrl {
  std::array<char, kMaximumForecastUrlBytes> bytes{};
  std::uint16_t size{};

  [[nodiscard]] std::string_view view() const noexcept { return {bytes.data(), size}; }
  [[nodiscard]] const char* c_str() const noexcept { return bytes.data(); }
};

enum class OpenMeteoCodecStatus : std::uint8_t {
  ok,
  invalid_request,
  capacity_exceeded,
  malformed_json,
  missing_field,
  invalid_value,
  inconsistent_arrays,
};

[[nodiscard]] OpenMeteoCodecStatus build_open_meteo_forecast_url(const ForecastRequest& request,
                                                                 ForecastUrl& output) noexcept;
[[nodiscard]] OpenMeteoCodecStatus parse_open_meteo_forecast(std::span<std::uint8_t> payload,
                                                             WeatherData& output) noexcept;
[[nodiscard]] std::string_view to_string(OpenMeteoCodecStatus status) noexcept;

}  // namespace enenra::weather
