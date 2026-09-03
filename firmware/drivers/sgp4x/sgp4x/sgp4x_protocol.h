#pragma once

/// @file
/// @brief Pure SGP40/SGP41 commands and distinct identity/measurement response validation.

#include <array>
#include <cstdint>
#include <span>

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors::sgp4x {

enum class Model : std::uint8_t { sgp40, sgp41 };

inline constexpr std::uint8_t kAddress = 0x59;
inline constexpr std::uint16_t kSerialCommand = 0x3682;
inline constexpr std::uint16_t kHeaterOffCommand = 0x3615;
inline constexpr std::uint16_t kConditioningCommand = 0x2612;
inline constexpr std::uint16_t kSgp40MeasurementCommand = 0x260F;
inline constexpr std::uint16_t kSgp41MeasurementCommand = 0x2619;
inline constexpr core::MonotonicTimeMs kSampleIntervalMs = 1'000;
// Pre-transfer timestamps: 9 bus bytes at 10 kHz plus processing (50/30 ms) and rounding.
inline constexpr core::MonotonicTimeMs kSgp41ResponseDelayMs = 60;
inline constexpr core::MonotonicTimeMs kSgp40ResponseDelayMs = 40;
inline constexpr core::MonotonicTimeMs kShortCommandDelayMs = 5;

struct Compensation {
  std::uint16_t humidity{0x8000};
  std::uint16_t temperature{0x6666};
  friend constexpr bool operator==(const Compensation&, const Compensation&) = default;
};

struct RawSignals {
  std::uint16_t voc{};
  std::uint16_t nox{};
};

/// Accepts finite command-domain values; failure leaves output unchanged.
[[nodiscard]] bool encode_compensation(float temperature_celsius, float relative_humidity_percent,
                                       Compensation& output) noexcept;
[[nodiscard]] std::array<std::uint8_t, 8> measurement_command(
    std::uint16_t command, Compensation compensation = {}) noexcept;
/// Checks the one-word reply to a model-specific command, independently of sample usability.
[[nodiscard]] core::OperationStatus validate_model_response(
    std::span<const std::uint8_t> frame) noexcept;
/// Validates the exact measurement response, all CRC words, and the algorithm's raw input domain.
[[nodiscard]] core::OperationStatus decode_signals(std::span<const std::uint8_t> frame, Model model,
                                                   RawSignals& output) noexcept;
[[nodiscard]] core::OperationStatus decode_serial(std::span<const std::uint8_t> frame,
                                                  std::uint64_t& serial) noexcept;

}  // namespace enenra::sensors::sgp4x
