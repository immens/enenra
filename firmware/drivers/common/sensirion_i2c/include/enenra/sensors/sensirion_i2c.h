#pragma once

/// @file
/// @brief Shared allocation-free Sensirion I2C word framing and CRC helpers.

#include <array>
#include <cstdint>
#include <span>

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors::sensirion {

enum class DecodeStatus : std::uint8_t {
  ok,
  size_mismatch,
  crc_mismatch,
};

[[nodiscard]] core::OperationStatus operation_status(DecodeStatus status) noexcept;

struct CommandWithArgument {
  std::uint16_t command;
  std::uint16_t argument;
};

/// Returns the Sensirion CRC-8 value (polynomial 0x31, initialization 0xFF).
[[nodiscard]] std::uint8_t crc8(std::span<const std::uint8_t> data) noexcept;

/// Decodes exactly one three-byte framed word per output slot.
[[nodiscard]] DecodeStatus decode_words(std::span<const std::uint8_t> frame,
                                        std::span<std::uint16_t> words) noexcept;

/// Encodes one big-endian word followed by its CRC.
[[nodiscard]] std::array<std::uint8_t, 3> encode_word(std::uint16_t word) noexcept;

/// Encodes a big-endian command followed by one CRC-protected word.
[[nodiscard]] std::array<std::uint8_t, 5> command_with_word(CommandWithArgument value) noexcept;

/// Encodes one big-endian command without an argument.
[[nodiscard]] constexpr std::array<std::uint8_t, 2> command_bytes(
    const std::uint16_t command) noexcept {
  return {
      static_cast<std::uint8_t>(command >> 8U),
      static_cast<std::uint8_t>(command & 0xFFU),
  };
}

}  // namespace enenra::sensors::sensirion
