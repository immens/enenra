#pragma once

/// @file
/// @brief Bounded DNS response builder for legacy captive-network discovery.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/network/network_profile.h"

namespace enenra::network {

inline constexpr std::size_t kMaximumCaptiveDnsQueryBytes = 512U;
inline constexpr std::size_t kMaximumCaptiveDnsResponseBytes = kMaximumCaptiveDnsQueryBytes + 16U;

enum class CaptiveDnsResponseStatus : std::uint8_t {
  response_ready,
  invalid_query,
  output_too_small,
};

/// Builds one legacy captive-DNS response without allocation.
///
/// A valid single-question IPv4 address query receives one authoritative answer containing
/// `captive_address`. Other valid single-question types receive a no-error response with no answer,
/// allowing clients to continue with IPv4 without waiting for an unanswered DNS transaction. The
/// function never forwards a query and discards additional records. `query` and `output` may refer
/// to the same storage. `response_size` is zero unless a complete response was produced.
[[nodiscard]] CaptiveDnsResponseStatus build_captive_dns_response(
    std::span<const std::uint8_t> query, const Ipv4Address& captive_address,
    std::span<std::uint8_t> output, std::size_t& response_size) noexcept;

}  // namespace enenra::network
