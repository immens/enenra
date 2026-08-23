#pragma once

/// @file
/// @brief Fixed-capacity station IPv4, SNTP, hostname, and reconnect policy.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"

namespace enenra::network {

inline constexpr std::size_t kMaximumDnsServerCount = 2;
inline constexpr std::size_t kMaximumSntpServerCount = 3;
inline constexpr std::size_t kMaximumSntpServerLength = 253;
inline constexpr std::string_view kDefaultSntpServer = "pool.ntp.org";
inline constexpr core::MonotonicTimeMs kCandidateTrialTimeoutMs = 30'000;
inline constexpr core::MonotonicTimeMs kSuccessfulHandoverMs = 120'000;

/// Self-owned, NUL-terminated text with no allocation or silent truncation.
template <std::size_t Capacity>
class BoundedNetworkText final {
 public:
  [[nodiscard]] constexpr bool assign(const std::string_view value) noexcept {
    if (value.size() > Capacity) {
      return false;
    }
    storage_ = {};
    for (std::size_t index = 0; index < value.size(); ++index) {
      storage_[index] = value[index];
    }
    length_ = static_cast<std::uint16_t>(value.size());
    return true;
  }

  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return {storage_.data(), length_};
  }
  [[nodiscard]] constexpr const char* c_str() const noexcept { return storage_.data(); }
  [[nodiscard]] constexpr std::size_t size() const noexcept { return length_; }
  [[nodiscard]] constexpr bool empty() const noexcept { return length_ == 0U; }

  friend constexpr bool operator==(const BoundedNetworkText&,
                                   const BoundedNetworkText&) noexcept = default;

 private:
  std::array<char, Capacity + 1U> storage_{};
  std::uint16_t length_{};
};

struct Ipv4Address {
  std::array<std::uint8_t, 4> octets{};

  [[nodiscard]] static constexpr Ipv4Address from_octets(const std::uint8_t first,
                                                         const std::uint8_t second,
                                                         const std::uint8_t third,
                                                         const std::uint8_t fourth) noexcept {
    return {{first, second, third, fourth}};
  }

  friend constexpr bool operator==(const Ipv4Address&, const Ipv4Address&) noexcept = default;
};

struct OptionalIpv4Address {
  Ipv4Address value{};
  bool present{};

  friend constexpr bool operator==(const OptionalIpv4Address&,
                                   const OptionalIpv4Address&) noexcept = default;
};

enum class IpAssignmentMode : std::uint8_t {
  dhcp,
  static_ipv4,
};

using DnsServerList = core::BoundedVector<Ipv4Address, kMaximumDnsServerCount>;
using SntpServerName = BoundedNetworkText<kMaximumSntpServerLength>;
using SntpServerList = core::BoundedVector<SntpServerName, kMaximumSntpServerCount>;
using DhcpSntpServerList = core::BoundedVector<Ipv4Address, kMaximumSntpServerCount>;

struct StaticIpv4Profile {
  Ipv4Address address{};
  std::uint8_t prefix_length{};
  OptionalIpv4Address gateway{};
  DnsServerList dns_servers{};
};

/// Complete non-secret IP/time part of one station-network candidate.
///
/// Wi-Fi association credentials remain a separate secret-bearing configuration field. Values
/// belonging to static addressing are ignored in DHCP mode. The profile owns all SNTP text and can
/// outlive the request or parser that populated it.
struct StationNetworkProfile {
  IpAssignmentMode assignment{IpAssignmentMode::dhcp};
  StaticIpv4Profile static_ipv4{};
  SntpServerList explicit_sntp_servers{};
};

enum class NetworkProfileStatus : std::uint8_t {
  ok,
  invalid_static_address,
  invalid_prefix_length,
  invalid_gateway,
  invalid_dns_server,
  invalid_sntp_server,
};

/// Validates the complete active static-IPv4 tuple.
[[nodiscard]] NetworkProfileStatus validate_static_ipv4_profile(
    const StaticIpv4Profile& profile) noexcept;

/// Validates one configured SNTP DNS hostname or unicast IPv4 literal.
[[nodiscard]] bool validate_sntp_server_name(std::string_view server) noexcept;

/// Validates the active addressing mode and every configured explicit SNTP endpoint.
[[nodiscard]] NetworkProfileStatus validate_network_profile(
    const StationNetworkProfile& profile) noexcept;

enum class SntpSourceTier : std::uint8_t {
  explicit_configuration,
  dhcp_option_42,
  firmware_default,
};

struct SntpSelection {
  SntpSourceTier tier{SntpSourceTier::firmware_default};
  std::span<const SntpServerName> configured_servers;
  std::span<const Ipv4Address> dhcp_servers;
  std::string_view default_server;
};

/// Selects exactly one SNTP source tier. Returned spans borrow the two input objects.
[[nodiscard]] SntpSelection select_sntp_servers(const StationNetworkProfile& profile,
                                                const DhcpSntpServerList& dhcp_servers) noexcept;

using StationHostname = BoundedNetworkText<13>;
using StationMdnsName = BoundedNetworkText<19>;

struct DeviceNetworkNames {
  StationHostname hostname{};
  StationMdnsName mdns_name{};
};

/// Derives `enenra-xxxxxx` and its `.local` name from the low 24 MAC bits.
[[nodiscard]] DeviceNetworkNames make_device_network_names(std::uint32_t mac_suffix) noexcept;

/// Returns the delay before a zero-based ordinary reconnect attempt.
/// Attempt zero is immediate; attempt six and every later attempt use 30 seconds.
[[nodiscard]] core::MonotonicTimeMs reconnect_delay_ms(std::size_t attempt) noexcept;

}  // namespace enenra::network
