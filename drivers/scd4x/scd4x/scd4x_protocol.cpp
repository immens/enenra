#include "scd4x_protocol.h"

#include <cstddef>

namespace aqi::sensors::scd4x {
namespace {

constexpr std::uint8_t kPolynomial = 0x31;
constexpr std::uint8_t kInitialValue = 0xFF;
constexpr std::size_t kEncodedWordSize = 3;

}  // namespace

std::uint8_t crc8(const std::span<const std::uint8_t> data) noexcept {
  std::uint8_t checksum = kInitialValue;
  for (const std::uint8_t value : data) {
    checksum ^= value;
    for (std::uint8_t bit = 0; bit < 8; ++bit) {
      checksum = static_cast<std::uint8_t>((checksum & 0x80U) != 0U ? (checksum << 1U) ^ kPolynomial
                                                                    : checksum << 1U);
    }
  }
  return checksum;
}

DecodeStatus decode_words(const std::span<const std::uint8_t> frame,
                          const std::span<std::uint16_t> words) noexcept {
  if (frame.size() != words.size() * kEncodedWordSize) {
    return DecodeStatus::size_mismatch;
  }

  for (std::size_t word_index = 0; word_index < words.size(); ++word_index) {
    const std::size_t frame_index = word_index * kEncodedWordSize;
    const auto bytes = frame.subspan(frame_index, 2);
    if (crc8(bytes) != frame[frame_index + 2]) {
      return DecodeStatus::crc_mismatch;
    }
    words[word_index] = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(frame[frame_index]) << 8U | frame[frame_index + 1]);
  }

  return DecodeStatus::ok;
}

Measurement convert_measurement(const RawMeasurement raw) noexcept {
  const auto temperature = ((21875 * static_cast<std::int32_t>(raw.temperature)) >> 13) - 45000;
  const auto humidity = (12500 * static_cast<std::int32_t>(raw.relative_humidity)) >> 13;
  return Measurement{
      .co2_ppm = raw.co2_ppm,
      .temperature_milli_celsius = temperature,
      .relative_humidity_milli_percent = humidity,
  };
}

}  // namespace aqi::sensors::scd4x
