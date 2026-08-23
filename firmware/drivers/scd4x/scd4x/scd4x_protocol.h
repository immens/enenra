#pragma once

/// @file
/// @brief Pure SCD4x wire-frame decoding and unit conversion.

#include <cstdint>
#include <string_view>

namespace enenra::sensors::scd4x {

enum class Variant : std::uint8_t {
  scd40,
  scd41,
  scd42,
  scd43,
  unknown,
};

[[nodiscard]] constexpr Variant variant_from_raw(const std::uint16_t raw_variant) noexcept {
  switch (raw_variant & 0xF000U) {
    case 0x0000U:
      return Variant::scd40;
    case 0x1000U:
      return Variant::scd41;
    case 0x2000U:
      return Variant::scd42;
    case 0x5000U:
      return Variant::scd43;
    default:
      return Variant::unknown;
  }
}

[[nodiscard]] constexpr std::string_view model_name(const Variant variant) noexcept {
  switch (variant) {
    case Variant::scd40:
      return "SCD40";
    case Variant::scd41:
      return "SCD41";
    case Variant::scd42:
      return "SCD42";
    case Variant::scd43:
      return "SCD43";
    case Variant::unknown:
      return "unknown";
  }
  return "unknown";
}

[[nodiscard]] constexpr std::string_view producer_id(const Variant variant) noexcept {
  switch (variant) {
    case Variant::scd40:
      return "scd40";
    case Variant::scd41:
      return "scd41";
    case Variant::scd42:
      return "scd42";
    case Variant::scd43:
      return "scd43";
    case Variant::unknown:
      return "unknown";
  }
  return "unknown";
}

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

}  // namespace enenra::sensors::scd4x
