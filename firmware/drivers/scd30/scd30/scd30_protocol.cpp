#include "scd30_protocol.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::scd30 {
namespace {

[[nodiscard]] DecodeStatus map_decode_status(const sensirion::DecodeStatus status) noexcept {
  switch (status) {
    case sensirion::DecodeStatus::ok:
      return DecodeStatus::ok;
    case sensirion::DecodeStatus::size_mismatch:
      return DecodeStatus::size_mismatch;
    case sensirion::DecodeStatus::crc_mismatch:
      return DecodeStatus::crc_mismatch;
  }
  return DecodeStatus::invalid_value;
}

}  // namespace

DecodeStatus decode_firmware(const std::span<const std::uint8_t> frame,
                             FirmwareVersion& firmware) noexcept {
  std::uint16_t word{};
  const DecodeStatus status = decode_word(frame, word);
  if (status != DecodeStatus::ok) {
    return status;
  }
  const FirmwareVersion decoded{
      .major = static_cast<std::uint8_t>(word >> 8U),
      .minor = static_cast<std::uint8_t>(word),
  };
  if (decoded.major == 0U && decoded.minor == 0U) {
    return DecodeStatus::invalid_value;
  }
  firmware = decoded;
  return DecodeStatus::ok;
}

DecodeStatus decode_serial(const std::span<const std::uint8_t> frame,
                           SerialNumber& serial) noexcept {
  std::array<std::uint16_t, 16> words{};
  const DecodeStatus status = map_decode_status(sensirion::decode_words(frame, words));
  if (status != DecodeStatus::ok) {
    return status;
  }

  SerialNumber decoded{};
  bool terminated = false;
  for (const std::uint16_t word : words) {
    const std::array<std::uint8_t, 2> bytes{
        static_cast<std::uint8_t>(word >> 8U),
        static_cast<std::uint8_t>(word),
    };
    for (const std::uint8_t byte : bytes) {
      if (byte == 0U) {
        terminated = true;
        continue;
      }
      if (terminated || byte < 0x20U || byte > 0x7EU || decoded.length >= decoded.value.size()) {
        return DecodeStatus::invalid_value;
      }
      decoded.value[decoded.length++] = static_cast<char>(byte);
    }
  }
  if (decoded.length == 0U) {
    return DecodeStatus::invalid_value;
  }
  serial = decoded;
  return DecodeStatus::ok;
}

DecodeStatus decode_word(const std::span<const std::uint8_t> frame, std::uint16_t& value) noexcept {
  std::array<std::uint16_t, 1> words{};
  const DecodeStatus status = map_decode_status(sensirion::decode_words(frame, words));
  if (status == DecodeStatus::ok) {
    value = words[0];
  }
  return status;
}

DecodeStatus decode_data_ready(const std::span<const std::uint8_t> frame,
                               bool& data_ready) noexcept {
  std::uint16_t value{};
  const DecodeStatus status = decode_word(frame, value);
  if (status != DecodeStatus::ok) {
    return status;
  }
  if (value > 1U) {
    return DecodeStatus::invalid_value;
  }
  data_ready = value == 1U;
  return DecodeStatus::ok;
}

DecodeStatus decode_measurement(const std::span<const std::uint8_t> frame,
                                Measurement& measurement) noexcept {
  std::array<std::uint16_t, 6> words{};
  const DecodeStatus status = map_decode_status(sensirion::decode_words(frame, words));
  if (status != DecodeStatus::ok) {
    return status;
  }
  std::array<float, 3> values{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits =
        static_cast<std::uint32_t>(words[index * 2]) << 16U | words[(index * 2) + 1];
    values[index] = std::bit_cast<float>(bits);
  }
  measurement = {
      .carbon_dioxide_ppm = values[0],
      .temperature_celsius = values[1],
      .relative_humidity_percent = values[2],
  };
  return DecodeStatus::ok;
}

bool valid_measurement(const Measurement& measurement) noexcept {
  return std::isfinite(measurement.carbon_dioxide_ppm) && measurement.carbon_dioxide_ppm >= 0.0F &&
         measurement.carbon_dioxide_ppm <= 40'000.0F &&
         std::isfinite(measurement.temperature_celsius) &&
         measurement.temperature_celsius >= -40.0F && measurement.temperature_celsius <= 70.0F &&
         std::isfinite(measurement.relative_humidity_percent) &&
         measurement.relative_humidity_percent >= 0.0F &&
         measurement.relative_humidity_percent <= 100.0F;
}

}  // namespace enenra::sensors::scd30
