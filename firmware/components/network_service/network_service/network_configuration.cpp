#include "enenra/network/network_configuration.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace enenra::network {
namespace {

constexpr std::uint8_t kStationProfileEncodingVersion = 1U;
constexpr std::size_t kMinimumEncodedStationProfileSize = 14U;
constexpr std::array<std::uint8_t, 0> kEmptyText{};
constexpr std::array<std::uint8_t, 1> kVisibleNetwork{0U};
constexpr std::array<std::uint8_t, kMinimumEncodedStationProfileSize> kDefaultStationProfile{
    kStationProfileEncodingVersion,
    static_cast<std::uint8_t>(IpAssignmentMode::dhcp),
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
};

class ProfileWriter final {
 public:
  explicit ProfileWriter(const std::span<std::uint8_t> output) noexcept : output_(output) {}

  [[nodiscard]] bool write_u8(const std::uint8_t value) noexcept {
    if (position_ >= output_.size()) {
      return false;
    }
    output_[position_++] = value;
    return true;
  }

  [[nodiscard]] bool write_address(const Ipv4Address& address) noexcept {
    return write_bytes(address.octets);
  }

  [[nodiscard]] bool write_bytes(const std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() > output_.size() - position_) {
      return false;
    }
    std::copy(bytes.begin(), bytes.end(), output_.data() + position_);
    position_ += bytes.size();
    return true;
  }

  [[nodiscard]] std::size_t position() const noexcept { return position_; }

 private:
  std::span<std::uint8_t> output_;
  std::size_t position_{};
};

class ProfileReader final {
 public:
  explicit ProfileReader(const std::span<const std::uint8_t> input) noexcept : input_(input) {}

  [[nodiscard]] bool read_u8(std::uint8_t& value) noexcept {
    if (position_ >= input_.size()) {
      return false;
    }
    value = input_[position_++];
    return true;
  }

  [[nodiscard]] bool read_address(Ipv4Address& address) noexcept {
    if (address.octets.size() > input_.size() - position_) {
      return false;
    }
    std::copy_n(input_.data() + position_, address.octets.size(), address.octets.begin());
    position_ += address.octets.size();
    return true;
  }

  [[nodiscard]] std::span<const std::uint8_t> read_view(const std::size_t size) noexcept {
    if (size > input_.size() - position_) {
      return {};
    }
    const std::span<const std::uint8_t> result = input_.subspan(position_, size);
    position_ += size;
    return result;
  }

  [[nodiscard]] bool complete() const noexcept { return position_ == input_.size(); }

 private:
  std::span<const std::uint8_t> input_;
  std::size_t position_{};
};

[[nodiscard]] bool valid_utf8_text(const std::span<const std::uint8_t> value) noexcept {
  for (std::size_t index = 0U; index < value.size();) {
    const std::uint8_t first = value[index];
    if (first == 0U) {
      return false;
    }
    if (first <= 0x7FU) {
      ++index;
      continue;
    }

    std::size_t continuation_count{};
    std::uint32_t code_point{};
    std::uint32_t minimum{};
    if (first >= 0xC2U && first <= 0xDFU) {
      continuation_count = 1U;
      code_point = first & 0x1FU;
      minimum = 0x80U;
    } else if (first >= 0xE0U && first <= 0xEFU) {
      continuation_count = 2U;
      code_point = first & 0x0FU;
      minimum = 0x800U;
    } else if (first >= 0xF0U && first <= 0xF4U) {
      continuation_count = 3U;
      code_point = first & 0x07U;
      minimum = 0x1'0000U;
    } else {
      return false;
    }
    if (continuation_count > value.size() - index - 1U) {
      return false;
    }
    for (std::size_t offset = 1U; offset <= continuation_count; ++offset) {
      const std::uint8_t continuation = value[index + offset];
      if ((continuation & 0xC0U) != 0x80U) {
        return false;
      }
      code_point = (code_point << 6U) | (continuation & 0x3FU);
    }
    if (code_point < minimum || code_point > 0x10'FFFFU ||
        (code_point >= 0xD800U && code_point <= 0xDFFFU)) {
      return false;
    }
    index += continuation_count + 1U;
  }
  return true;
}

[[nodiscard]] bool valid_ssid(const std::span<const std::uint8_t> value) noexcept {
  return value.size() <= kMaximumStationSsidLength && valid_utf8_text(value);
}

[[nodiscard]] bool valid_passphrase(const std::span<const std::uint8_t> value) noexcept {
  return value.size() <= kMaximumStationPassphraseLength && valid_utf8_text(value);
}

[[nodiscard]] std::span<const std::uint8_t> text_bytes(const std::string_view value) noexcept {
  return {reinterpret_cast<const std::uint8_t*>(value.data()), value.size()};
}

[[nodiscard]] bool parse_station_profile(const std::span<const std::uint8_t> encoded,
                                         StationNetworkProfile* const output) noexcept {
  if (encoded.size() < kMinimumEncodedStationProfileSize ||
      encoded.size() > kMaximumEncodedStationProfileSize) {
    return false;
  }

  ProfileReader reader(encoded);
  std::uint8_t version{};
  std::uint8_t assignment{};
  StaticIpv4Profile static_profile{};
  std::uint8_t gateway_present{};
  std::uint8_t dns_count{};
  if (!reader.read_u8(version) || version != kStationProfileEncodingVersion ||
      !reader.read_u8(assignment) ||
      assignment > static_cast<std::uint8_t>(IpAssignmentMode::static_ipv4) ||
      !reader.read_address(static_profile.address) ||
      !reader.read_u8(static_profile.prefix_length) || !reader.read_u8(gateway_present) ||
      gateway_present > 1U || !reader.read_address(static_profile.gateway.value) ||
      !reader.read_u8(dns_count) || dns_count > kMaximumDnsServerCount) {
    return false;
  }
  static_profile.gateway.present = gateway_present != 0U;
  for (std::uint8_t index = 0U; index < dns_count; ++index) {
    Ipv4Address address{};
    if (!reader.read_address(address) || !static_profile.dns_servers.push_back(address)) {
      return false;
    }
  }
  if (assignment == static_cast<std::uint8_t>(IpAssignmentMode::static_ipv4) &&
      validate_static_ipv4_profile(static_profile) != NetworkProfileStatus::ok) {
    return false;
  }

  std::uint8_t sntp_count{};
  if (!reader.read_u8(sntp_count) || sntp_count > kMaximumSntpServerCount) {
    return false;
  }
  if (output != nullptr) {
    *output = {};
    output->assignment = static_cast<IpAssignmentMode>(assignment);
    output->static_ipv4 = static_profile;
  }
  for (std::uint8_t index = 0U; index < sntp_count; ++index) {
    std::uint8_t length{};
    if (!reader.read_u8(length)) {
      return false;
    }
    const std::span<const std::uint8_t> text = reader.read_view(length);
    const std::string_view server{reinterpret_cast<const char*>(text.data()), text.size()};
    if (text.size() != length || !validate_sntp_server_name(server)) {
      return false;
    }
    if (output != nullptr) {
      SntpServerName name{};
      if (!name.assign(server) || !output->explicit_sntp_servers.push_back(name)) {
        return false;
      }
    }
  }
  return reader.complete();
}

[[nodiscard]] bool valid_encoded_profile(const std::span<const std::uint8_t> value) noexcept {
  return parse_station_profile(value, nullptr);
}

[[nodiscard]] bool valid_credentials(const core::ConfigurationSnapshot& snapshot) noexcept {
  const core::ConfigurationEntry* const ssid_entry =
      core::find_configuration_entry(snapshot, core::SettingId::network_station_ssid);
  const core::ConfigurationEntry* const passphrase_entry =
      core::find_configuration_entry(snapshot, core::SettingId::network_station_passphrase);
  const core::ConfigurationEntry* const hidden_entry =
      core::find_configuration_entry(snapshot, core::SettingId::network_station_hidden);
  if (ssid_entry == nullptr || passphrase_entry == nullptr || hidden_entry == nullptr) {
    return false;
  }
  const std::span<const std::uint8_t> ssid = snapshot.value(*ssid_entry);
  const std::span<const std::uint8_t> passphrase = snapshot.value(*passphrase_entry);
  const std::span<const std::uint8_t> hidden = snapshot.value(*hidden_entry);
  if (hidden.size() != 1U) {
    return false;
  }
  if (ssid.empty() && passphrase.empty()) {
    return hidden.front() == 0U;
  }
  return !ssid.empty() && passphrase.size() >= kMinimumStationPassphraseLength;
}

constexpr core::SettingDescriptor kSsidDescriptor{
    .id = core::SettingId::network_station_ssid,
    .key = "network.station.ssid",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmptyText,
    .minimum_size = 0U,
    .maximum_size = kMaximumStationSsidLength,
    .allowed_values = {},
    .value_validator = valid_ssid,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kPassphraseDescriptor{
    .id = core::SettingId::network_station_passphrase,
    .key = "network.station.passphrase",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmptyText,
    .minimum_size = 0U,
    .maximum_size = kMaximumStationPassphraseLength,
    .allowed_values = {},
    .value_validator = valid_passphrase,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kHiddenDescriptor{
    .id = core::SettingId::network_station_hidden,
    .key = "network.station.hidden",
    .type = core::SettingValueType::boolean,
    .default_value = kVisibleNetwork,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = {},
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kProfileDescriptor{
    .id = core::SettingId::network_station_profile,
    .key = "network.station.ip_time_profile",
    .type = core::SettingValueType::structured,
    .default_value = kDefaultStationProfile,
    .minimum_size = kMinimumEncodedStationProfileSize,
    .maximum_size = kMaximumEncodedStationProfileSize,
    .allowed_values = {},
    .value_validator = valid_encoded_profile,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::expert,
};

[[nodiscard]] std::span<const std::uint8_t> setting_value(
    const core::ConfigurationSnapshot& snapshot, const core::SettingId id) noexcept {
  const core::ConfigurationEntry* const entry = core::find_configuration_entry(snapshot, id);
  return entry == nullptr ? std::span<const std::uint8_t>{} : snapshot.value(*entry);
}

}  // namespace

NetworkConfigurationStatus validate_station_network_configuration(
    const StationNetworkConfiguration& configuration) noexcept {
  const std::span<const std::uint8_t> ssid = text_bytes(configuration.credentials.ssid.view());
  const std::span<const std::uint8_t> passphrase =
      text_bytes(configuration.credentials.passphrase.view());
  const bool unconfigured = ssid.empty() && passphrase.empty();
  if (unconfigured) {
    if (configuration.credentials.hidden) {
      return NetworkConfigurationStatus::invalid_credentials;
    }
  } else if (ssid.empty() || passphrase.size() < kMinimumStationPassphraseLength ||
             !valid_ssid(ssid) || !valid_passphrase(passphrase)) {
    return NetworkConfigurationStatus::invalid_credentials;
  }
  return validate_network_profile(configuration.profile) == NetworkProfileStatus::ok
             ? NetworkConfigurationStatus::ok
             : NetworkConfigurationStatus::invalid_profile;
}

core::ConfigurationRegistryStatus register_network_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  for (const core::SettingDescriptor* const descriptor : std::array{
           &kSsidDescriptor, &kPassphraseDescriptor, &kHiddenDescriptor, &kProfileDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(valid_credentials);
}

NetworkConfigurationStatus encode_station_network_profile(const StationNetworkProfile& profile,
                                                          const std::span<std::uint8_t> output,
                                                          std::size_t& encoded_size) noexcept {
  encoded_size = 0U;
  if (validate_network_profile(profile) != NetworkProfileStatus::ok) {
    return NetworkConfigurationStatus::invalid_profile;
  }
  ProfileWriter writer(output);
  const StaticIpv4Profile& static_profile = profile.static_ipv4;
  if (!writer.write_u8(kStationProfileEncodingVersion) ||
      !writer.write_u8(static_cast<std::uint8_t>(profile.assignment)) ||
      !writer.write_address(static_profile.address) ||
      !writer.write_u8(static_profile.prefix_length) ||
      !writer.write_u8(static_profile.gateway.present ? 1U : 0U) ||
      !writer.write_address(static_profile.gateway.value) ||
      !writer.write_u8(static_cast<std::uint8_t>(static_profile.dns_servers.size()))) {
    return NetworkConfigurationStatus::capacity_exceeded;
  }
  for (const Ipv4Address& address : static_profile.dns_servers.values()) {
    if (!writer.write_address(address)) {
      return NetworkConfigurationStatus::capacity_exceeded;
    }
  }
  if (!writer.write_u8(static_cast<std::uint8_t>(profile.explicit_sntp_servers.size()))) {
    return NetworkConfigurationStatus::capacity_exceeded;
  }
  for (const SntpServerName& server : profile.explicit_sntp_servers.values()) {
    const std::string_view text = server.view();
    if (!writer.write_u8(static_cast<std::uint8_t>(text.size())) ||
        !writer.write_bytes({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()})) {
      return NetworkConfigurationStatus::capacity_exceeded;
    }
  }
  encoded_size = writer.position();
  return NetworkConfigurationStatus::ok;
}

NetworkConfigurationStatus decode_station_network_profile(
    const std::span<const std::uint8_t> encoded, StationNetworkProfile& output) noexcept {
  return parse_station_profile(encoded, &output) ? NetworkConfigurationStatus::ok
                                                 : NetworkConfigurationStatus::invalid_profile;
}

NetworkConfigurationStatus read_network_configuration(
    const core::ConfigurationSnapshot& snapshot, StationNetworkConfiguration& output) noexcept {
  if (core::find_configuration_entry(snapshot, core::SettingId::network_station_ssid) == nullptr ||
      core::find_configuration_entry(snapshot, core::SettingId::network_station_passphrase) ==
          nullptr ||
      core::find_configuration_entry(snapshot, core::SettingId::network_station_hidden) ==
          nullptr ||
      core::find_configuration_entry(snapshot, core::SettingId::network_station_profile) ==
          nullptr) {
    return NetworkConfigurationStatus::missing_setting;
  }
  const std::span<const std::uint8_t> ssid =
      setting_value(snapshot, core::SettingId::network_station_ssid);
  const std::span<const std::uint8_t> passphrase =
      setting_value(snapshot, core::SettingId::network_station_passphrase);
  const std::span<const std::uint8_t> hidden =
      setting_value(snapshot, core::SettingId::network_station_hidden);
  const std::span<const std::uint8_t> profile =
      setting_value(snapshot, core::SettingId::network_station_profile);
  if (hidden.size() != 1U || hidden.front() > 1U || profile.empty()) {
    return NetworkConfigurationStatus::missing_setting;
  }
  if (!valid_ssid(ssid) || !valid_passphrase(passphrase) ||
      ((ssid.empty() || passphrase.empty()) &&
       (!ssid.empty() || !passphrase.empty() || hidden[0] != 0U)) ||
      (!ssid.empty() && passphrase.size() < kMinimumStationPassphraseLength)) {
    return NetworkConfigurationStatus::invalid_credentials;
  }
  output = {};
  if (!output.credentials.ssid.assign({reinterpret_cast<const char*>(ssid.data()), ssid.size()}) ||
      !output.credentials.passphrase.assign(
          {reinterpret_cast<const char*>(passphrase.data()), passphrase.size()})) {
    return NetworkConfigurationStatus::capacity_exceeded;
  }
  output.credentials.hidden = hidden[0] != 0U;
  return decode_station_network_profile(profile, output.profile);
}

static_assert(kDefaultStationProfile.size() == kMinimumEncodedStationProfileSize);
static_assert(kNetworkConfigurationValueCapacity == 880U);

}  // namespace enenra::network
