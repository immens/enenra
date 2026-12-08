#pragma once

/// @file
/// @brief Allocation-free IEEE CRC-32 used by project-owned persisted records.

#include <cstdint>
#include <span>

namespace enenra::core {

/// Computes reflected CRC-32/ISO-HDLC (polynomial 0x04C11DB7, init/xorout 0xFFFFFFFF).
[[nodiscard]] std::uint32_t crc32_ieee(std::span<const std::uint8_t> bytes) noexcept;

/// Checks the little-endian CRC-32 stored after the record payload.
[[nodiscard]] bool has_valid_trailing_crc32(std::span<const std::uint8_t> bytes) noexcept;

}  // namespace enenra::core
