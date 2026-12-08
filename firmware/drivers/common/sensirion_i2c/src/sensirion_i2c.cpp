#include "enenra/sensors/sensirion_i2c.h"

#include <cstddef>

namespace enenra::sensors::sensirion {
namespace {

constexpr std::uint8_t kPolynomial = 0x31;
constexpr std::uint8_t kInitialValue = 0xFF;
constexpr std::size_t kEncodedWordSize = 3;

}  // namespace

core::OperationStatus operation_status(const DecodeStatus status) noexcept {
  switch (status) {
    case DecodeStatus::ok:
      return core::OperationStatus::ok;
    case DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
  }
  return core::OperationStatus::malformed_response;
}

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

std::array<std::uint8_t, 3> encode_word(const std::uint16_t word) noexcept {
  std::array<std::uint8_t, 3> encoded{
      static_cast<std::uint8_t>(word >> 8U),
      static_cast<std::uint8_t>(word & 0xFFU),
      0,
  };
  encoded[2] = crc8({encoded.data(), 2});
  return encoded;
}

std::array<std::uint8_t, 5> command_with_word(const CommandWithArgument value) noexcept {
  const auto argument = encode_word(value.argument);
  return {
      static_cast<std::uint8_t>(value.command >> 8U),
      static_cast<std::uint8_t>(value.command & 0xFFU),
      argument[0],
      argument[1],
      argument[2],
  };
}

}  // namespace enenra::sensors::sensirion
