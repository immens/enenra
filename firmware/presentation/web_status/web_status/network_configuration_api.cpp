#include "enenra/web/network_configuration_api.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/json/json.h"
#include "ipv4_json.h"

namespace enenra::web {
namespace {

using JsonReader = json::Reader;
using JsonReadStatus = json::ReadStatus;

constexpr std::size_t kMaximumFieldNameBytes = 32U;
constexpr std::uint64_t kMaximumJsonSafeInteger = 9'007'199'254'740'991ULL;
constexpr std::uint16_t kOwnerPasswordBit = 1U << 2U;
constexpr std::uint16_t kCredentialFieldMask =
    (1U << 0U) | (1U << 1U) | (1U << 3U) | (1U << 4U) | (1U << 5U);
constexpr std::uint16_t kProfileFieldMask = (1U << 0U) | (1U << 1U) | (1U << 6U) | (1U << 7U) |
                                            (1U << 8U) | (1U << 9U) | (1U << 10U) | (1U << 11U);

enum class Field : std::uint8_t {
  expected_revision,
  client_request_id,
  owner_password,
  ssid,
  passphrase,
  hidden,
  assignment,
  address,
  prefix_length,
  gateway,
  dns_servers,
  sntp_servers,
  invalid,
};

[[nodiscard]] Field classify_field(const std::string_view name) noexcept {
  if (name == "expected_revision") {
    return Field::expected_revision;
  }
  if (name == "client_request_id") {
    return Field::client_request_id;
  }
  if (name == "owner_password") {
    return Field::owner_password;
  }
  if (name == "ssid") {
    return Field::ssid;
  }
  if (name == "passphrase") {
    return Field::passphrase;
  }
  if (name == "hidden") {
    return Field::hidden;
  }
  if (name == "assignment") {
    return Field::assignment;
  }
  if (name == "address") {
    return Field::address;
  }
  if (name == "prefix_length") {
    return Field::prefix_length;
  }
  if (name == "gateway") {
    return Field::gateway;
  }
  if (name == "dns_servers") {
    return Field::dns_servers;
  }
  if (name == "sntp_servers") {
    return Field::sntp_servers;
  }
  return Field::invalid;
}

[[nodiscard]] constexpr std::uint16_t field_bit(const Field field) noexcept {
  return field == Field::invalid ? 0U
                                 : static_cast<std::uint16_t>(1U << static_cast<unsigned>(field));
}

[[nodiscard]] NetworkConfigurationParseStatus map_json_status(
    const JsonReadStatus status) noexcept {
  return status == JsonReadStatus::capacity_exceeded
             ? NetworkConfigurationParseStatus::decoded_value_too_long
             : NetworkConfigurationParseStatus::malformed_json;
}

[[nodiscard]] NetworkConfigurationParseStatus parse_text(
    JsonReader& reader, const std::size_t maximum_size, std::string_view& output,
    std::array<std::uint8_t, 254>& scratch) noexcept {
  std::size_t size{};
  const JsonReadStatus status = reader.string(scratch, maximum_size, size);
  if (status != JsonReadStatus::ok) {
    return map_json_status(status);
  }
  output = {reinterpret_cast<const char*>(scratch.data()), size};
  return NetworkConfigurationParseStatus::ok;
}

[[nodiscard]] NetworkConfigurationParseStatus parse_ip_array(
    JsonReader& reader, network::DnsServerList& output,
    std::array<std::uint8_t, 254>& scratch) noexcept {
  if (!reader.consume('[')) {
    return NetworkConfigurationParseStatus::invalid_schema;
  }
  if (reader.consume(']')) {
    return NetworkConfigurationParseStatus::ok;
  }
  while (true) {
    std::string_view text;
    const NetworkConfigurationParseStatus text_status = parse_text(reader, 15U, text, scratch);
    network::Ipv4Address address{};
    if (text_status != NetworkConfigurationParseStatus::ok ||
        !network::parse_ipv4_address(text, address)) {
      return NetworkConfigurationParseStatus::invalid_value;
    }
    if (!output.push_back(address)) {
      return NetworkConfigurationParseStatus::decoded_value_too_long;
    }
    if (reader.consume(']')) {
      return NetworkConfigurationParseStatus::ok;
    }
    if (!reader.consume(',')) {
      return NetworkConfigurationParseStatus::malformed_json;
    }
  }
}

[[nodiscard]] NetworkConfigurationParseStatus parse_sntp_array(
    JsonReader& reader, network::SntpServerList& output,
    std::array<std::uint8_t, 254>& scratch) noexcept {
  if (!reader.consume('[')) {
    return NetworkConfigurationParseStatus::invalid_schema;
  }
  if (reader.consume(']')) {
    return NetworkConfigurationParseStatus::ok;
  }
  while (true) {
    std::string_view text;
    const NetworkConfigurationParseStatus text_status =
        parse_text(reader, network::kMaximumSntpServerLength, text, scratch);
    network::SntpServerName server{};
    if (text_status != NetworkConfigurationParseStatus::ok || !server.assign(text) ||
        !output.push_back(server)) {
      return text_status == NetworkConfigurationParseStatus::ok
                 ? NetworkConfigurationParseStatus::decoded_value_too_long
                 : text_status;
    }
    if (reader.consume(']')) {
      return NetworkConfigurationParseStatus::ok;
    }
    if (!reader.consume(',')) {
      return NetworkConfigurationParseStatus::malformed_json;
    }
  }
}

// The explicit schema switch keeps type/capacity policy beside each wire field.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] NetworkConfigurationParseStatus parse_field(
    JsonReader& reader, const Field field, ParsedNetworkConfigurationRequest& output,
    std::array<std::uint8_t, 254>& scratch) noexcept {
  std::string_view text;
  switch (field) {
    case Field::expected_revision: {
      return reader.unsigned_value(output.expected_revision)
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_schema;
    }
    case Field::client_request_id: {
      return reader.unsigned_value(output.client_request_id) && output.client_request_id != 0U &&
                     output.client_request_id <= kMaximumJsonSafeInteger
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_value;
    }
    case Field::owner_password: {
      const JsonReadStatus status =
          reader.in_place_string(auth::kMaximumOwnerPasswordBytes, output.owner_password);
      return status == JsonReadStatus::ok ? NetworkConfigurationParseStatus::ok
                                          : map_json_status(status);
    }
    case Field::ssid: {
      const auto status = parse_text(reader, network::kMaximumStationSsidLength, text, scratch);
      if (status != NetworkConfigurationParseStatus::ok) {
        return status;
      }
      return output.candidate.credentials.ssid.assign(text)
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_value;
    }
    case Field::passphrase: {
      const auto status =
          parse_text(reader, network::kMaximumStationPassphraseLength, text, scratch);
      if (status != NetworkConfigurationParseStatus::ok) {
        return status;
      }
      return output.candidate.credentials.passphrase.assign(text)
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_value;
    }
    case Field::hidden:
      return reader.boolean(output.candidate.credentials.hidden)
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_schema;
    case Field::assignment: {
      const auto status = parse_text(reader, 6U, text, scratch);
      if (status != NetworkConfigurationParseStatus::ok) {
        return status;
      }
      if (text == "dhcp") {
        output.candidate.profile.assignment = network::IpAssignmentMode::dhcp;
      } else if (text == "static") {
        output.candidate.profile.assignment = network::IpAssignmentMode::static_ipv4;
      } else {
        return NetworkConfigurationParseStatus::invalid_value;
      }
      return NetworkConfigurationParseStatus::ok;
    }
    case Field::address: {
      const auto status = parse_text(reader, 15U, text, scratch);
      if (status != NetworkConfigurationParseStatus::ok) {
        return status;
      }
      return network::parse_ipv4_address(text, output.candidate.profile.static_ipv4.address)
                 ? NetworkConfigurationParseStatus::ok
                 : NetworkConfigurationParseStatus::invalid_value;
    }
    case Field::prefix_length: {
      std::uint64_t value{};
      if (!reader.unsigned_value(value) || value > std::numeric_limits<std::uint8_t>::max()) {
        return NetworkConfigurationParseStatus::invalid_value;
      }
      output.candidate.profile.static_ipv4.prefix_length = static_cast<std::uint8_t>(value);
      return NetworkConfigurationParseStatus::ok;
    }
    case Field::gateway: {
      if (reader.next_is('n')) {
        if (!reader.null_value()) {
          return NetworkConfigurationParseStatus::malformed_json;
        }
        output.candidate.profile.static_ipv4.gateway = {};
        return NetworkConfigurationParseStatus::ok;
      }
      const auto status = parse_text(reader, 15U, text, scratch);
      if (status != NetworkConfigurationParseStatus::ok ||
          !network::parse_ipv4_address(text, output.candidate.profile.static_ipv4.gateway.value)) {
        if (status != NetworkConfigurationParseStatus::ok) {
          return status;
        }
        return NetworkConfigurationParseStatus::invalid_value;
      }
      output.candidate.profile.static_ipv4.gateway.present = true;
      return NetworkConfigurationParseStatus::ok;
    }
    case Field::dns_servers:
      return parse_ip_array(reader, output.candidate.profile.static_ipv4.dns_servers, scratch);
    case Field::sntp_servers:
      return parse_sntp_array(reader, output.candidate.profile.explicit_sntp_servers, scratch);
    case Field::invalid:
      return NetworkConfigurationParseStatus::invalid_schema;
  }
  return NetworkConfigurationParseStatus::invalid_schema;
}

[[nodiscard]] NetworkConfigurationParseStatus validate_parsed_request(
    const network::NetworkConfigurationChange change, const std::uint16_t fields,
    const bool complete, const ParsedNetworkConfigurationRequest& output) noexcept {
  const std::uint16_t required = change == network::NetworkConfigurationChange::credentials
                                     ? kCredentialFieldMask
                                     : kProfileFieldMask;
  if (!complete || (fields & required) != required ||
      (fields & ~static_cast<std::uint16_t>(required | kOwnerPasswordBit)) != 0U) {
    return NetworkConfigurationParseStatus::invalid_schema;
  }
  const bool valid = change == network::NetworkConfigurationChange::credentials
                         ? network::validate_station_network_configuration(output.candidate) ==
                               network::NetworkConfigurationStatus::ok
                         : network::validate_network_profile(output.candidate.profile) ==
                               network::NetworkProfileStatus::ok;
  return valid ? NetworkConfigurationParseStatus::ok
               : NetworkConfigurationParseStatus::invalid_value;
}

}  // namespace

NetworkConfigurationParseStatus parse_network_configuration_request(
    const network::NetworkConfigurationChange change, const std::span<std::uint8_t> body,
    ParsedNetworkConfigurationRequest& output) noexcept {
  output = {};
  if (body.empty() || body.size() > kMaximumNetworkConfigurationRequestBytes) {
    return body.empty() ? NetworkConfigurationParseStatus::malformed_json
                        : NetworkConfigurationParseStatus::decoded_value_too_long;
  }
  JsonReader reader{body};
  if (!reader.consume('{') || reader.consume('}')) {
    return NetworkConfigurationParseStatus::invalid_schema;
  }

  std::uint16_t fields{};
  std::array<std::uint8_t, kMaximumFieldNameBytes> field_name{};
  std::array<std::uint8_t, 254> scratch{};
  while (true) {
    std::size_t name_size{};
    const JsonReadStatus name_status = reader.string(field_name, field_name.size(), name_size);
    if (name_status != JsonReadStatus::ok || !reader.consume(':')) {
      return name_status == JsonReadStatus::capacity_exceeded
                 ? NetworkConfigurationParseStatus::decoded_value_too_long
                 : NetworkConfigurationParseStatus::malformed_json;
    }
    const Field field =
        classify_field({reinterpret_cast<const char*>(field_name.data()), name_size});
    const std::uint16_t bit = field_bit(field);
    if (bit == 0U || (fields & bit) != 0U) {
      return NetworkConfigurationParseStatus::invalid_schema;
    }
    fields |= bit;
    const NetworkConfigurationParseStatus field_status =
        parse_field(reader, field, output, scratch);
    if (field_status != NetworkConfigurationParseStatus::ok) {
      return field_status;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return NetworkConfigurationParseStatus::malformed_json;
    }
  }
  return validate_parsed_request(change, fields, reader.complete(), output);
}

network::NetworkConfigurationStatus compose_network_configuration_candidate(
    const network::NetworkConfigurationChange change,
    const ParsedNetworkConfigurationRequest& request, const core::ConfigurationSnapshot& active,
    network::StationNetworkConfiguration& output) noexcept {
  const network::NetworkConfigurationStatus read =
      network::read_network_configuration(active, output);
  if (read != network::NetworkConfigurationStatus::ok) {
    output = {};
    return read;
  }
  if (change == network::NetworkConfigurationChange::credentials) {
    output.credentials = request.candidate.credentials;
  } else {
    output.profile = request.candidate.profile;
  }
  return network::validate_station_network_configuration(output);
}

NetworkConfigurationSubmitResult NetworkConfigurationMailbox::submit(
    const network::StationNetworkConfiguration& candidate,
    const network::NetworkConfigurationChange change, const std::uint64_t expected_revision,
    const std::uint64_t client_request_id) noexcept {
  if (pending_reserved_ || pending_available_ ||
      snapshot_.state == NetworkConfigurationSubmissionState::queued ||
      snapshot_.state == NetworkConfigurationSubmissionState::trial ||
      snapshot_.state == NetworkConfigurationSubmissionState::committing) {
    return {.status = NetworkConfigurationSubmitStatus::busy, .request_id = snapshot_.request_id};
  }
  const std::uint64_t request_id =
      last_request_id_ == std::numeric_limits<std::uint64_t>::max() ? 1U : last_request_id_ + 1U;
  last_request_id_ = request_id;
  pending_ = {
      .candidate = candidate,
      .change = change,
      .request_id = request_id,
      .expected_revision = expected_revision,
      .client_request_id = client_request_id,
  };
  pending_reserved_ = true;
  pending_available_ = false;
  snapshot_ = {.state = NetworkConfigurationSubmissionState::queued,
               .operation = {.expected_generation = expected_revision,
                             .resulting_generation = expected_revision},
               .request_id = request_id,
               .client_request_id = client_request_id};
  return {.status = NetworkConfigurationSubmitStatus::accepted, .request_id = request_id};
}

bool NetworkConfigurationMailbox::release_to_station(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || snapshot_.request_id != request_id ||
      snapshot_.state != NetworkConfigurationSubmissionState::queued) {
    return false;
  }
  pending_reserved_ = false;
  pending_available_ = true;
  return true;
}

bool NetworkConfigurationMailbox::cancel_submission(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || snapshot_.request_id != request_id ||
      snapshot_.state != NetworkConfigurationSubmissionState::queued) {
    return false;
  }
  pending_ = {};
  snapshot_ = {};
  pending_reserved_ = false;
  pending_available_ = false;
  return true;
}

bool NetworkConfigurationMailbox::take(NetworkConfigurationSubmissionRequest& output) noexcept {
  if (!pending_available_) {
    return false;
  }
  output = pending_;
  pending_ = {};
  pending_available_ = false;
  return true;
}

void NetworkConfigurationMailbox::publish_start(
    const std::uint64_t request_id,
    const network::NetworkConfigurationStartResult& result) noexcept {
  if (snapshot_.request_id != request_id ||
      snapshot_.state != NetworkConfigurationSubmissionState::queued) {
    return;
  }
  snapshot_.start_result_available = true;
  snapshot_.start_status = result.status;
  snapshot_.operation.operation_id = result.operation_id;
  snapshot_.operation.runtime_status = result.runtime_status;
  snapshot_.operation.platform_failure = result.platform_failure;
  snapshot_.operation.detail = result.detail;
  snapshot_.state = result.started() ? NetworkConfigurationSubmissionState::trial
                                     : NetworkConfigurationSubmissionState::rejected;
}

void NetworkConfigurationMailbox::publish_operation(
    const network::NetworkConfigurationOperationSnapshot& operation) noexcept {
  if (!snapshot_.start_result_available ||
      snapshot_.start_status != network::NetworkConfigurationStartStatus::started ||
      operation.operation_id != snapshot_.operation.operation_id) {
    return;
  }
  snapshot_.operation = operation;
  switch (operation.state) {
    case network::NetworkConfigurationOperationState::idle:
      return;
    case network::NetworkConfigurationOperationState::trial:
      snapshot_.state = NetworkConfigurationSubmissionState::trial;
      return;
    case network::NetworkConfigurationOperationState::committing:
      snapshot_.state = NetworkConfigurationSubmissionState::committing;
      return;
    case network::NetworkConfigurationOperationState::succeeded:
      snapshot_.state = NetworkConfigurationSubmissionState::succeeded;
      return;
    case network::NetworkConfigurationOperationState::failed:
      snapshot_.state = NetworkConfigurationSubmissionState::failed;
      return;
  }
}

WebStatusApiStatus stream_network_configuration_operation_json(
    const NetworkConfigurationSubmissionSnapshot& snapshot, const std::string_view mdns_name,
    const network::OptionalIpv4Address& station_ipv4, const JsonChunkSink sink) noexcept {
  json::Writer writer{sink};
  const auto& operation = snapshot.operation;
  const bool include_address =
      snapshot.state == NetworkConfigurationSubmissionState::succeeded && station_ipv4.present;
  bool ok = writer.append("{\"state\":") && writer.quoted(to_string(snapshot.state)) &&
            writer.append(",\"request_id\":") && writer.unsigned_value(snapshot.request_id) &&
            writer.append(",\"client_request_id\":") &&
            writer.unsigned_value(snapshot.client_request_id) &&
            writer.append(",\"start_status\":");
  ok = ok &&
       (snapshot.start_result_available ? writer.quoted(network::to_string(snapshot.start_status))
                                        : writer.append("null"));
  ok = ok && writer.append(",\"operation_id\":") && writer.unsigned_value(operation.operation_id) &&
       writer.append(",\"status\":") && writer.quoted(network::to_string(operation.status)) &&
       writer.append(",\"runtime_status\":") &&
       writer.quoted(network::to_string(operation.runtime_status)) &&
       writer.append(",\"platform_failure\":") &&
       writer.quoted(network::to_string(operation.platform_failure)) &&
       writer.append(",\"expected_revision\":") &&
       writer.unsigned_value(operation.expected_generation) &&
       writer.append(",\"resulting_revision\":") &&
       writer.unsigned_value(operation.resulting_generation) && writer.append(",\"detail\":") &&
       writer.unsigned_value(operation.detail) && writer.append(",\"mdns_name\":") &&
       writer.quoted(mdns_name) && writer.append(",\"station_ipv4\":") &&
       (include_address ? append_ipv4(writer, station_ipv4.value) : writer.append("null")) &&
       writer.append("}");
  return ok && writer.finish() ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

const char* to_string(const NetworkConfigurationParseStatus status) noexcept {
  switch (status) {
    case NetworkConfigurationParseStatus::ok:
      return "ok";
    case NetworkConfigurationParseStatus::malformed_json:
      return "malformed_json";
    case NetworkConfigurationParseStatus::invalid_schema:
      return "invalid_schema";
    case NetworkConfigurationParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
    case NetworkConfigurationParseStatus::invalid_value:
      return "invalid_value";
  }
  return "invalid";
}

const char* to_string(const NetworkConfigurationSubmissionState state) noexcept {
  switch (state) {
    case NetworkConfigurationSubmissionState::idle:
      return "idle";
    case NetworkConfigurationSubmissionState::queued:
      return "queued";
    case NetworkConfigurationSubmissionState::rejected:
      return "rejected";
    case NetworkConfigurationSubmissionState::trial:
      return "trial";
    case NetworkConfigurationSubmissionState::committing:
      return "committing";
    case NetworkConfigurationSubmissionState::succeeded:
      return "succeeded";
    case NetworkConfigurationSubmissionState::failed:
      return "failed";
  }
  return "invalid";
}

const char* to_string(const NetworkConfigurationSubmitStatus status) noexcept {
  return status == NetworkConfigurationSubmitStatus::accepted ? "accepted" : "busy";
}

}  // namespace enenra::web
