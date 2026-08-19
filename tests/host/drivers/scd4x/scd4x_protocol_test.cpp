#include "scd4x_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

// Hardware-confidence coverage for SRS DRV-003 and SEC-001. This wire-parser
// test is not the mock-I2C driver coverage required by TEST-003/TEST-009.
namespace {

using aqi::sensors::scd4x::DecodeStatus;

TEST_CASE("SCD4x CRC matches the documented vector") {
  constexpr std::array<std::uint8_t, 2> bytes{0xBE, 0xEF};
  CHECK_EQ(aqi::sensors::scd4x::crc8(bytes), 0x92);
}

TEST_CASE("SCD4x decoder returns complete words") {
  constexpr std::array<std::uint8_t, 6> frame{0xBE, 0xEF, 0x92, 0x00, 0x00, 0x81};
  std::array<std::uint16_t, 2> words{};
  CHECK_EQ(aqi::sensors::scd4x::decode_words(frame, words), DecodeStatus::ok);
  CHECK_EQ(words[0], 0xBEEF);
  CHECK_EQ(words[1], 0);
}

TEST_CASE("SCD4x decoder rejects corrupt and truncated frames") {
  constexpr std::array<std::uint8_t, 3> bad_crc{0xBE, 0xEF, 0x00};
  std::array<std::uint16_t, 1> word{};
  CHECK_EQ(aqi::sensors::scd4x::decode_words(bad_crc, word), DecodeStatus::crc_mismatch);

  constexpr std::array<std::uint8_t, 2> short_frame{0xBE, 0xEF};
  CHECK_EQ(aqi::sensors::scd4x::decode_words(short_frame, word), DecodeStatus::size_mismatch);
}

TEST_CASE("SCD4x raw measurement conversion uses fixed-point output") {
  const auto measurement = aqi::sensors::scd4x::convert_measurement({
      .co2_ppm = 400,
      .temperature = 26214,
      .relative_humidity = 32768,
  });
  CHECK_EQ(measurement.co2_ppm, 400);
  CHECK_EQ(measurement.temperature_milli_celsius, 24998);
  CHECK_EQ(measurement.relative_humidity_milli_percent, 50000);
}

}  // namespace
