#include "sht4x_protocol.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sht4x {
namespace {

[[nodiscard]] DecodeStatus decode_words(const std::span<const std::uint8_t> frame,
                                        std::array<std::uint16_t, 2>& words) noexcept {
  switch (sensirion::decode_words(frame, words)) {
    case sensirion::DecodeStatus::ok:
      return DecodeStatus::ok;
    case sensirion::DecodeStatus::size_mismatch:
      return DecodeStatus::size_mismatch;
    case sensirion::DecodeStatus::crc_mismatch:
      return DecodeStatus::crc_mismatch;
  }
  return DecodeStatus::crc_mismatch;
}

}  // namespace

DecodeStatus decode_serial(const std::span<const std::uint8_t> frame,
                           std::uint32_t& serial) noexcept {
  std::array<std::uint16_t, 2> words{};
  const DecodeStatus status = decode_words(frame, words);
  if (status != DecodeStatus::ok) {
    return status;
  }
  serial = static_cast<std::uint32_t>(words[0]) << 16U | words[1];
  return serial == 0U ? DecodeStatus::zero_serial : DecodeStatus::ok;
}

DecodeStatus decode_measurement(const std::span<const std::uint8_t> frame,
                                Measurement& measurement) noexcept {
  std::array<std::uint16_t, 2> words{};
  const DecodeStatus status = decode_words(frame, words);
  if (status != DecodeStatus::ok) {
    return status;
  }

  const float temperature = -45.0F + (175.0F * static_cast<float>(words[0]) / 65'535.0F);
  const float humidity = -6.0F + (125.0F * static_cast<float>(words[1]) / 65'535.0F);
  measurement = {
      .temperature_celsius = temperature,
      .relative_humidity_percent = std::clamp(humidity, 0.0F, 100.0F),
      .accuracy_caveats = static_cast<std::uint8_t>(
          (temperature < -40.0F || temperature > 125.0F ? temperature_outside_specified_range
                                                        : no_caveat) |
          (humidity < 0.0F || humidity > 100.0F ? humidity_cropped : no_caveat)),
  };
  return DecodeStatus::ok;
}

}  // namespace enenra::sensors::sht4x
