#pragma once

/// @file
/// @brief Normalized current and forecast conditions shared with presentation.

#include <cstdint>

namespace enenra::weather {

enum class WeatherCondition : std::uint8_t {
  unknown,
  clear,
  partly_cloudy,
  cloudy,
  overcast,
  fog,
  drizzle,
  rain,
  showers,
  snow,
  snow_showers,
  sleet,
  freezing_rain,
  hail,
  thunderstorm,
  haze,
  dust,
  sandstorm,
  smoke,
  smog,
};

}  // namespace enenra::weather
