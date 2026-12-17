#pragma once

/// @file
/// @brief Decimal IPv4 parsing shared by endpoint settings and typed addresses.

#include <array>
#include <cstdint>
#include <string_view>

namespace enenra::core {

/// Hostnames retain their original spelling. Numeric hosts must be complete decimal IPv4.
struct HostAddress {
  std::array<std::uint8_t, 4> octets{};
  std::array<char, 15> decimal{};
  std::uint8_t size{};
  bool numeric{};

  [[nodiscard]] std::string_view normalized(std::string_view original) const noexcept {
    return numeric ? std::string_view{decimal.data(), size} : original;
  }
};

/// Reject malformed numeric hosts instead of letting lwIP reinterpret them as short addresses.
/// The caller validates DNS names against its own service policy.
[[nodiscard]] bool parse_host_address(std::string_view text, HostAddress& output) noexcept;

}  // namespace enenra::core
