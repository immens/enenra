#pragma once

/// @file
/// @brief Bounded Open-Meteo Forecast request and response mapping.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/weather/forecast_protocol.h"

namespace enenra::weather {

inline constexpr WeatherProfile kOpenMeteoProfile{
    .id = "open_meteo",
    .access_profile = "free_noncommercial",
    .name = "Open-Meteo.com",
    .attribution_url = "https://open-meteo.com/",
    .credit = "Weather data by Open-Meteo.com",
    .minimum_refresh_ms = core::MonotonicTimeMs{15U} * 60U * 1'000U,
    .forecast_resolution_seconds = kWeatherHourSeconds,
    .forecast_horizon_hours = kForecastHourCount,
    .maximum_requests = 1U,
    .current_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::apparent_temperature) | field_bit(WeatherField::relative_humidity) |
        field_bit(WeatherField::dew_point) | field_bit(WeatherField::precipitation_amount) |
        field_bit(WeatherField::wind_speed) | field_bit(WeatherField::wind_direction) |
        field_bit(WeatherField::wind_gusts) | field_bit(WeatherField::visibility),
    .forecast_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::precipitation_amount) | field_bit(WeatherField::any_probability),
    .usage_notice = {},
};

[[nodiscard]] ForecastCodecStatus build_open_meteo_forecast_url(const ForecastQuery& request,
                                                                ForecastUrl& output) noexcept;
[[nodiscard]] ForecastCodecStatus parse_open_meteo_forecast(std::span<std::uint8_t> payload,
                                                            const ForecastQuery& request,
                                                            WeatherData& output) noexcept;
[[nodiscard]] const IForecastProtocol& open_meteo_protocol() noexcept;

}  // namespace enenra::weather
