#include "scd30_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "enenra/sensors/sensirion_i2c.h"

namespace {

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
    frame[index * 3] = encoded[0];
    frame[(index * 3) + 1] = encoded[1];
    frame[(index * 3) + 2] = encoded[2];
  }
  return frame;
}

template <std::size_t Size>
[[nodiscard]] auto encode_text(const std::array<char, Size>& text) noexcept {
  static_assert(Size % 2 == 0);
  std::array<std::uint16_t, Size / 2> words{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    words[index] = static_cast<std::uint16_t>(static_cast<std::uint8_t>(text[index * 2])) << 8U |
                   static_cast<std::uint8_t>(text[(index * 2) + 1]);
  }
  return encode_words(words);
}

[[nodiscard]] std::array<std::uint8_t, 18> measurement_frame(const float co2,
                                                             const float temperature,
                                                             const float humidity) noexcept {
  const std::array<float, 3> values{co2, temperature, humidity};
  std::array<std::uint16_t, 6> words{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(values[index]);
    words[index * 2] = static_cast<std::uint16_t>(bits >> 16U);
    words[(index * 2) + 1] = static_cast<std::uint16_t>(bits);
  }
  return encode_words(words);
}

TEST_CASE("SCD30 decodes CRC-protected firmware and complete text serial") {
  enenra::sensors::scd30::FirmwareVersion firmware{};
  CHECK_EQ(enenra::sensors::scd30::decode_firmware(
               encode_words(std::array<std::uint16_t, 1>{0x032A}), firmware),
           enenra::sensors::scd30::DecodeStatus::ok);
  CHECK_EQ(firmware.major, 3);
  CHECK_EQ(firmware.minor, 42);

  constexpr std::array<char, 32> serial_text{'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A',
                                             'B', 'C', 'D', 'E', 'F', '0', '1', '2', '3', '4', '5',
                                             '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
  enenra::sensors::scd30::SerialNumber serial{};
  CHECK_EQ(enenra::sensors::scd30::decode_serial(encode_text(serial_text), serial),
           enenra::sensors::scd30::DecodeStatus::ok);
  CHECK_EQ(serial.view(), std::string_view{serial_text.data(), serial_text.size()});
}

TEST_CASE("SCD30 rejects malformed identity frames") {
  enenra::sensors::scd30::FirmwareVersion firmware{};
  CHECK_EQ(enenra::sensors::scd30::decode_firmware(encode_words(std::array<std::uint16_t, 1>{0}),
                                                   firmware),
           enenra::sensors::scd30::DecodeStatus::invalid_value);

  std::array<char, 32> invalid_serial{};
  invalid_serial[0] = 'A';
  invalid_serial[2] = 'B';
  enenra::sensors::scd30::SerialNumber serial{};
  CHECK_EQ(enenra::sensors::scd30::decode_serial(encode_text(invalid_serial), serial),
           enenra::sensors::scd30::DecodeStatus::invalid_value);

  auto bad_crc = encode_text(std::array<char, 32>{'A'});
  bad_crc[2] ^= 0x01U;
  CHECK_EQ(enenra::sensors::scd30::decode_serial(bad_crc, serial),
           enenra::sensors::scd30::DecodeStatus::crc_mismatch);
}

TEST_CASE("SCD30 decodes words, readiness, and big-endian float order") {
  std::uint16_t interval{};
  CHECK_EQ(
      enenra::sensors::scd30::decode_word(encode_words(std::array<std::uint16_t, 1>{2}), interval),
      enenra::sensors::scd30::DecodeStatus::ok);
  CHECK_EQ(interval, 2);

  bool ready{};
  CHECK_EQ(enenra::sensors::scd30::decode_data_ready(encode_words(std::array<std::uint16_t, 1>{1}),
                                                     ready),
           enenra::sensors::scd30::DecodeStatus::ok);
  CHECK(ready);
  CHECK_EQ(enenra::sensors::scd30::decode_data_ready(encode_words(std::array<std::uint16_t, 1>{2}),
                                                     ready),
           enenra::sensors::scd30::DecodeStatus::invalid_value);

  enenra::sensors::scd30::Measurement measurement{};
  CHECK_EQ(enenra::sensors::scd30::decode_measurement(measurement_frame(800.5F, 23.25F, 45.5F),
                                                      measurement),
           enenra::sensors::scd30::DecodeStatus::ok);
  CHECK_EQ(measurement.carbon_dioxide_ppm, 800.5F);
  CHECK_EQ(measurement.temperature_celsius, 23.25F);
  CHECK_EQ(measurement.relative_humidity_percent, 45.5F);
  CHECK(enenra::sensors::scd30::valid_measurement(measurement));
}

TEST_CASE("SCD30 enforces source domains atomically") {
  enenra::sensors::scd30::Measurement measurement{40000.0F, -40.0F, 100.0F};
  CHECK(enenra::sensors::scd30::valid_measurement(measurement));
  measurement.carbon_dioxide_ppm = 40000.1F;
  CHECK_FALSE(enenra::sensors::scd30::valid_measurement(measurement));
  measurement = {400.0F, 70.1F, 50.0F};
  CHECK_FALSE(enenra::sensors::scd30::valid_measurement(measurement));
  measurement = {400.0F, 20.0F, std::numeric_limits<float>::quiet_NaN()};
  CHECK_FALSE(enenra::sensors::scd30::valid_measurement(measurement));
}

}  // namespace
