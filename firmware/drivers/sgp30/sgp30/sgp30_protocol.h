#pragma once

/// @file
/// @brief Pure SGP30 measurement and absolute-humidity value conversion.

#include <cstdint>
#include <span>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sgp30 {

struct Measurement {
  std::uint16_t equivalent_co2_ppm{};
  std::uint16_t total_voc_ppb{};
};

enum class HumidityEncodingStatus : std::uint8_t {
  ok,
  out_of_range,
};

[[nodiscard]] sensirion::DecodeStatus decode_measurement(std::span<const std::uint8_t> frame,
                                                         Measurement& measurement) noexcept;

/// Converts g/m3 to the SGP30 unsigned 8.8 command representation.
[[nodiscard]] HumidityEncodingStatus encode_absolute_humidity(float grams_per_cubic_metre,
                                                              std::uint16_t& word) noexcept;

}  // namespace enenra::sensors::sgp30
