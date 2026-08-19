#pragma once

/// @file
/// @brief Pure SPS30 identity and float-measurement decoding.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "aqi/sensors/sensirion_i2c.h"

namespace aqi::sensors::sps30 {

inline constexpr std::size_t kMeasurementValueCount = 10;

struct Measurement {
  std::array<float, kMeasurementValueCount> values{};
};

enum class IdentityDecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
  unexpected_product,
  invalid_serial,
};

[[nodiscard]] IdentityDecodeStatus decode_product_type(
    std::span<const std::uint8_t> frame) noexcept;
[[nodiscard]] IdentityDecodeStatus decode_serial_number(std::span<const std::uint8_t> frame,
                                                        std::uint64_t& serial_number) noexcept;
[[nodiscard]] sensirion::DecodeStatus decode_data_ready(std::span<const std::uint8_t> frame,
                                                        bool& data_ready) noexcept;
[[nodiscard]] sensirion::DecodeStatus decode_measurement(std::span<const std::uint8_t> frame,
                                                         Measurement& measurement) noexcept;
[[nodiscard]] bool valid_measurement(const Measurement& measurement) noexcept;

}  // namespace aqi::sensors::sps30
