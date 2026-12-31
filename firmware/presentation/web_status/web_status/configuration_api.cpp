#include "enenra/web/configuration_api.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <limits>
#include <span>
#include <string_view>

#include "attention_profile_json.h"
#include "enenra/json/json.h"
#include "enenra/location/location_configuration.h"
#include "enenra/network/network_configuration.h"
#include "enenra/network/network_profile.h"
#include "ipv4_json.h"

namespace enenra::web {
namespace {

using JsonReader = json::Reader;
using JsonReadStatus = json::ReadStatus;
using JsonWriter = json::Writer;

constexpr std::size_t kMaximumMutationFieldNameBytes = 32U;
constexpr std::size_t kMaximumSettingKeyBytes = 96U;
constexpr std::uint64_t kMaximumJsonSafeInteger = 9'007'199'254'740'991ULL;

enum class MutationField : std::uint8_t {
  expected_revision,
  client_request_id,
  owner_password,
  updates,
  invalid,
};

[[nodiscard]] MutationField classify_mutation_field(const std::string_view name) noexcept {
  if (name == "expected_revision") {
    return MutationField::expected_revision;
  }
  if (name == "client_request_id") {
    return MutationField::client_request_id;
  }
  if (name == "owner_password") {
    return MutationField::owner_password;
  }
  if (name == "updates") {
    return MutationField::updates;
  }
  return MutationField::invalid;
}

[[nodiscard]] constexpr std::uint8_t mutation_field_bit(const MutationField field) noexcept {
  return field == MutationField::invalid
             ? 0U
             : static_cast<std::uint8_t>(1U << static_cast<unsigned>(field));
}

[[nodiscard]] ConfigurationMutationParseStatus map_json_status(
    const JsonReadStatus status) noexcept {
  return status == JsonReadStatus::capacity_exceeded
             ? ConfigurationMutationParseStatus::decoded_value_too_long
             : ConfigurationMutationParseStatus::malformed_json;
}

[[nodiscard]] bool separately_owned_setting(const core::SettingId id) noexcept {
  switch (id) {
    case core::SettingId::network_station_ssid:
    case core::SettingId::network_station_passphrase:
    case core::SettingId::network_station_hidden:
    case core::SettingId::network_station_profile:
      return true;
    case core::SettingId::brightness_level:
    case core::SettingId::brightness_mode:
    case core::SettingId::brightness_day_level:
    case core::SettingId::brightness_night_level:
    case core::SettingId::brightness_night_start:
    case core::SettingId::brightness_night_end:
    case core::SettingId::system_time_zone:
    case core::SettingId::system_location_latitude:
    case core::SettingId::system_location_longitude:
    case core::SettingId::weather_enabled:
    case core::SettingId::weather_refresh_interval:
    case core::SettingId::weather_provider:
    case core::SettingId::weather_weatherapi_api_key:
    case core::SettingId::weather_yandex_api_key:
    case core::SettingId::mqtt_enabled:
    case core::SettingId::mqtt_broker_host:
    case core::SettingId::mqtt_broker_port:
    case core::SettingId::mqtt_username:
    case core::SettingId::mqtt_password:
    case core::SettingId::mqtt_publish_interval:
    case core::SettingId::evaluator_attention_profile:
      return false;
  }
  return false;
}

[[nodiscard]] bool eligible_setting(const core::SettingDescriptor& descriptor) noexcept {
  const bool mutable_secret = descriptor.id == core::SettingId::mqtt_password ||
                              descriptor.id == core::SettingId::weather_weatherapi_api_key ||
                              descriptor.id == core::SettingId::weather_yandex_api_key;
  return descriptor.mutability == core::SettingMutability::live &&
         (descriptor.sensitivity == core::SettingSensitivity::non_secret || mutable_secret) &&
         (descriptor.type != core::SettingValueType::structured ||
          descriptor.id == core::SettingId::system_location_latitude ||
          descriptor.id == core::SettingId::system_location_longitude ||
          descriptor.id == core::SettingId::evaluator_attention_profile) &&
         !separately_owned_setting(descriptor.id);
}

[[nodiscard]] const core::SettingDescriptor* find_descriptor(
    const core::ConfigurationRegistry& registry, const std::string_view key) noexcept {
  for (const core::SettingDescriptor& descriptor : registry.descriptors()) {
    if (descriptor.key == key) {
      return &descriptor;
    }
  }
  return nullptr;
}

[[nodiscard]] bool contains_update(const ConfigurationMutationUpdates& updates,
                                   const core::SettingId id) noexcept {
  return std::any_of(updates.entries.values().begin(), updates.entries.values().end(),
                     [id](const core::ConfigurationEntry& entry) { return entry.id == id; });
}

[[nodiscard]] ConfigurationMutationParseStatus parse_enumerated_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  const std::span<std::uint8_t> scratch = updates.writable_value_bytes();
  std::size_t size{};
  const JsonReadStatus status = reader.string(scratch, scratch.size(), size);
  if (status != JsonReadStatus::ok) {
    return map_json_status(status);
  }
  const std::string_view token{reinterpret_cast<const char*>(scratch.data()), size};
  for (const core::SettingOption& option : descriptor.allowed_values) {
    if (option.token == token) {
      if (scratch.empty()) {
        return ConfigurationMutationParseStatus::decoded_value_too_long;
      }
      scratch.front() = option.value;
      return updates.commit_decoded_value(descriptor.id, descriptor.type, 1U)
                 ? ConfigurationMutationParseStatus::ok
                 : ConfigurationMutationParseStatus::decoded_value_too_long;
    }
  }
  return ConfigurationMutationParseStatus::invalid_value;
}

[[nodiscard]] ConfigurationMutationParseStatus mutation_append_status(
    const bool appended) noexcept {
  return appended ? ConfigurationMutationParseStatus::ok
                  : ConfigurationMutationParseStatus::decoded_value_too_long;
}

[[nodiscard]] ConfigurationMutationParseStatus parse_boolean_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  bool decoded{};
  if (!reader.boolean(decoded)) {
    return ConfigurationMutationParseStatus::invalid_value;
  }
  const std::array<std::uint8_t, 1> decoded_value{{static_cast<std::uint8_t>(decoded)}};
  return mutation_append_status(updates.append(descriptor.id, descriptor.type, decoded_value));
}

[[nodiscard]] ConfigurationMutationParseStatus parse_utf8_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  std::size_t size{};
  const JsonReadStatus status =
      reader.string(updates.writable_value_bytes(), descriptor.maximum_size, size);
  if (status != JsonReadStatus::ok) {
    return map_json_status(status);
  }
  if (size < descriptor.minimum_size ||
      !updates.commit_decoded_value(descriptor.id, descriptor.type, size)) {
    return ConfigurationMutationParseStatus::invalid_value;
  }
  return ConfigurationMutationParseStatus::ok;
}

[[nodiscard]] ConfigurationMutationParseStatus parse_attention_profile_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  core::AttentionProfile profile{};
  const AttentionProfileJsonStatus status = parse_attention_profile_json(reader, profile);
  if (status != AttentionProfileJsonStatus::ok) {
    return status == AttentionProfileJsonStatus::capacity_exceeded
               ? ConfigurationMutationParseStatus::decoded_value_too_long
               : ConfigurationMutationParseStatus::invalid_value;
  }
  std::array<std::uint8_t, core::kEncodedAttentionProfileSize> encoded{};
  if (core::encode_attention_profile(profile, encoded) != core::AttentionProfileStatus::ok) {
    return ConfigurationMutationParseStatus::invalid_value;
  }
  return mutation_append_status(updates.append(descriptor.id, descriptor.type, encoded));
}

[[nodiscard]] ConfigurationMutationParseStatus parse_coordinate_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  const bool latitude = descriptor.id == core::SettingId::system_location_latitude;
  double degrees{};
  const double minimum = latitude ? -90.0 : -180.0;
  const double maximum = latitude ? 90.0 : 180.0;
  if (!reader.number(degrees) || !std::isfinite(degrees) || degrees < minimum ||
      degrees > maximum) {
    return ConfigurationMutationParseStatus::invalid_value;
  }
  const double scaled = std::round(degrees * location::kCoordinateScale);
  if (scaled < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
      scaled > static_cast<double>(std::numeric_limits<std::int32_t>::max())) {
    return ConfigurationMutationParseStatus::invalid_value;
  }
  std::array<std::uint8_t, 4> encoded{};
  static_cast<void>(location::encode_coordinate(static_cast<std::int32_t>(scaled), encoded));
  return mutation_append_status(updates.append(descriptor.id, descriptor.type, encoded));
}

[[nodiscard]] ConfigurationMutationParseStatus parse_structured_update(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  if (descriptor.id == core::SettingId::evaluator_attention_profile) {
    return parse_attention_profile_update(reader, descriptor, updates);
  }
  if (descriptor.id == core::SettingId::system_location_latitude ||
      descriptor.id == core::SettingId::system_location_longitude) {
    return parse_coordinate_update(reader, descriptor, updates);
  }
  return ConfigurationMutationParseStatus::ineligible_setting;
}

[[nodiscard]] ConfigurationMutationParseStatus parse_update_value(
    JsonReader& reader, const core::SettingDescriptor& descriptor,
    ConfigurationMutationUpdates& updates) noexcept {
  switch (descriptor.type) {
    case core::SettingValueType::enumerated_u8:
      return parse_enumerated_update(reader, descriptor, updates);
    case core::SettingValueType::boolean:
      return parse_boolean_update(reader, descriptor, updates);
    case core::SettingValueType::utf8_text:
      return parse_utf8_update(reader, descriptor, updates);
    case core::SettingValueType::structured:
      return parse_structured_update(reader, descriptor, updates);
  }
  return ConfigurationMutationParseStatus::invalid_value;
}

[[nodiscard]] ConfigurationMutationParseStatus parse_updates(
    JsonReader& reader, const core::ConfigurationRegistry& registry,
    ConfigurationMutationUpdates& updates) noexcept {
  if (!reader.consume('{') || reader.consume('}')) {
    return ConfigurationMutationParseStatus::invalid_schema;
  }
  std::array<std::uint8_t, kMaximumSettingKeyBytes> key_storage{};
  while (true) {
    std::size_t key_size{};
    const JsonReadStatus key_status = reader.string(key_storage, key_storage.size(), key_size);
    if (key_status != JsonReadStatus::ok || !reader.consume(':')) {
      return key_status == JsonReadStatus::capacity_exceeded
                 ? ConfigurationMutationParseStatus::decoded_value_too_long
                 : ConfigurationMutationParseStatus::malformed_json;
    }
    const std::string_view key{reinterpret_cast<const char*>(key_storage.data()), key_size};
    const core::SettingDescriptor* const descriptor = find_descriptor(registry, key);
    if (descriptor == nullptr) {
      return ConfigurationMutationParseStatus::unknown_setting;
    }
    if (!eligible_setting(*descriptor)) {
      return ConfigurationMutationParseStatus::ineligible_setting;
    }
    if (contains_update(updates, descriptor->id)) {
      return ConfigurationMutationParseStatus::duplicate_setting;
    }
    const ConfigurationMutationParseStatus value_status =
        parse_update_value(reader, *descriptor, updates);
    if (value_status != ConfigurationMutationParseStatus::ok) {
      return value_status;
    }
    if (reader.consume('}')) {
      return ConfigurationMutationParseStatus::ok;
    }
    if (!reader.consume(',')) {
      return ConfigurationMutationParseStatus::malformed_json;
    }
  }
}

[[nodiscard]] ConfigurationMutationParseStatus parse_mutation_field(
    JsonReader& reader, const MutationField field, const core::ConfigurationRegistry& registry,
    ParsedConfigurationMutationRequest& output) noexcept {
  switch (field) {
    case MutationField::expected_revision:
      return reader.unsigned_value(output.expected_revision)
                 ? ConfigurationMutationParseStatus::ok
                 : ConfigurationMutationParseStatus::invalid_schema;
    case MutationField::client_request_id:
      return reader.unsigned_value(output.client_request_id) && output.client_request_id != 0U &&
                     output.client_request_id <= kMaximumJsonSafeInteger
                 ? ConfigurationMutationParseStatus::ok
                 : ConfigurationMutationParseStatus::invalid_value;
    case MutationField::owner_password: {
      const JsonReadStatus status =
          reader.in_place_string(auth::kMaximumOwnerPasswordBytes, output.owner_password);
      return status == JsonReadStatus::ok ? ConfigurationMutationParseStatus::ok
                                          : map_json_status(status);
    }
    case MutationField::updates:
      return parse_updates(reader, registry, output.updates);
    case MutationField::invalid:
      return ConfigurationMutationParseStatus::invalid_schema;
  }
  return ConfigurationMutationParseStatus::invalid_schema;
}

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
    case core::SettingId::system_location_latitude:
    case core::SettingId::system_location_longitude: {
      if (value.empty()) {
        return writer.append("null");
      }
      std::int32_t coordinate{};
      if (!location::decode_coordinate(value, coordinate)) {
        return false;
      }
      std::array<char, 20> text{};
      const std::int64_t magnitude = coordinate < 0 ? -static_cast<std::int64_t>(coordinate)
                                                    : static_cast<std::int64_t>(coordinate);
      const int length =
          std::snprintf(text.data(), text.size(), "%s%lld.%06lld", coordinate < 0 ? "-" : "",
                        static_cast<long long>(magnitude / location::kCoordinateScale),
                        static_cast<long long>(magnitude % location::kCoordinateScale));
      return length > 0 && static_cast<std::size_t>(length) < text.size() &&
             writer.append({text.data(), static_cast<std::size_t>(length)});
    }
    case core::SettingId::evaluator_attention_profile: {
      core::AttentionProfile profile{};
      return core::decode_attention_profile(value, profile) == core::AttentionProfileStatus::ok &&
             append_attention_profile_json(writer, profile);
    }
    case core::SettingId::brightness_level:
    case core::SettingId::brightness_mode:
    case core::SettingId::brightness_day_level:
    case core::SettingId::brightness_night_level:
    case core::SettingId::brightness_night_start:
    case core::SettingId::brightness_night_end:
    case core::SettingId::network_station_ssid:
    case core::SettingId::network_station_passphrase:
    case core::SettingId::network_station_hidden:
    case core::SettingId::system_time_zone:
    case core::SettingId::weather_enabled:
    case core::SettingId::weather_refresh_interval:
    case core::SettingId::weather_provider:
    case core::SettingId::weather_weatherapi_api_key:
    case core::SettingId::weather_yandex_api_key:
    case core::SettingId::mqtt_enabled:
    case core::SettingId::mqtt_broker_host:
    case core::SettingId::mqtt_broker_port:
    case core::SettingId::mqtt_username:
    case core::SettingId::mqtt_password:
    case core::SettingId::mqtt_publish_interval:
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

WebConfigurationApiStatus ConfigurationClientSnapshot::capture(
    const core::ConfigurationRegistry& registry,
    const core::ConfigurationSnapshot& active) noexcept {
  registry_ = nullptr;
  values_.clear();
  if (registry.validate(active) != core::ConfigurationValidationStatus::ok) {
    return WebConfigurationApiStatus::invalid_snapshot;
  }
  // The client reader checks presence only for a secret setting.
  constexpr std::array<std::uint8_t, 1> configured{1U};
  for (const auto& descriptor : registry.descriptors()) {
    const auto current = core::read_configuration_for_client(registry, active, descriptor.id);
    const auto value = current.status == core::ConfigurationClientReadStatus::secret_configured
                           ? std::span<const std::uint8_t>{configured}
                           : current.value;
    if (!values_.append(descriptor.id, descriptor.type, value)) {
      return WebConfigurationApiStatus::invalid_snapshot;
    }
  }
  values_.generation = active.generation;
  registry_ = &registry;
  return WebConfigurationApiStatus::ok;
}

WebConfigurationApiStatus stream_configuration_json(
    const core::ConfigurationRegistry& registry, const ConfigurationClientSnapshot* const snapshot,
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
  if (snapshot->registry_ != &registry) {
    return WebConfigurationApiStatus::invalid_snapshot;
  }
  bool encoded = writer.append("{\"state\":\"ready\",\"revision\":") &&
                 writer.unsigned_value(snapshot->generation()) && writer.append(",\"settings\":[");
  const std::span<const core::SettingDescriptor> descriptors = registry.descriptors();
  for (std::size_t index = 0U; encoded && index < descriptors.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_setting(writer, registry, snapshot->values_, descriptors[index]);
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

void ConfigurationMutationUpdates::clear() noexcept {
  entries.clear();
  values.fill(0U);
  value_size = 0U;
}

bool ConfigurationMutationUpdates::append(const core::SettingId id,
                                          const core::SettingValueType type,
                                          const std::span<const std::uint8_t> value) noexcept {
  if (value.size() > values.size() - value_size || value.size() > 0xFFFFU) {
    return false;
  }
  const core::ConfigurationEntry entry{
      .id = id,
      .type = type,
      .value_offset = value_size,
      .value_size = static_cast<std::uint16_t>(value.size()),
  };
  if (!entries.push_back(entry)) {
    return false;
  }
  std::copy(value.begin(), value.end(), values.begin() + value_size);
  value_size = static_cast<std::uint16_t>(value_size + value.size());
  return true;
}

std::span<std::uint8_t> ConfigurationMutationUpdates::writable_value_bytes() noexcept {
  return {values.data() + value_size, values.size() - value_size};
}

bool ConfigurationMutationUpdates::commit_decoded_value(const core::SettingId id,
                                                        const core::SettingValueType type,
                                                        const std::size_t size) noexcept {
  if (size > values.size() - value_size || size > 0xFFFFU) {
    return false;
  }
  const core::ConfigurationEntry entry{
      .id = id,
      .type = type,
      .value_offset = value_size,
      .value_size = static_cast<std::uint16_t>(size),
  };
  if (!entries.push_back(entry)) {
    return false;
  }
  value_size = static_cast<std::uint16_t>(value_size + size);
  return true;
}

std::span<const std::uint8_t> ConfigurationMutationUpdates::value(
    const core::ConfigurationEntry& entry) const noexcept {
  const std::size_t end = static_cast<std::size_t>(entry.value_offset) + entry.value_size;
  if (end > value_size) {
    return {};
  }
  return {values.data() + entry.value_offset, entry.value_size};
}

ConfigurationMutationParseStatus parse_configuration_mutation_request(
    const core::ConfigurationRegistry& registry, const std::span<std::uint8_t> body,
    ParsedConfigurationMutationRequest& output) noexcept {
  output = {};
  if (body.empty() || body.size() > kMaximumConfigurationMutationRequestBytes) {
    return body.empty() ? ConfigurationMutationParseStatus::malformed_json
                        : ConfigurationMutationParseStatus::decoded_value_too_long;
  }
  JsonReader reader{body};
  if (!reader.consume('{') || reader.consume('}')) {
    return ConfigurationMutationParseStatus::invalid_schema;
  }

  std::uint8_t fields{};
  std::array<std::uint8_t, kMaximumMutationFieldNameBytes> field_name{};
  while (true) {
    std::size_t name_size{};
    const JsonReadStatus name_status = reader.string(field_name, field_name.size(), name_size);
    if (name_status != JsonReadStatus::ok || !reader.consume(':')) {
      return name_status == JsonReadStatus::capacity_exceeded
                 ? ConfigurationMutationParseStatus::decoded_value_too_long
                 : ConfigurationMutationParseStatus::malformed_json;
    }
    const MutationField field =
        classify_mutation_field({reinterpret_cast<const char*>(field_name.data()), name_size});
    const std::uint8_t bit = mutation_field_bit(field);
    if (bit == 0U || (fields & bit) != 0U) {
      return ConfigurationMutationParseStatus::invalid_schema;
    }
    fields |= bit;
    const ConfigurationMutationParseStatus field_status =
        parse_mutation_field(reader, field, registry, output);
    if (field_status != ConfigurationMutationParseStatus::ok) {
      return field_status;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return ConfigurationMutationParseStatus::malformed_json;
    }
  }
  constexpr std::uint8_t required = mutation_field_bit(MutationField::expected_revision) |
                                    mutation_field_bit(MutationField::client_request_id) |
                                    mutation_field_bit(MutationField::updates);
  constexpr std::uint8_t allowed = required | mutation_field_bit(MutationField::owner_password);
  return reader.complete() && (fields & required) == required && (fields & ~allowed) == 0U &&
                 !output.updates.entries.empty()
             ? ConfigurationMutationParseStatus::ok
             : ConfigurationMutationParseStatus::invalid_schema;
}

bool parse_configuration_operation_query(std::string_view query,
                                         std::uint64_t& client_request_id) noexcept {
  client_request_id = 0;
  if (query.empty()) {
    return true;
  }
  constexpr std::string_view prefix = "client_request_id=";
  if (!query.starts_with(prefix)) {
    return false;
  }
  query.remove_prefix(prefix.size());
  if (query.empty() || query.front() == '0') {
    return false;
  }
  const auto* end = query.data() + query.size();
  const auto parsed = std::from_chars(query.data(), end, client_request_id);
  return parsed.ec == std::errc{} && parsed.ptr == end &&
         client_request_id <= kMaximumJsonSafeInteger;
}

ConfigurationMutationSubmissionSnapshot ConfigurationMutationMailbox::snapshot(
    const std::uint64_t client_request_id) const noexcept {
  if (client_request_id == 0U || snapshot_.client_request_id == client_request_id) {
    return snapshot_;
  }
  for (const auto& result : previous_) {
    if (result.client_request_id == client_request_id) {
      return result;
    }
  }
  return {};
}

ConfigurationMutationSubmitResult ConfigurationMutationMailbox::submit(
    const ConfigurationMutationUpdates& updates, const std::uint64_t expected_revision,
    const std::uint64_t client_request_id) noexcept {
  if (updates.entries.empty() || pending_.occupied() ||
      snapshot_.state == ConfigurationMutationSubmissionState::queued) {
    return {.status = ConfigurationMutationSubmitStatus::busy, .request_id = snapshot_.request_id};
  }
  auto& pending = pending_.reserve();
  const std::uint64_t request_id = pending.request_id;
  pending.updates = updates;
  pending.expected_revision = expected_revision;
  pending.client_request_id = client_request_id;
  if (snapshot_.state != ConfigurationMutationSubmissionState::idle) {
    std::copy_backward(previous_.begin(), previous_.end() - 1, previous_.end());
    previous_.front() = snapshot_;
  }
  snapshot_ = {
      .state = ConfigurationMutationSubmissionState::queued,
      .status = ConfigurationMutationStatus::none,
      .request_id = request_id,
      .client_request_id = client_request_id,
      .expected_revision = expected_revision,
      .resulting_revision = expected_revision,
  };
  return {.status = ConfigurationMutationSubmitStatus::accepted, .request_id = request_id};
}

bool ConfigurationMutationMailbox::release_to_station(const std::uint64_t request_id) noexcept {
  return snapshot_.state == ConfigurationMutationSubmissionState::queued &&
         pending_.release(request_id);
}

bool ConfigurationMutationMailbox::cancel_submission(const std::uint64_t request_id) noexcept {
  if (snapshot_.state != ConfigurationMutationSubmissionState::queued ||
      !pending_.cancel(request_id)) {
    return false;
  }
  snapshot_ = {};
  return true;
}

bool ConfigurationMutationMailbox::take(ConfigurationMutationSubmissionRequest& output) noexcept {
  return pending_.take(output);
}

ConfigurationMutationExecutionResult execute_configuration_mutation(
    core::ConfigurationService& service, const ConfigurationMutationSubmissionRequest& request,
    const std::span<core::SettingUpdate> scratch) noexcept {
  const core::ConfigurationSnapshot* active = service.current();
  if (active == nullptr) {
    return {};
  }
  if (active->generation != request.expected_revision) {
    return {.status = ConfigurationMutationStatus::revision_conflict,
            .resulting_revision = active->generation};
  }
  if (request.updates.entries.empty() || request.updates.entries.size() > scratch.size()) {
    return {.resulting_revision = active->generation};
  }
  std::size_t update_count{};
  for (const core::ConfigurationEntry& entry : request.updates.entries.values()) {
    const std::span<const std::uint8_t> value = request.updates.value(entry);
    if (value.size() != entry.value_size) {
      return {.resulting_revision = active->generation};
    }
    scratch[update_count++] = {.id = entry.id, .value = value};
  }

  ConfigurationMutationStatus status = ConfigurationMutationStatus::invalid_update;
  switch (service.update(scratch.first(update_count))) {
    case core::ConfigurationTransactionStatus::applied:
      status = ConfigurationMutationStatus::applied;
      break;
    case core::ConfigurationTransactionStatus::invalid_update:
      status = ConfigurationMutationStatus::invalid_update;
      break;
    case core::ConfigurationTransactionStatus::apply_failed:
      status = ConfigurationMutationStatus::apply_failed;
      break;
    case core::ConfigurationTransactionStatus::persistence_failed_rolled_back:
      status = ConfigurationMutationStatus::persistence_failed_rolled_back;
      break;
    case core::ConfigurationTransactionStatus::persistence_outcome_unknown:
      status = ConfigurationMutationStatus::persistence_outcome_unknown;
      break;
    case core::ConfigurationTransactionStatus::rollback_failed:
      status = ConfigurationMutationStatus::rollback_failed;
      break;
  }
  active = service.current();
  return {.status = status, .resulting_revision = active == nullptr ? 0U : active->generation};
}

void ConfigurationMutationMailbox::publish_result(const std::uint64_t request_id,
                                                  const ConfigurationMutationStatus status,
                                                  const std::uint64_t resulting_revision) noexcept {
  if (snapshot_.request_id != request_id ||
      snapshot_.state != ConfigurationMutationSubmissionState::queued) {
    return;
  }
  snapshot_.status = status;
  snapshot_.resulting_revision = resulting_revision;
  snapshot_.state = status == ConfigurationMutationStatus::applied
                        ? ConfigurationMutationSubmissionState::succeeded
                        : ConfigurationMutationSubmissionState::failed;
}

WebStatusApiStatus stream_configuration_mutation_operation_json(
    const ConfigurationMutationSubmissionSnapshot& snapshot, const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const bool encoded =
      writer.append("{\"state\":") && writer.quoted(to_string(snapshot.state)) &&
      writer.append(",\"status\":") && writer.quoted(to_string(snapshot.status)) &&
      writer.append(",\"request_id\":") && writer.unsigned_value(snapshot.request_id) &&
      writer.append(",\"client_request_id\":") &&
      writer.unsigned_value(snapshot.client_request_id) &&
      writer.append(",\"expected_revision\":") &&
      writer.unsigned_value(snapshot.expected_revision) &&
      writer.append(",\"resulting_revision\":") &&
      writer.unsigned_value(snapshot.resulting_revision) && writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

const char* to_string(const ConfigurationMutationParseStatus status) noexcept {
  switch (status) {
    case ConfigurationMutationParseStatus::ok:
      return "ok";
    case ConfigurationMutationParseStatus::malformed_json:
      return "malformed_json";
    case ConfigurationMutationParseStatus::invalid_schema:
      return "invalid_schema";
    case ConfigurationMutationParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
    case ConfigurationMutationParseStatus::unknown_setting:
      return "unknown_setting";
    case ConfigurationMutationParseStatus::ineligible_setting:
      return "ineligible_setting";
    case ConfigurationMutationParseStatus::duplicate_setting:
      return "duplicate_setting";
    case ConfigurationMutationParseStatus::invalid_value:
      return "invalid_value";
  }
  return "invalid";
}

const char* to_string(const ConfigurationMutationSubmissionState state) noexcept {
  switch (state) {
    case ConfigurationMutationSubmissionState::idle:
      return "idle";
    case ConfigurationMutationSubmissionState::queued:
      return "queued";
    case ConfigurationMutationSubmissionState::succeeded:
      return "succeeded";
    case ConfigurationMutationSubmissionState::failed:
      return "failed";
  }
  return "invalid";
}

const char* to_string(const ConfigurationMutationStatus status) noexcept {
  switch (status) {
    case ConfigurationMutationStatus::none:
      return "none";
    case ConfigurationMutationStatus::applied:
      return "applied";
    case ConfigurationMutationStatus::revision_conflict:
      return "revision_conflict";
    case ConfigurationMutationStatus::invalid_update:
      return "invalid_update";
    case ConfigurationMutationStatus::apply_failed:
      return "apply_failed";
    case ConfigurationMutationStatus::persistence_failed_rolled_back:
      return "persistence_failed_rolled_back";
    case ConfigurationMutationStatus::persistence_outcome_unknown:
      return "persistence_outcome_unknown";
    case ConfigurationMutationStatus::rollback_failed:
      return "rollback_failed";
  }
  return "invalid";
}

const char* to_string(const ConfigurationMutationSubmitStatus status) noexcept {
  return status == ConfigurationMutationSubmitStatus::accepted ? "accepted" : "busy";
}

}  // namespace enenra::web
