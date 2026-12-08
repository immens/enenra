#include "enenra/sensors/sensirion_i2c.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

namespace {

using enenra::sensors::sensirion::DecodeStatus;

TEST_CASE("Sensirion frame errors retain their driver status") {
  using enenra::core::OperationStatus;
  using enenra::sensors::sensirion::operation_status;
  CHECK_EQ(operation_status(DecodeStatus::ok), OperationStatus::ok);
  CHECK_EQ(operation_status(DecodeStatus::size_mismatch), OperationStatus::response_size_mismatch);
  CHECK_EQ(operation_status(DecodeStatus::crc_mismatch), OperationStatus::checksum_mismatch);
}

TEST_CASE("Sensirion CRC matches the documented vector") {
  constexpr std::array<std::uint8_t, 2> bytes{0xBE, 0xEF};
  CHECK_EQ(enenra::sensors::sensirion::crc8(bytes), 0x92);
}

TEST_CASE("Sensirion word codec returns complete CRC-protected words") {
  constexpr std::array<std::uint8_t, 6> frame{0xBE, 0xEF, 0x92, 0x00, 0x00, 0x81};
  std::array<std::uint16_t, 2> words{};
  CHECK_EQ(enenra::sensors::sensirion::decode_words(frame, words), DecodeStatus::ok);
  CHECK_EQ(words[0], 0xBEEF);
  CHECK_EQ(words[1], 0);

  const auto encoded = enenra::sensors::sensirion::encode_word(0xBEEF);
  CHECK_EQ(encoded[0], 0xBE);
  CHECK_EQ(encoded[1], 0xEF);
  CHECK_EQ(encoded[2], 0x92);

  const auto command = enenra::sensors::sensirion::command_with_word({0x2061, 0xBEEF});
  CHECK_EQ(command[0], 0x20);
  CHECK_EQ(command[1], 0x61);
  CHECK_EQ(command[2], 0xBE);
  CHECK_EQ(command[3], 0xEF);
  CHECK_EQ(command[4], 0x92);
}

TEST_CASE("Sensirion decoder rejects corrupt and truncated frames") {
  constexpr std::array<std::uint8_t, 3> bad_crc{0xBE, 0xEF, 0x00};
  std::array<std::uint16_t, 1> word{};
  CHECK_EQ(enenra::sensors::sensirion::decode_words(bad_crc, word), DecodeStatus::crc_mismatch);

  constexpr std::array<std::uint8_t, 2> short_frame{0xBE, 0xEF};
  CHECK_EQ(enenra::sensors::sensirion::decode_words(short_frame, word),
           DecodeStatus::size_mismatch);
}

}  // namespace
