#include "sht4x_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

#include "enenra/sensors/sensirion_i2c.h"

namespace {

[[nodiscard]] std::array<std::uint8_t, 6> frame(const std::uint16_t first,
                                                const std::uint16_t second) {
  const auto first_word = enenra::sensors::sensirion::encode_word(first);
  const auto second_word = enenra::sensors::sensirion::encode_word(second);
  return {first_word[0],  first_word[1],  first_word[2],
          second_word[0], second_word[1], second_word[2]};
}

}  // namespace

TEST_CASE("SHT4x serial decoding retains the complete CRC-protected value") {
  std::uint32_t serial{};
  CHECK_EQ(enenra::sensors::sht4x::decode_serial(frame(0x1234, 0xABCD), serial),
           enenra::sensors::sht4x::DecodeStatus::ok);
  CHECK_EQ(serial, 0x1234ABCDU);
  CHECK_EQ(enenra::sensors::sht4x::decode_serial(frame(0, 0), serial),
           enenra::sensors::sht4x::DecodeStatus::zero_serial);
}

TEST_CASE("SHT4x measurement conversion follows the manufacturer equations") {
  enenra::sensors::sht4x::Measurement measurement{};
  CHECK_EQ(enenra::sensors::sht4x::decode_measurement(frame(26'214, 29'360), measurement),
           enenra::sensors::sht4x::DecodeStatus::ok);
  CHECK(measurement.temperature_celsius > 24.99F);
  CHECK(measurement.temperature_celsius < 25.01F);
  CHECK(measurement.relative_humidity_percent > 49.99F);
  CHECK(measurement.relative_humidity_percent < 50.01F);
  CHECK_EQ(measurement.accuracy_caveats, enenra::sensors::sht4x::no_caveat);
}

TEST_CASE("SHT4x conversion crops humidity and preserves accuracy caveats") {
  enenra::sensors::sht4x::Measurement low{};
  CHECK_EQ(enenra::sensors::sht4x::decode_measurement(frame(0, 0), low),
           enenra::sensors::sht4x::DecodeStatus::ok);
  CHECK_EQ(low.temperature_celsius, -45.0F);
  CHECK_EQ(low.relative_humidity_percent, 0.0F);
  CHECK((low.accuracy_caveats & enenra::sensors::sht4x::temperature_outside_specified_range) != 0U);
  CHECK((low.accuracy_caveats & enenra::sensors::sht4x::humidity_cropped) != 0U);

  enenra::sensors::sht4x::Measurement high{};
  CHECK_EQ(enenra::sensors::sht4x::decode_measurement(frame(0xFFFF, 0xFFFF), high),
           enenra::sensors::sht4x::DecodeStatus::ok);
  CHECK_EQ(high.temperature_celsius, 130.0F);
  CHECK_EQ(high.relative_humidity_percent, 100.0F);
}

TEST_CASE("SHT4x decoder rejects response size and either-word CRC failure") {
  enenra::sensors::sht4x::Measurement measurement{};
  const std::array<std::uint8_t, 5> short_frame{};
  CHECK_EQ(enenra::sensors::sht4x::decode_measurement(short_frame, measurement),
           enenra::sensors::sht4x::DecodeStatus::size_mismatch);

  auto corrupt = frame(26'214, 29'360);
  corrupt[5] ^= 0x01U;
  CHECK_EQ(enenra::sensors::sht4x::decode_measurement(corrupt, measurement),
           enenra::sensors::sht4x::DecodeStatus::crc_mismatch);
}
