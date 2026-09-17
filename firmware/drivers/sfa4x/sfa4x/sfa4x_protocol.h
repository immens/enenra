#pragma once

/// @file
/// @brief Pure SFA40 identity and measurement-frame decoding.

#include <cstdint>
#include <span>

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors::sfa4x {

inline constexpr std::uint8_t kAddress = 0x5D;
inline constexpr std::uint16_t kStartCommand = 0x00AC;
inline constexpr std::uint16_t kReadCommand = 0xC0EB;
inline constexpr std::uint16_t kStopCommand = 0x50D2;
inline constexpr std::uint16_t kSerialCommand = 0x02CE;

struct Measurement {
  float formaldehyde_ppb{};
  std::uint8_t status{};
  bool ready{};
  bool accuracy_guaranteed{};
};

/// Requires exactly three CRC-checked words and a non-zero 48-bit serial.
[[nodiscard]] core::OperationStatus decode_serial(std::span<const std::uint8_t> frame,
                                                  std::uint64_t& serial) noexcept;
/// Requires exactly four CRC-checked words; local RHT is not an ambient capability.
[[nodiscard]] core::OperationStatus decode_measurement(std::span<const std::uint8_t> frame,
                                                       Measurement& output) noexcept;

}  // namespace enenra::sensors::sfa4x
