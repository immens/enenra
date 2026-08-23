#pragma once

/// @file
/// @brief Pure SCD30 identity, word, and float-frame decoding.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace enenra::sensors::scd30 {

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
  invalid_value,
};

struct FirmwareVersion {
  std::uint8_t major{};
  std::uint8_t minor{};
};

struct SerialNumber {
  static constexpr std::size_t kMaximumLength = 32;

  [[nodiscard]] constexpr std::string_view view() const noexcept { return {value.data(), length}; }

  std::array<char, kMaximumLength> value{};
  std::uint8_t length{};
};

struct Measurement {
  float carbon_dioxide_ppm{};
  float temperature_celsius{};
  float relative_humidity_percent{};
};

[[nodiscard]] DecodeStatus decode_firmware(std::span<const std::uint8_t> frame,
                                           FirmwareVersion& firmware) noexcept;
[[nodiscard]] DecodeStatus decode_serial(std::span<const std::uint8_t> frame,
                                         SerialNumber& serial) noexcept;
[[nodiscard]] DecodeStatus decode_word(std::span<const std::uint8_t> frame,
                                       std::uint16_t& value) noexcept;
[[nodiscard]] DecodeStatus decode_data_ready(std::span<const std::uint8_t> frame,
                                             bool& data_ready) noexcept;
[[nodiscard]] DecodeStatus decode_measurement(std::span<const std::uint8_t> frame,
                                              Measurement& measurement) noexcept;
[[nodiscard]] bool valid_measurement(const Measurement& measurement) noexcept;

}  // namespace enenra::sensors::scd30
