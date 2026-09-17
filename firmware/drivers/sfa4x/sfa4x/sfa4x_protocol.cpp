#include "sfa4x_protocol.h"

#include <array>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sfa4x {
namespace {

[[nodiscard]] core::OperationStatus decode_status(const sensirion::DecodeStatus status) noexcept {
  switch (status) {
    case sensirion::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case sensirion::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case sensirion::DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
  }
  return core::OperationStatus::malformed_response;
}

}  // namespace

core::OperationStatus decode_serial(const std::span<const std::uint8_t> frame,
                                    std::uint64_t& serial) noexcept {
  std::array<std::uint16_t, 3> words{};
  const auto status = decode_status(sensirion::decode_words(frame, words));
  if (status != core::OperationStatus::ok) {
    return status;
  }
  const std::uint64_t value = (static_cast<std::uint64_t>(words[0]) << 32U) |
                              (static_cast<std::uint64_t>(words[1]) << 16U) | words[2];
  if (value == 0U) {
    return core::OperationStatus::no_match;
  }
  serial = value;
  return core::OperationStatus::ok;
}

core::OperationStatus decode_measurement(const std::span<const std::uint8_t> frame,
                                         Measurement& output) noexcept {
  std::array<std::uint16_t, 4> words{};
  const auto status = decode_status(sensirion::decode_words(frame, words));
  if (status != core::OperationStatus::ok) {
    return status;
  }
  // The fourth word is one status byte followed by one reserved zero byte.
  if ((words[3] & 0x00FFU) != 0U || (words[3] & 0xFC00U) != 0U) {
    return core::OperationStatus::malformed_response;
  }
  if (words[0] > 20'000U) {
    return core::OperationStatus::measurement_above_range;
  }
  const auto device_status = static_cast<std::uint8_t>(words[3] >> 8U);
  output = {
      .formaldehyde_ppb = static_cast<float>(words[0]) * 0.1F,
      .status = device_status,
      .ready = (device_status & 0x01U) == 0U,
      .accuracy_guaranteed = (device_status & 0x02U) == 0U && words[0] <= 2'000U,
  };
  return core::OperationStatus::ok;
}

}  // namespace enenra::sensors::sfa4x
