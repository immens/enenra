#include "sgp4x_protocol.h"

#include <cmath>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sgp4x {
namespace {

core::OperationStatus decode_status(const sensirion::DecodeStatus status) noexcept {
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

bool encode_compensation(const float temperature_celsius, const float relative_humidity_percent,
                         Compensation& output) noexcept {
  if (!std::isfinite(temperature_celsius) || !std::isfinite(relative_humidity_percent) ||
      temperature_celsius < -45.0F || temperature_celsius > 130.0F ||
      relative_humidity_percent < 0.0F || relative_humidity_percent > 100.0F) {
    return false;
  }
  output = {
      .humidity =
          static_cast<std::uint16_t>(std::lround(relative_humidity_percent * 65'535.0F / 100.0F)),
      .temperature = static_cast<std::uint16_t>(
          std::lround((temperature_celsius + 45.0F) * 65'535.0F / 175.0F)),
  };
  return true;
}

std::array<std::uint8_t, 8> measurement_command(const std::uint16_t command,
                                                const Compensation compensation) noexcept {
  const auto prefix = sensirion::command_bytes(command);
  const auto humidity = sensirion::encode_word(compensation.humidity);
  const auto temperature = sensirion::encode_word(compensation.temperature);
  return {prefix[0],   prefix[1],      humidity[0],    humidity[1],
          humidity[2], temperature[0], temperature[1], temperature[2]};
}

core::OperationStatus validate_model_response(const std::span<const std::uint8_t> frame) noexcept {
  std::array<std::uint16_t, 1> words{};
  return decode_status(sensirion::decode_words(frame, words));
}

core::OperationStatus decode_signals(const std::span<const std::uint8_t> frame, const Model model,
                                     RawSignals& output) noexcept {
  std::array<std::uint16_t, 2> words{};
  const auto count = model == Model::sgp41 ? 2U : 1U;
  const auto status = decode_status(sensirion::decode_words(frame, std::span(words).first(count)));
  if (status != core::OperationStatus::ok) {
    return status;
  }
  for (std::size_t i = 0; i < count; ++i) {
    // Upstream process() otherwise reuses its previous raw sample and advances the estimator.
    if (words[i] == 0U || words[i] >= 65'000U) {
      return core::OperationStatus::invalid_measurement;
    }
  }
  output = {.voc = words[0], .nox = words[1]};
  return core::OperationStatus::ok;
}

core::OperationStatus decode_serial(const std::span<const std::uint8_t> frame,
                                    std::uint64_t& serial) noexcept {
  std::array<std::uint16_t, 3> words{};
  const auto status = decode_status(sensirion::decode_words(frame, words));
  if (status != core::OperationStatus::ok) {
    return status;
  }
  const auto value = (static_cast<std::uint64_t>(words[0]) << 32U) |
                     (static_cast<std::uint64_t>(words[1]) << 16U) | words[2];
  if (value == 0U) {
    return core::OperationStatus::no_match;
  }
  serial = value;
  return core::OperationStatus::ok;
}

}  // namespace enenra::sensors::sgp4x
