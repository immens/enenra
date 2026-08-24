#include "enenra/web/configuration_api.h"

#include <array>
#include <cstdio>
#include <span>
#include <string_view>

#include "enenra/network/network_configuration.h"
#include "enenra/network/network_profile.h"
#include "json_writer.h"

namespace enenra::web {
namespace {

using detail::JsonWriter;

[[nodiscard]] constexpr std::string_view to_string(const core::SettingValueType type) noexcept {
  switch (type) {
    case core::SettingValueType::enumerated_u8:
      return "enumerated";
    case core::SettingValueType::boolean:
      return "boolean";
    case core::SettingValueType::utf8_text:
      return "utf8";
    case core::SettingValueType::structured:
      return "structured";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view to_string(
    const core::SettingMutability mutability) noexcept {
  switch (mutability) {
    case core::SettingMutability::live:
      return "live";
    case core::SettingMutability::restart_required:
      return "restart_required";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view to_string(
    const core::SettingSensitivity sensitivity) noexcept {
  switch (sensitivity) {
    case core::SettingSensitivity::non_secret:
      return "non_secret";
    case core::SettingSensitivity::secret:
      return "secret";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view to_string(
    const core::SettingDisclosure disclosure) noexcept {
  switch (disclosure) {
    case core::SettingDisclosure::ordinary:
      return "ordinary";
    case core::SettingDisclosure::expert:
      return "expert";
  }
  return "invalid";
}

[[nodiscard]] bool append_ipv4(JsonWriter& writer, const network::Ipv4Address& address) noexcept {
  std::array<char, 18> encoded{};
  const int length = std::snprintf(
      encoded.data(), encoded.size(), "%u.%u.%u.%u", static_cast<unsigned>(address.octets[0]),
      static_cast<unsigned>(address.octets[1]), static_cast<unsigned>(address.octets[2]),
      static_cast<unsigned>(address.octets[3]));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         writer.quoted({encoded.data(), static_cast<std::size_t>(length)});
}

[[nodiscard]] bool append_network_profile(JsonWriter& writer,
                                          const std::span<const std::uint8_t> encoded) noexcept {
  network::StationNetworkProfile profile{};
  if (network::decode_station_network_profile(encoded, profile) !=
      network::NetworkConfigurationStatus::ok) {
    return false;
  }
  const network::StaticIpv4Profile& static_ipv4 = profile.static_ipv4;
  bool appended =
      writer.append("{\"assignment\":") &&
      writer.quoted(profile.assignment == network::IpAssignmentMode::dhcp ? "dhcp" : "static") &&
      writer.append(",\"static_ipv4\":{\"address\":") && append_ipv4(writer, static_ipv4.address) &&
      writer.append(",\"prefix_length\":") && writer.unsigned_value(static_ipv4.prefix_length) &&
      writer.append(",\"gateway\":");
  if (appended) {
    appended = static_ipv4.gateway.present ? append_ipv4(writer, static_ipv4.gateway.value)
                                           : writer.append("null");
  }
  appended = appended && writer.append(",\"dns\":[");
  for (std::size_t index = 0U; appended && index < static_ipv4.dns_servers.size(); ++index) {
    appended =
        (index == 0U || writer.append(",")) && append_ipv4(writer, static_ipv4.dns_servers[index]);
  }
  appended = appended && writer.append("]},\"sntp_servers\":[");
  for (std::size_t index = 0U; appended && index < profile.explicit_sntp_servers.size(); ++index) {
    appended = (index == 0U || writer.append(",")) &&
               writer.quoted(profile.explicit_sntp_servers[index].view());
  }
  return appended && writer.append("]}");
}

[[nodiscard]] bool append_structured_value(JsonWriter& writer, const core::SettingId id,
                                           const std::span<const std::uint8_t> value) noexcept {
  // Deliberately exhaustive: adding a structured setting requires an owner-aware projection and
  // therefore a compile-visible review here instead of leaking opaque persisted bytes.
  switch (id) {
    case core::SettingId::network_station_profile:
      return append_network_profile(writer, value);
    case core::SettingId::indicator_brightness_level:
    case core::SettingId::network_station_ssid:
    case core::SettingId::network_station_passphrase:
    case core::SettingId::network_station_hidden:
      return false;
  }
  return false;
}

[[nodiscard]] bool append_enumerated_value(JsonWriter& writer,
                                           const core::SettingDescriptor& descriptor,
                                           const std::span<const std::uint8_t> value) noexcept {
  if (value.size() != 1U) {
    return false;
  }
  for (const core::SettingOption& option : descriptor.allowed_values) {
    if (option.value == value.front()) {
      return writer.quoted(option.token);
    }
  }
  return false;
}

[[nodiscard]] bool append_non_secret_value(JsonWriter& writer,
                                           const core::SettingDescriptor& descriptor,
                                           const std::span<const std::uint8_t> value) noexcept {
  switch (descriptor.type) {
    case core::SettingValueType::enumerated_u8:
      return append_enumerated_value(writer, descriptor, value);
    case core::SettingValueType::boolean:
      return value.size() == 1U && value.front() <= 1U &&
             writer.append(value.front() == 0U ? "false" : "true");
    case core::SettingValueType::utf8_text:
      return writer.quoted(
          {reinterpret_cast<const char*>(value.data()), static_cast<std::size_t>(value.size())});
    case core::SettingValueType::structured:
      return append_structured_value(writer, descriptor.id, value);
  }
  return false;
}

[[nodiscard]] bool append_options(JsonWriter& writer,
                                  const core::SettingDescriptor& descriptor) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::size_t index = 0U; index < descriptor.allowed_values.size(); ++index) {
    if ((index != 0U && !writer.append(",")) ||
        !writer.quoted(descriptor.allowed_values[index].token)) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_setting(JsonWriter& writer, const core::ConfigurationRegistry& registry,
                                  const core::ConfigurationSnapshot& snapshot,
                                  const core::SettingDescriptor& descriptor) noexcept {
  const core::ConfigurationClientReadResult current =
      core::read_configuration_for_client(registry, snapshot, descriptor.id);
  if (current.status == core::ConfigurationClientReadStatus::not_found ||
      current.status == core::ConfigurationClientReadStatus::invalid_snapshot) {
    return false;
  }
  bool appended =
      writer.append("{\"id\":") &&
      writer.unsigned_value(static_cast<std::uint16_t>(descriptor.id)) &&
      writer.append(",\"key\":") && writer.quoted(descriptor.key) && writer.append(",\"type\":") &&
      writer.quoted(to_string(descriptor.type)) && writer.append(",\"mutability\":") &&
      writer.quoted(to_string(descriptor.mutability)) && writer.append(",\"sensitivity\":") &&
      writer.quoted(to_string(descriptor.sensitivity)) && writer.append(",\"disclosure\":") &&
      writer.quoted(to_string(descriptor.disclosure)) && writer.append(",\"minimum_size\":") &&
      writer.unsigned_value(descriptor.minimum_size) && writer.append(",\"maximum_size\":") &&
      writer.unsigned_value(descriptor.maximum_size) && writer.append(",\"options\":") &&
      append_options(writer, descriptor) && writer.append(",\"active\":");
  if (!appended) {
    return false;
  }
  if (descriptor.sensitivity == core::SettingSensitivity::secret) {
    const bool configured =
        current.status == core::ConfigurationClientReadStatus::secret_configured;
    return writer.append("null,\"default\":null,\"configured\":") &&
           writer.append(configured ? "true}" : "false}");
  }
  return current.status == core::ConfigurationClientReadStatus::value &&
         append_non_secret_value(writer, descriptor, current.value) &&
         writer.append(",\"default\":") &&
         append_non_secret_value(writer, descriptor, descriptor.default_value) &&
         writer.append(",\"configured\":null}");
}

}  // namespace

WebEntityTag configuration_entity_tag(const std::uint64_t generation) noexcept {
  WebEntityTag result{};
  const int length = std::snprintf(result.value.data(), result.value.size(), "\"config-%llu\"",
                                   static_cast<unsigned long long>(generation));
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

WebConfigurationApiStatus stream_configuration_json(
    const core::ConfigurationRegistry& registry, const core::ConfigurationSnapshot* const snapshot,
    const JsonChunkSink sink) noexcept {
  if (sink.write == nullptr) {
    return WebConfigurationApiStatus::invalid_argument;
  }
  JsonWriter writer{sink};
  if (snapshot == nullptr) {
    return writer.append("{\"state\":\"starting\",\"revision\":0,\"settings\":[]}") &&
                   writer.finish()
               ? WebConfigurationApiStatus::ok
               : WebConfigurationApiStatus::write_failed;
  }
  if (registry.validate(*snapshot) != core::ConfigurationValidationStatus::ok) {
    return WebConfigurationApiStatus::invalid_snapshot;
  }
  bool encoded = writer.append("{\"state\":\"ready\",\"revision\":") &&
                 writer.unsigned_value(snapshot->generation) && writer.append(",\"settings\":[");
  const std::span<const core::SettingDescriptor> descriptors = registry.descriptors();
  for (std::size_t index = 0U; encoded && index < descriptors.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_setting(writer, registry, *snapshot, descriptors[index]);
  }
  encoded = encoded && writer.append("]}") && writer.finish();
  return encoded ? WebConfigurationApiStatus::ok : WebConfigurationApiStatus::write_failed;
}

const char* to_string(const WebConfigurationApiStatus status) noexcept {
  switch (status) {
    case WebConfigurationApiStatus::ok:
      return "ok";
    case WebConfigurationApiStatus::invalid_argument:
      return "invalid_argument";
    case WebConfigurationApiStatus::invalid_snapshot:
      return "invalid_snapshot";
    case WebConfigurationApiStatus::write_failed:
      return "write_failed";
  }
  return "invalid_status";
}

}  // namespace enenra::web
