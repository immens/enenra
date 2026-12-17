#include "bme280_bmp280_protocol.h"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace enenra::sensors::bme280_bmp280 {
namespace {

[[nodiscard]] constexpr std::uint16_t unsigned_word(const std::uint8_t low,
                                                    const std::uint8_t high) noexcept {
  return static_cast<std::uint16_t>(static_cast<std::uint16_t>(high) << 8U | low);
}

[[nodiscard]] constexpr std::int16_t signed_word(const std::uint8_t low,
                                                 const std::uint8_t high) noexcept {
  return static_cast<std::int16_t>(unsigned_word(low, high));
}

[[nodiscard]] std::int32_t compensate_temperature(const std::uint32_t raw,
                                                  const Calibration& calibration,
                                                  std::int32_t& fine) noexcept {
  // A 20-bit sample bounds both terms below 2^21 in magnitude after scaling.
  const std::int64_t delta = static_cast<std::int64_t>(raw / 16U) - calibration.t1;
  const std::int64_t first =
      ((static_cast<std::int64_t>(raw / 8U) - 2LL * calibration.t1) * calibration.t2) / 2'048;
  const std::int64_t second = ((delta * delta / 4'096) * calibration.t3) / 16'384;
  fine = static_cast<std::int32_t>(first + second);
  const std::int32_t temperature = (fine * 5 + 128) / 256;
  return temperature;
}

[[nodiscard]] bool compensate_pressure(const std::uint32_t raw, const Calibration& calibration,
                                       const std::int32_t fine,
                                       std::uint32_t& pressure_pa_x100) noexcept {
  std::int64_t first = static_cast<std::int64_t>(fine) - 128'000;
  std::int64_t second = first * first * static_cast<std::int64_t>(calibration.p6);
  second += first * static_cast<std::int64_t>(calibration.p5) * 131'072;
  second += static_cast<std::int64_t>(calibration.p4) * 34'359'738'368LL;
  first = ((first * first * static_cast<std::int64_t>(calibration.p3)) / 256) +
          (first * static_cast<std::int64_t>(calibration.p2) * 4'096);
  // Even with a plausible temperature, corrupt pressure trims can exceed 64 bits.
  if (__builtin_mul_overflow(140'737'488'355'328LL + first, calibration.p1, &first)) {
    return false;
  }
  first /= 8'589'934'592LL;
  if (first == 0) {
    return false;
  }

  std::int64_t pressure = 1'048'576 - static_cast<std::int64_t>(raw);
  if (__builtin_mul_overflow((pressure * 2'147'483'648LL) - second, 3'125, &pressure)) {
    return false;
  }
  pressure /= first;
  const std::int64_t scaled = pressure / 8'192;
  if (__builtin_mul_overflow(calibration.p9 * scaled, scaled, &first) ||
      __builtin_mul_overflow(calibration.p8, pressure, &second)) {
    return false;
  }
  first /= 33'554'432;
  second /= 524'288;
  pressure = ((pressure + first + second) / 256) + (static_cast<std::int64_t>(calibration.p7) * 16);
  pressure = ((pressure / 2) * 100) / 128;
  if (pressure < 0 || pressure > std::numeric_limits<std::uint32_t>::max()) {
    return false;
  }
  pressure_pa_x100 = static_cast<std::uint32_t>(pressure);
  return true;
}

[[nodiscard]] std::uint32_t compensate_humidity(const std::uint16_t raw,
                                                const Calibration& calibration,
                                                const std::int32_t fine) noexcept {
  std::int64_t first = fine - 76'800;
  std::int64_t second = static_cast<std::int64_t>(raw) * 16'384;
  std::int64_t third = static_cast<std::int64_t>(calibration.h4) * 1'048'576;
  std::int64_t fourth = static_cast<std::int64_t>(calibration.h5) * first;
  std::int64_t fifth = ((second - third - fourth) + 16'384) / 32'768;
  second = (first * static_cast<std::int64_t>(calibration.h6)) / 1'024;
  third = (first * static_cast<std::int64_t>(calibration.h3)) / 2'048;
  fourth = ((second * (third + 32'768)) / 1'024) + 2'097'152;
  second = ((fourth * static_cast<std::int64_t>(calibration.h2)) + 8'192) / 16'384;
  third = fifth * second;
  fourth = ((third / 32'768) * (third / 32'768)) / 128;
  fifth = third - ((fourth * static_cast<std::int64_t>(calibration.h1)) / 16);
  if (fifth < 0) {
    fifth = 0;
  } else if (fifth > 419'430'400) {
    fifth = 419'430'400;
  }
  const std::uint32_t humidity = static_cast<std::uint32_t>(fifth / 4'096);
  return humidity > 102'400U ? 102'400U : humidity;
}

}  // namespace

Variant variant_from_chip_id(const std::uint8_t chip_id) noexcept {
  if (chip_id == 0x60U) {
    return Variant::bme280;
  }
  if (chip_id == 0x56U || chip_id == 0x57U || chip_id == 0x58U) {
    return Variant::bmp280;
  }
  return Variant::unknown;
}

DecodeStatus parse_temperature_pressure_calibration(const std::span<const std::uint8_t> bytes,
                                                    Calibration& calibration) noexcept {
  if (bytes.size() != 26U) {
    return DecodeStatus::size_mismatch;
  }
  calibration.t1 = unsigned_word(bytes[0], bytes[1]);
  calibration.t2 = signed_word(bytes[2], bytes[3]);
  calibration.t3 = signed_word(bytes[4], bytes[5]);
  calibration.p1 = unsigned_word(bytes[6], bytes[7]);
  calibration.p2 = signed_word(bytes[8], bytes[9]);
  calibration.p3 = signed_word(bytes[10], bytes[11]);
  calibration.p4 = signed_word(bytes[12], bytes[13]);
  calibration.p5 = signed_word(bytes[14], bytes[15]);
  calibration.p6 = signed_word(bytes[16], bytes[17]);
  calibration.p7 = signed_word(bytes[18], bytes[19]);
  calibration.p8 = signed_word(bytes[20], bytes[21]);
  calibration.p9 = signed_word(bytes[22], bytes[23]);
  calibration.h1 = bytes[25];
  return calibration.t1 == 0U || calibration.p1 == 0U ? DecodeStatus::invalid_calibration
                                                      : DecodeStatus::ok;
}

DecodeStatus parse_humidity_calibration(const std::span<const std::uint8_t> bytes,
                                        Calibration& calibration) noexcept {
  if (bytes.size() != 7U) {
    return DecodeStatus::size_mismatch;
  }
  calibration.h2 = signed_word(bytes[0], bytes[1]);
  calibration.h3 = bytes[2];
  calibration.h4 = static_cast<std::int16_t>(
      (static_cast<std::int16_t>(static_cast<std::int8_t>(bytes[3])) * 16) +
      static_cast<std::int16_t>(bytes[4] & 0x0FU));
  calibration.h5 = static_cast<std::int16_t>(
      (static_cast<std::int16_t>(static_cast<std::int8_t>(bytes[5])) * 16) +
      static_cast<std::int16_t>(bytes[4] >> 4U));
  calibration.h6 = static_cast<std::int8_t>(bytes[6]);
  return DecodeStatus::ok;
}

DecodeStatus parse_measurement(const std::span<const std::uint8_t> bytes, const Variant variant,
                               RawMeasurement& measurement) noexcept {
  const std::size_t expected_size = variant == Variant::bme280 ? 8U : 6U;
  if (variant == Variant::unknown || bytes.size() != expected_size) {
    return DecodeStatus::size_mismatch;
  }
  measurement.pressure = static_cast<std::uint32_t>(bytes[0]) << 12U |
                         static_cast<std::uint32_t>(bytes[1]) << 4U | bytes[2] >> 4U;
  measurement.temperature = static_cast<std::uint32_t>(bytes[3]) << 12U |
                            static_cast<std::uint32_t>(bytes[4]) << 4U | bytes[5] >> 4U;
  measurement.humidity =
      variant == Variant::bme280
          ? static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[6]) << 8U | bytes[7])
          : 0U;
  return DecodeStatus::ok;
}

DecodeStatus compensate(const RawMeasurement& raw, const Calibration& calibration,
                        const Variant variant, Measurement& measurement) noexcept {
  if (variant == Variant::unknown || calibration.t1 == 0U || calibration.p1 == 0U) {
    return DecodeStatus::invalid_calibration;
  }
  if (raw.temperature > 0xFFFFFU || raw.pressure > 0xFFFFFU) {
    return DecodeStatus::invalid_measurement;
  }
  std::int32_t fine{};
  const std::int32_t temperature = compensate_temperature(raw.temperature, calibration, fine);
  std::uint32_t pressure{};
  if (temperature < -4'000 || temperature > 8'500 ||
      !compensate_pressure(raw.pressure, calibration, fine, pressure) || pressure < 3'000'000U ||
      pressure > 11'000'000U) {
    return DecodeStatus::invalid_measurement;
  }
  measurement.temperature_centi_celsius = temperature;
  measurement.pressure_pa_x100 = pressure;
  measurement.has_humidity = variant == Variant::bme280;
  measurement.humidity_percent_x1024 =
      measurement.has_humidity ? compensate_humidity(raw.humidity, calibration, fine) : 0U;
  return DecodeStatus::ok;
}

}  // namespace enenra::sensors::bme280_bmp280
