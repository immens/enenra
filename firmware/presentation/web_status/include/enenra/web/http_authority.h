#pragma once

/// @file
/// @brief Canonical IPv4/device-name HTTP authority checks for the local Web boundary.

#include <cstdint>
#include <string_view>

namespace enenra::web {

/// Actual endpoint identity, derived from the receiving socket and immutable device hostname.
struct HttpEndpoint {
  std::string_view hostname;
  std::string_view local_ipv4;
  std::uint16_t port{80U};
};

/// No allocation/DNS lookup. Accepts the actual socket address or device hostname[.local], with
/// case-insensitive DNS, one final DNS dot, and the actual listening port (omitted means HTTP/80).
[[nodiscard]] bool device_http_authority(std::string_view authority,
                                         HttpEndpoint endpoint) noexcept;
/// Permits a valid Host on the STA socket for a public unicast peer outside its subnet.
/// Socket addresses and subnet mask are in host byte order. A zero mask rejects the exception.
[[nodiscard]] bool forwarded_http_authority(std::string_view authority, std::uint32_t station_ipv4,
                                            std::uint32_t subnet_mask,
                                            std::uint32_t peer_ipv4) noexcept;
/// Same-origin comparison normalizes an explicit HTTP/80 and DNS case/final dot, never aliases.
[[nodiscard]] bool same_http_authority(std::string_view first, std::string_view second) noexcept;

}  // namespace enenra::web
