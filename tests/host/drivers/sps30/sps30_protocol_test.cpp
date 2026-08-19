#include "sps30_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

#include "aqi/sensors/sensirion_i2c.h"

namespace {

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = aqi::sensors::sensirion::encode_word(words[index]);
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
  CHECK_EQ(aqi::sensors::sps30::decode_product_type(encode_text(product)),
           aqi::sensors::sps30::IdentityDecodeStatus::ok);

  std::array<std::uint8_t, 32> serial{};
  constexpr std::array<std::uint8_t, 16> serial_text{'A', 'B', 'C', 'D', '0', '1', '2', '3',
                                                     '4', '5', '6', '7', '8', '9', 'E', 'F'};
  for (std::size_t index = 0; index < serial_text.size(); ++index) {
    serial[index] = serial_text[index];
  }
  std::uint64_t decoded{};
  CHECK_EQ(aqi::sensors::sps30::decode_serial_number(encode_text(serial), decoded),
           aqi::sensors::sps30::IdentityDecodeStatus::ok);
  CHECK_EQ(decoded, 0xABCD0123456789EFULL);

  auto wrong_product = encode_text(product);
  wrong_product[1] = '1';
  wrong_product[2] = aqi::sensors::sensirion::crc8({wrong_product.data(), 2});
  CHECK_EQ(aqi::sensors::sps30::decode_product_type(wrong_product),
           aqi::sensors::sps30::IdentityDecodeStatus::unexpected_product);
  auto bad_crc = encode_text(serial);
  bad_crc[2] ^= 0xFFU;
  CHECK_EQ(aqi::sensors::sps30::decode_serial_number(bad_crc, decoded),
           aqi::sensors::sps30::IdentityDecodeStatus::crc_mismatch);
}

TEST_CASE("SPS30 float decoder preserves all ten wire values and validates physical ranges") {
  const std::array<float, 10> values{1.0F,  2.0F,  3.0F,  4.0F,   20.0F,
                                     40.0F, 60.0F, 80.0F, 100.0F, 0.5F};
  aqi::sensors::sps30::Measurement measurement{};
  CHECK_EQ(aqi::sensors::sps30::decode_measurement(measurement_frame(values), measurement),
           aqi::sensors::sensirion::DecodeStatus::ok);
  CHECK_EQ(measurement.values, values);
  CHECK(aqi::sensors::sps30::valid_measurement(measurement));

  measurement.values[4] = 3'000.1F;
  CHECK_FALSE(aqi::sensors::sps30::valid_measurement(measurement));
  measurement.values[4] = 100.0F;
  measurement.values[9] = 10.1F;
  CHECK_FALSE(aqi::sensors::sps30::valid_measurement(measurement));

  measurement.values = values;
  measurement.values[2] = 1.5F;
  CHECK_FALSE(aqi::sensors::sps30::valid_measurement(measurement));
  measurement.values = values;
  measurement.values[7] = 50.0F;
  CHECK_FALSE(aqi::sensors::sps30::valid_measurement(measurement));
}

TEST_CASE("SPS30 data-ready decoder rejects CRC corruption") {
  bool ready{};
  auto frame = encode_words(std::array<std::uint16_t, 1>{1});
  CHECK_EQ(aqi::sensors::sps30::decode_data_ready(frame, ready),
           aqi::sensors::sensirion::DecodeStatus::ok);
  CHECK(ready);
  frame[2] ^= 0x01U;
  CHECK_EQ(aqi::sensors::sps30::decode_data_ready(frame, ready),
           aqi::sensors::sensirion::DecodeStatus::crc_mismatch);
}

}  // namespace
