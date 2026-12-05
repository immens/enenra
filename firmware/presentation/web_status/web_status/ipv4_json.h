#pragma once

/// @file
/// @brief Shared bounded IPv4 string encoding for Web API projections.

#include <array>
#include <cstddef>
#include <cstdio>

#include "enenra/json/json.h"
#include "enenra/network/network_profile.h"

namespace enenra::web {

[[nodiscard]] inline bool append_ipv4(json::Writer& writer,
                                      const network::Ipv4Address& address) noexcept {
  std::array<char, 16> encoded{};
  const int length = std::snprintf(
      encoded.data(), encoded.size(), "%u.%u.%u.%u", static_cast<unsigned>(address.octets[0]),
      static_cast<unsigned>(address.octets[1]), static_cast<unsigned>(address.octets[2]),
      static_cast<unsigned>(address.octets[3]));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         writer.quoted({encoded.data(), static_cast<std::size_t>(length)});
}

}  // namespace enenra::web
