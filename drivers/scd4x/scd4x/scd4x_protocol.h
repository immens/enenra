#pragma once

/// @file
/// @brief Pure SCD4x wire-frame decoding and unit conversion.

#include <cstdint>
#include <span>

namespace aqi::sensors::scd4x {

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
};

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

[[nodiscard]] std::uint8_t crc8(std::span<const std::uint8_t> data) noexcept;

[[nodiscard]] DecodeStatus decode_words(std::span<const std::uint8_t> frame,
                                        std::span<std::uint16_t> words) noexcept;

[[nodiscard]] Measurement convert_measurement(RawMeasurement raw) noexcept;

}  // namespace aqi::sensors::scd4x
