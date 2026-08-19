#include "scd4x_protocol.h"

#include <array>
#include <cstdint>

// Hardware-confidence coverage for SRS DRV-003 and SEC-001. This wire-parser
// test is not the mock-I2C driver coverage required by TEST-003/TEST-009.
namespace {

using aqi::sensors::scd4x::DecodeStatus;

[[nodiscard]] bool test_documented_crc_vector() {
  constexpr std::array<std::uint8_t, 2> bytes{0xBE, 0xEF};
  return aqi::sensors::scd4x::crc8(bytes) == 0x92;
}

[[nodiscard]] bool test_word_decoder() {
  constexpr std::array<std::uint8_t, 6> frame{0xBE, 0xEF, 0x92, 0x00, 0x00, 0x81};
  std::array<std::uint16_t, 2> words{};
  return aqi::sensors::scd4x::decode_words(frame, words) == DecodeStatus::ok &&
         words[0] == 0xBEEF && words[1] == 0;
}

[[nodiscard]] bool test_decoder_rejects_bad_frames() {
  constexpr std::array<std::uint8_t, 3> bad_crc{0xBE, 0xEF, 0x00};
  std::array<std::uint16_t, 1> word{};
  if (aqi::sensors::scd4x::decode_words(bad_crc, word) != DecodeStatus::crc_mismatch) {
    return false;
  }

  constexpr std::array<std::uint8_t, 2> short_frame{0xBE, 0xEF};
  return aqi::sensors::scd4x::decode_words(short_frame, word) == DecodeStatus::size_mismatch;
}

[[nodiscard]] bool test_measurement_conversion() {
  const auto measurement = aqi::sensors::scd4x::convert_measurement({
      .co2_ppm = 400,
      .temperature = 26214,
      .relative_humidity = 32768,
  });
  return measurement.co2_ppm == 400 && measurement.temperature_milli_celsius == 24998 &&
         measurement.relative_humidity_milli_percent == 50000;
}

}  // namespace

int main() {
  return test_documented_crc_vector() && test_word_decoder() && test_decoder_rejects_bad_frames() &&
                 test_measurement_conversion()
             ? 0
             : 1;
}
