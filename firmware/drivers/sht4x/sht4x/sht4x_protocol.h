#pragma once

/// @file
/// @brief Pure SHT4x serial and measurement decoding.

#include <cstdint>
#include <span>

namespace enenra::sensors::sht4x {

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
  zero_serial,
};

enum AccuracyCaveat : std::uint8_t {
  no_caveat = 0,
  temperature_outside_specified_range = 1U << 0U,
  humidity_cropped = 1U << 1U,
};

struct Measurement {
  float temperature_celsius{};
  float relative_humidity_percent{};
  std::uint8_t accuracy_caveats{};
};

[[nodiscard]] DecodeStatus decode_serial(std::span<const std::uint8_t> frame,
                                         std::uint32_t& serial) noexcept;
[[nodiscard]] DecodeStatus decode_measurement(std::span<const std::uint8_t> frame,
                                              Measurement& measurement) noexcept;

}  // namespace enenra::sensors::sht4x
