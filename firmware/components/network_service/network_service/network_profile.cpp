#include "enenra/network/network_profile.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace enenra::network {
namespace {

constexpr std::array<core::MonotonicTimeMs, 7> kReconnectDelaysMs{
    0, 1'000, 2'000, 4'000, 8'000, 16'000, 30'000,
};

[[nodiscard]] constexpr std::uint32_t address_value(const Ipv4Address& address) noexcept {
  return static_cast<std::uint32_t>(address.octets[0]) << 24U |
         static_cast<std::uint32_t>(address.octets[1]) << 16U |
         static_cast<std::uint32_t>(address.octets[2]) << 8U |
         static_cast<std::uint32_t>(address.octets[3]);
}

[[nodiscard]] constexpr std::uint32_t prefix_mask(const std::uint8_t prefix_length) noexcept {
  return 0xFFFF'FFFFU << (32U - prefix_length);
}

[[nodiscard]] constexpr bool is_unicast(const Ipv4Address& address) noexcept {
  const std::uint8_t first = address.octets[0];
  return first != 0U && first != 127U && first < 224U &&
         address != Ipv4Address::from_octets(255U, 255U, 255U, 255U);
}

[[nodiscard]] constexpr bool is_host_in_prefix(const Ipv4Address& address,
                                               const std::uint8_t prefix_length) noexcept {
  const std::uint32_t value = address_value(address);
  const std::uint32_t mask = prefix_mask(prefix_length);
  const std::uint32_t host = value & ~mask;
  return host != 0U && host != ~mask;
}

[[nodiscard]] constexpr bool ascii_digit(const char character) noexcept {
  return character >= '0' && character <= '9';
}

[[nodiscard]] constexpr bool ascii_alpha(const char character) noexcept {
  return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
}

[[nodiscard]] bool parse_ipv4_literal(const std::string_view text, Ipv4Address& output) noexcept {
  std::array<std::uint8_t, 4> octets{};
  std::size_t octet_index = 0U;
  std::uint16_t value = 0U;
  std::size_t digits = 0U;

  for (std::size_t index = 0U; index <= text.size(); ++index) {
    const char character = index == text.size() ? '.' : text[index];
    if (character == '.') {
      if (digits == 0U || octet_index >= octets.size()) {
        return false;
      }
      octets[octet_index++] = static_cast<std::uint8_t>(value);
      value = 0U;
      digits = 0U;
      continue;
    }
    if (!ascii_digit(character) || digits == 3U) {
      return false;
    }
    value = static_cast<std::uint16_t>((value * 10U) + static_cast<std::uint16_t>(character - '0'));
    if (value > 255U) {
      return false;
    }
    ++digits;
  }
  if (octet_index != octets.size()) {
    return false;
  }
  output.octets = octets;
  return true;
}

[[nodiscard]] bool valid_dns_hostname(const std::string_view text) noexcept {
  if (text.empty()) {
    return false;
  }
  const std::size_t effective_size = text.back() == '.' ? text.size() - 1U : text.size();
  if (effective_size == 0U) {
    return false;
  }

  std::size_t label_start = 0U;
  for (std::size_t index = 0U; index <= effective_size; ++index) {
    if (index != effective_size && text[index] != '.') {
      const char character = text[index];
      if (!ascii_alpha(character) && !ascii_digit(character) && character != '-') {
        return false;
      }
      continue;
    }
    const std::size_t label_size = index - label_start;
    if (label_size == 0U || label_size > 63U || text[label_start] == '-' ||
        text[index - 1U] == '-') {
      return false;
    }
    label_start = index + 1U;
  }
  return true;
}

[[nodiscard]] bool valid_sntp_server(const std::string_view server) noexcept {
  Ipv4Address literal{};
  if (parse_ipv4_literal(server, literal)) {
    return is_unicast(literal);
  }
  return valid_dns_hostname(server);
}

}  // namespace

NetworkProfileStatus validate_static_ipv4_profile(const StaticIpv4Profile& profile) noexcept {
  if (!is_unicast(profile.address)) {
    return NetworkProfileStatus::invalid_static_address;
  }
  if (profile.prefix_length < 1U || profile.prefix_length > 30U) {
    return NetworkProfileStatus::invalid_prefix_length;
  }
  if (!is_host_in_prefix(profile.address, profile.prefix_length)) {
    return NetworkProfileStatus::invalid_static_address;
  }
  if (profile.gateway.present &&
      (!is_unicast(profile.gateway.value) ||
       !is_host_in_prefix(profile.gateway.value, profile.prefix_length) ||
       (address_value(profile.address) & prefix_mask(profile.prefix_length)) !=
           (address_value(profile.gateway.value) & prefix_mask(profile.prefix_length)) ||
       profile.gateway.value == profile.address)) {
    return NetworkProfileStatus::invalid_gateway;
  }
  for (const Ipv4Address& dns : profile.dns_servers.values()) {
    if (!is_unicast(dns)) {
      return NetworkProfileStatus::invalid_dns_server;
    }
  }
  return NetworkProfileStatus::ok;
}

bool validate_sntp_server_name(const std::string_view server) noexcept {
  return valid_sntp_server(server);
}

NetworkProfileStatus validate_network_profile(const StationNetworkProfile& profile) noexcept {
  if (profile.assignment == IpAssignmentMode::static_ipv4) {
    const NetworkProfileStatus static_status = validate_static_ipv4_profile(profile.static_ipv4);
    if (static_status != NetworkProfileStatus::ok) {
      return static_status;
    }
  }

  for (const SntpServerName& server : profile.explicit_sntp_servers.values()) {
    if (!validate_sntp_server_name(server.view())) {
      return NetworkProfileStatus::invalid_sntp_server;
    }
  }
  return NetworkProfileStatus::ok;
}

SntpSelection select_sntp_servers(const StationNetworkProfile& profile,
                                  const DhcpSntpServerList& dhcp_servers) noexcept {
  if (!profile.explicit_sntp_servers.empty()) {
    return {
        .tier = SntpSourceTier::explicit_configuration,
        .configured_servers = profile.explicit_sntp_servers.values(),
        .dhcp_servers = {},
        .default_server = {},
    };
  }
  if (profile.assignment == IpAssignmentMode::dhcp && !dhcp_servers.empty()) {
    return {
        .tier = SntpSourceTier::dhcp_option_42,
        .configured_servers = {},
        .dhcp_servers = dhcp_servers.values(),
        .default_server = {},
    };
  }
  return {
      .tier = SntpSourceTier::firmware_default,
      .configured_servers = {},
      .dhcp_servers = {},
      .default_server = kDefaultSntpServer,
  };
}

DeviceNetworkNames make_device_network_names(const std::uint32_t mac_suffix) noexcept {
  constexpr std::string_view prefix = "enenra-";
  constexpr std::string_view local_suffix = ".local";
  constexpr std::string_view hex = "0123456789abcdef";

  std::array<char, 13> hostname{};
  std::copy(prefix.begin(), prefix.end(), hostname.begin());
  const std::uint32_t suffix = mac_suffix & 0x00FF'FFFFU;
  for (std::size_t index = 0U; index < 6U; ++index) {
    const std::size_t shift = (5U - index) * 4U;
    hostname[prefix.size() + index] = hex[(suffix >> shift) & 0x0FU];
  }

  DeviceNetworkNames names{};
  static_cast<void>(names.hostname.assign({hostname.data(), hostname.size()}));
  std::array<char, 19> mdns{};
  std::copy(hostname.begin(), hostname.end(), mdns.begin());
  std::copy(local_suffix.begin(), local_suffix.end(), mdns.begin() + hostname.size());
  static_cast<void>(names.mdns_name.assign({mdns.data(), mdns.size()}));
  return names;
}

core::MonotonicTimeMs reconnect_delay_ms(const std::size_t attempt) noexcept {
  return attempt < kReconnectDelaysMs.size() ? kReconnectDelaysMs[attempt]
                                             : kReconnectDelaysMs.back();
}

}  // namespace enenra::network
