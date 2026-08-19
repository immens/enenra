#pragma once

/// @file
/// @brief Pure SCD4x wire-frame decoding and unit conversion.

#include <cstdint>
namespace aqi::sensors::scd4x {

struct RawMeasurement {
  std::uint16_t co2_ppm;
  std::uint16_t temperature;
  std::uint16_t relative_humidity;
};

struct Measurement {
  std::uint16_t co2_ppm;
  std::int32_t temperature_milli_celsius;
  std::int32_t relative_humidity_milli_percent;
};

[[nodiscard]] Measurement convert_measurement(RawMeasurement raw) noexcept;

}  // namespace aqi::sensors::scd4x
