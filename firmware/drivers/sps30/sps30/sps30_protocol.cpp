#include "sps30_protocol.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace enenra::sensors::sps30 {
namespace {

constexpr auto kProductType = std::to_array<std::uint8_t>({'0', '0', '0', '8', '0', '0', '0', '0'});
constexpr std::size_t kProductWordCount = 4;
constexpr std::size_t kSerialWordCount = 16;
constexpr std::size_t kSerialHexLength = 16;
constexpr std::size_t kWordsPerFloat = 2;

[[nodiscard]] IdentityDecodeStatus identity_status(const sensirion::DecodeStatus status) noexcept {
  if (status == sensirion::DecodeStatus::size_mismatch) {
    return IdentityDecodeStatus::size_mismatch;
  }
  if (status == sensirion::DecodeStatus::crc_mismatch) {
    return IdentityDecodeStatus::crc_mismatch;
  }
  return IdentityDecodeStatus::ok;
}

[[nodiscard]] DecodeStatus decode_status(const sensirion::DecodeStatus status) noexcept {
  switch (status) {
    case sensirion::DecodeStatus::ok:
      return DecodeStatus::ok;
    case sensirion::DecodeStatus::size_mismatch:
      return DecodeStatus::size_mismatch;
    case sensirion::DecodeStatus::crc_mismatch:
      return DecodeStatus::crc_mismatch;
  }
  return DecodeStatus::invalid_value;
}

template <std::size_t ByteCount>
[[nodiscard]] sensirion::DecodeStatus decode_ascii(
    const std::span<const std::uint8_t> frame, std::array<std::uint8_t, ByteCount>& text) noexcept {
  static_assert(ByteCount % 2 == 0);
  std::array<std::uint16_t, ByteCount / 2> words{};
  const sensirion::DecodeStatus status = sensirion::decode_words(frame, words);
  if (status != sensirion::DecodeStatus::ok) {
    return status;
  }
  for (std::size_t index = 0; index < words.size(); ++index) {
    text[index * 2] = static_cast<std::uint8_t>(words[index] >> 8U);
    text[(index * 2) + 1] = static_cast<std::uint8_t>(words[index] & 0xFFU);
  }
  return sensirion::DecodeStatus::ok;
}

[[nodiscard]] bool hex_digit(const std::uint8_t character, std::uint8_t& value) noexcept {
  if (character >= '0' && character <= '9') {
    value = static_cast<std::uint8_t>(character - '0');
    return true;
  }
  if (character >= 'A' && character <= 'F') {
    value = static_cast<std::uint8_t>(character - 'A' + 10U);
    return true;
  }
  if (character >= 'a' && character <= 'f') {
    value = static_cast<std::uint8_t>(character - 'a' + 10U);
    return true;
  }
  return false;
}

}  // namespace

IdentityDecodeStatus decode_product_type(const std::span<const std::uint8_t> frame) noexcept {
  std::array<std::uint8_t, kProductWordCount * 2> text{};
  const sensirion::DecodeStatus status = decode_ascii(frame, text);
  if (status != sensirion::DecodeStatus::ok) {
    return identity_status(status);
  }
  return text == kProductType ? IdentityDecodeStatus::ok : IdentityDecodeStatus::unexpected_product;
}

IdentityDecodeStatus decode_serial_number(const std::span<const std::uint8_t> frame,
                                          std::uint64_t& serial_number) noexcept {
  std::array<std::uint8_t, kSerialWordCount * 2> text{};
  const sensirion::DecodeStatus status = decode_ascii(frame, text);
  if (status != sensirion::DecodeStatus::ok) {
    return identity_status(status);
  }
  if (text[kSerialHexLength] != 0U) {
    return IdentityDecodeStatus::invalid_serial;
  }

  std::uint64_t decoded{};
  for (std::size_t index = 0; index < kSerialHexLength; ++index) {
    std::uint8_t digit{};
    if (!hex_digit(text[index], digit)) {
      return IdentityDecodeStatus::invalid_serial;
    }
    decoded = (decoded << 4U) | digit;
  }
  if (decoded == 0U) {
    return IdentityDecodeStatus::invalid_serial;
  }
  serial_number = decoded;
  return IdentityDecodeStatus::ok;
}

DecodeStatus decode_data_ready(const std::span<const std::uint8_t> frame,
                               bool& data_ready) noexcept {
  std::array<std::uint16_t, 1> words{};
  const sensirion::DecodeStatus status = sensirion::decode_words(frame, words);
  if (status != sensirion::DecodeStatus::ok) {
    return decode_status(status);
  }
  if (words[0] > 1U) {
    return DecodeStatus::invalid_value;
  }
  data_ready = words[0] == 1U;
  return DecodeStatus::ok;
}

DecodeStatus decode_measurement(const std::span<const std::uint8_t> frame,
                                Measurement& measurement) noexcept {
  std::array<std::uint16_t, kMeasurementValueCount * kWordsPerFloat> words{};
  const sensirion::DecodeStatus status = sensirion::decode_words(frame, words);
  if (status != sensirion::DecodeStatus::ok) {
    return decode_status(status);
  }
  for (std::size_t index = 0; index < measurement.values.size(); ++index) {
    const std::uint32_t bits = static_cast<std::uint32_t>(words[index * kWordsPerFloat]) << 16U |
                               words[(index * kWordsPerFloat) + 1];
    measurement.values[index] = std::bit_cast<float>(bits);
  }
  return DecodeStatus::ok;
}

DecodeStatus decode_device_status(const std::span<const std::uint8_t> frame,
                                  std::uint32_t& status) noexcept {
  std::array<std::uint16_t, 2> words{};
  const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
  if (decode == sensirion::DecodeStatus::ok) {
    status = static_cast<std::uint32_t>(words[0]) << 16U | words[1];
  }
  return decode_status(decode);
}

MeasurementValidationResult validate_measurement(const Measurement& measurement) noexcept {
  for (std::size_t index = 0; index < measurement.values.size(); ++index) {
    const float value = measurement.values[index];
    const std::uint32_t value_bits = std::bit_cast<std::uint32_t>(value);
    if (!std::isfinite(value)) {
      return {MeasurementValidationStatus::not_finite, static_cast<std::uint8_t>(index),
              value_bits};
    }
    if (value < 0.0F) {
      return {MeasurementValidationStatus::below_range, static_cast<std::uint8_t>(index),
              value_bits};
    }
  }
  // Both groups describe cumulative 0.3-to-upper-bound bins and therefore grow with the bound.
  for (std::size_t index = 1; index < 4; ++index) {
    if (measurement.values[index] < measurement.values[index - 1]) {
      return {MeasurementValidationStatus::inconsistent_bins, static_cast<std::uint8_t>(index),
              std::bit_cast<std::uint32_t>(measurement.values[index])};
    }
  }
  for (std::size_t index = 5; index < 9; ++index) {
    if (measurement.values[index] < measurement.values[index - 1]) {
      return {MeasurementValidationStatus::inconsistent_bins, static_cast<std::uint8_t>(index),
              std::bit_cast<std::uint32_t>(measurement.values[index])};
    }
  }
  return {};
}

std::uint16_t accuracy_not_guaranteed_mask(const Measurement& measurement) noexcept {
  std::uint16_t result{};
  for (std::size_t index = 0; index < 4; ++index) {
    if (measurement.values[index] >= 1'000.0F) {
      result |= static_cast<std::uint16_t>(1U << index);
    }
  }
  for (std::size_t index = 4; index < 9; ++index) {
    if (measurement.values[index] >= 3'000.0F) {
      result |= static_cast<std::uint16_t>(1U << index);
    }
  }
  return result;
}

}  // namespace enenra::sensors::sps30
