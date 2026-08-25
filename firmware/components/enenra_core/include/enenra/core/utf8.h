#pragma once

/// @file
/// @brief Allocation-free validation of exact UTF-8 byte sequences.

#include <cstdint>
#include <span>

namespace enenra::core {

enum class Utf8NulPolicy : std::uint8_t {
  allow,
  reject,
};

/// Validates one complete UTF-8 byte sequence without normalization or text copying.
[[nodiscard]] bool is_valid_utf8(std::span<const std::uint8_t> value,
                                 Utf8NulPolicy nul_policy = Utf8NulPolicy::allow) noexcept;

}  // namespace enenra::core
