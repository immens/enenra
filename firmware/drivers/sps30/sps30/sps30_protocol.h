#pragma once

/// @file
/// @brief Pure SPS30 identity and float-measurement decoding.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sps30 {

inline constexpr std::size_t kMeasurementValueCount = 10;

struct Measurement {
  std::array<float, kMeasurementValueCount> values{};
};

enum class MeasurementValidationStatus : std::uint8_t {
  ok,
  not_finite,
  below_range,
  inconsistent_bins,
};

struct MeasurementValidationResult {
  MeasurementValidationStatus status{MeasurementValidationStatus::ok};
  std::uint8_t value_index{};
  std::uint32_t value_bits{};
};

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
  invalid_value,
};

inline constexpr std::uint32_t kDeviceStatusSpeedWarning = 1U << 21U;
inline constexpr std::uint32_t kDeviceStatusLaserError = 1U << 5U;
inline constexpr std::uint32_t kDeviceStatusFanError = 1U << 4U;
inline constexpr std::uint32_t kKnownDeviceFaultMask =
    kDeviceStatusSpeedWarning | kDeviceStatusLaserError | kDeviceStatusFanError;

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
[[nodiscard]] DecodeStatus decode_data_ready(std::span<const std::uint8_t> frame,
                                             bool& data_ready) noexcept;
[[nodiscard]] DecodeStatus decode_measurement(std::span<const std::uint8_t> frame,
                                              Measurement& measurement) noexcept;
[[nodiscard]] DecodeStatus decode_device_status(std::span<const std::uint8_t> frame,
                                                std::uint32_t& status) noexcept;
[[nodiscard]] MeasurementValidationResult validate_measurement(
    const Measurement& measurement) noexcept;
/// Returns one bit per output whose value is outside the range for which the
/// datasheet provides its stated measurement precision. Call after validation.
[[nodiscard]] std::uint16_t accuracy_not_guaranteed_mask(const Measurement& measurement) noexcept;

}  // namespace enenra::sensors::sps30
