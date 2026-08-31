#pragma once

/// @file
/// @brief Pure BME280/BMP280 identification, frame parsing, and compensation.

#include <cstdint>
#include <span>

namespace enenra::sensors::bme280_bmp280 {

enum class Variant : std::uint8_t {
  unknown,
  bme280,
  bmp280,
};

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  invalid_calibration,
  raw_measurement_unavailable,
  invalid_measurement,
};

struct Calibration {
  std::uint16_t t1{};
  std::int16_t t2{};
  std::int16_t t3{};
  std::uint16_t p1{};
  std::int16_t p2{};
  std::int16_t p3{};
  std::int16_t p4{};
  std::int16_t p5{};
  std::int16_t p6{};
  std::int16_t p7{};
  std::int16_t p8{};
  std::int16_t p9{};
  std::uint8_t h1{};
  std::int16_t h2{};
  std::uint8_t h3{};
  std::int16_t h4{};
  std::int16_t h5{};
  std::int8_t h6{};
};

struct RawMeasurement {
  std::uint32_t pressure{};
  std::uint32_t temperature{};
  std::uint16_t humidity{};
};

struct Measurement {
  std::int32_t temperature_centi_celsius{};
  std::uint32_t pressure_pa_x100{};
  std::uint32_t humidity_percent_x1024{};
  bool has_humidity{};
};

[[nodiscard]] Variant variant_from_chip_id(std::uint8_t chip_id) noexcept;
[[nodiscard]] DecodeStatus parse_temperature_pressure_calibration(
    std::span<const std::uint8_t> bytes, Calibration& calibration) noexcept;
[[nodiscard]] DecodeStatus parse_humidity_calibration(std::span<const std::uint8_t> bytes,
                                                      Calibration& calibration) noexcept;
[[nodiscard]] DecodeStatus parse_measurement(std::span<const std::uint8_t> bytes, Variant variant,
                                             RawMeasurement& measurement) noexcept;
[[nodiscard]] DecodeStatus compensate(const RawMeasurement& raw, const Calibration& calibration,
                                      Variant variant, Measurement& measurement) noexcept;

}  // namespace enenra::sensors::bme280_bmp280
