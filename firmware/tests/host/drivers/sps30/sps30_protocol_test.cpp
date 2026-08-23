#include "sps30_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"

namespace {

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
    frame[index * 3] = encoded[0];
    frame[index * 3 + 1] = encoded[1];
    frame[index * 3 + 2] = encoded[2];
  }
  return frame;
}

template <std::size_t Size>
[[nodiscard]] auto encode_text(const std::array<std::uint8_t, Size>& text) noexcept {
  static_assert(Size % 2 == 0);
  std::array<std::uint16_t, Size / 2> words{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    words[index] = static_cast<std::uint16_t>(text[index * 2]) << 8U | text[index * 2 + 1];
  }
  return encode_words(words);
}

[[nodiscard]] std::array<std::uint8_t, 60> measurement_frame(
    const std::array<float, 10>& values) noexcept {
  std::array<std::uint16_t, 20> words{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(values[index]);
    words[index * 2] = static_cast<std::uint16_t>(bits >> 16U);
    words[index * 2 + 1] = static_cast<std::uint16_t>(bits);
  }
  return encode_words(words);
}

TEST_CASE("SPS30 identity decoder requires exact product and hexadecimal serial") {
  constexpr std::array<std::uint8_t, 8> product{'0', '0', '0', '8', '0', '0', '0', '0'};
  CHECK_EQ(enenra::sensors::sps30::decode_product_type(encode_text(product)),
           enenra::sensors::sps30::IdentityDecodeStatus::ok);

  std::array<std::uint8_t, 32> serial{};
  constexpr std::array<std::uint8_t, 16> serial_text{'A', 'B', 'C', 'D', '0', '1', '2', '3',
                                                     '4', '5', '6', '7', '8', '9', 'E', 'F'};
  for (std::size_t index = 0; index < serial_text.size(); ++index) {
    serial[index] = serial_text[index];
  }
  std::uint64_t decoded{};
  CHECK_EQ(enenra::sensors::sps30::decode_serial_number(encode_text(serial), decoded),
           enenra::sensors::sps30::IdentityDecodeStatus::ok);
  CHECK_EQ(decoded, 0xABCD0123456789EFULL);

  auto wrong_product = encode_text(product);
  wrong_product[1] = '1';
  wrong_product[2] = enenra::sensors::sensirion::crc8({wrong_product.data(), 2});
  CHECK_EQ(enenra::sensors::sps30::decode_product_type(wrong_product),
           enenra::sensors::sps30::IdentityDecodeStatus::unexpected_product);
  auto bad_crc = encode_text(serial);
  bad_crc[2] ^= 0xFFU;
  CHECK_EQ(enenra::sensors::sps30::decode_serial_number(bad_crc, decoded),
           enenra::sensors::sps30::IdentityDecodeStatus::crc_mismatch);
}

TEST_CASE("SPS30 float decoder separates admissibility from guaranteed accuracy") {
  const std::array<float, 10> values{1.0F,  2.0F,  3.0F,  4.0F,   20.0F,
                                     40.0F, 60.0F, 80.0F, 100.0F, 0.5F};
  enenra::sensors::sps30::Measurement measurement{};
  CHECK_EQ(enenra::sensors::sps30::decode_measurement(measurement_frame(values), measurement),
           enenra::sensors::sps30::DecodeStatus::ok);
  CHECK_EQ(measurement.values, values);
  auto validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::ok);
  CHECK_EQ(enenra::sensors::sps30::accuracy_not_guaranteed_mask(measurement), 0U);

  measurement.values = {1'000.0F, 1'001.0F, 1'002.0F, 1'003.0F, 20.0F,
                        40.0F,    60.0F,    80.0F,    100.0F,   0.5F};
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::ok);
  CHECK_EQ(enenra::sensors::sps30::accuracy_not_guaranteed_mask(measurement), 0x000FU);

  measurement.values = {1.0F,     2.0F,     3.0F,     4.0F,     3'000.0F,
                        3'001.0F, 3'002.0F, 3'003.0F, 3'004.0F, 0.5F};
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::ok);
  CHECK_EQ(enenra::sensors::sps30::accuracy_not_guaranteed_mask(measurement), 0x01F0U);

  measurement.values = values;
  measurement.values[1] = -0.1F;
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::below_range);
  CHECK_EQ(validation.value_index, 1);
  CHECK_EQ(validation.value_bits, std::bit_cast<std::uint32_t>(-0.1F));

  measurement.values = values;
  measurement.values[6] = std::numeric_limits<float>::quiet_NaN();
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::not_finite);
  CHECK_EQ(validation.value_index, 6);
  CHECK_EQ(validation.value_bits, std::bit_cast<std::uint32_t>(measurement.values[6]));

  measurement.values = values;
  measurement.values[9] = 100.0F;
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status, enenra::sensors::sps30::MeasurementValidationStatus::ok);
  CHECK_EQ(enenra::sensors::sps30::accuracy_not_guaranteed_mask(measurement), 0U);

  measurement.values = values;
  measurement.values[2] = 1.5F;
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status,
           enenra::sensors::sps30::MeasurementValidationStatus::inconsistent_bins);
  CHECK_EQ(validation.value_index, 2);
  CHECK_EQ(validation.value_bits, std::bit_cast<std::uint32_t>(1.5F));
  measurement.values = values;
  measurement.values[7] = 50.0F;
  validation = enenra::sensors::sps30::validate_measurement(measurement);
  CHECK_EQ(validation.status,
           enenra::sensors::sps30::MeasurementValidationStatus::inconsistent_bins);
  CHECK_EQ(validation.value_index, 7);
  CHECK_EQ(validation.value_bits, std::bit_cast<std::uint32_t>(50.0F));
}

TEST_CASE("SPS30 data-ready decoder rejects CRC corruption") {
  bool ready{};
  auto frame = encode_words(std::array<std::uint16_t, 1>{1});
  CHECK_EQ(enenra::sensors::sps30::decode_data_ready(frame, ready),
           enenra::sensors::sps30::DecodeStatus::ok);
  CHECK(ready);
  frame[2] ^= 0x01U;
  CHECK_EQ(enenra::sensors::sps30::decode_data_ready(frame, ready),
           enenra::sensors::sps30::DecodeStatus::crc_mismatch);

  frame = encode_words(std::array<std::uint16_t, 1>{2});
  CHECK_EQ(enenra::sensors::sps30::decode_data_ready(frame, ready),
           enenra::sensors::sps30::DecodeStatus::invalid_value);
}

TEST_CASE("SPS30 device status decoder preserves the complete CRC-protected register") {
  constexpr std::uint32_t raw_status = enenra::sensors::sps30::kDeviceStatusSpeedWarning |
                                       enenra::sensors::sps30::kDeviceStatusFanError;
  const auto frame = encode_words(std::array<std::uint16_t, 2>{
      static_cast<std::uint16_t>(raw_status >> 16U), static_cast<std::uint16_t>(raw_status)});
  std::uint32_t decoded{};
  CHECK_EQ(enenra::sensors::sps30::decode_device_status(frame, decoded),
           enenra::sensors::sps30::DecodeStatus::ok);
  CHECK_EQ(decoded, raw_status);
  auto bad_crc = frame;
  bad_crc[5] ^= 0x01U;
  CHECK_EQ(enenra::sensors::sps30::decode_device_status(bad_crc, decoded),
           enenra::sensors::sps30::DecodeStatus::crc_mismatch);
}

}  // namespace
