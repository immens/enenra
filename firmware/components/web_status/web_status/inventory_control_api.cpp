#include "enenra/web/inventory_control_api.h"

#include <array>
#include <limits>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "json_reader.h"
#include "json_writer.h"

namespace enenra::web {
namespace {

using detail::JsonReader;
using detail::JsonReadStatus;

constexpr std::size_t kMaximumFieldNameBytes = 32U;
constexpr std::uint64_t kMaximumJsonSafeInteger = 9'007'199'254'740'991ULL;

enum class Field : std::uint8_t {
  expected_generation,
  client_request_id,
  owner_password,
  invalid,
};

[[nodiscard]] Field classify_field(const std::string_view name) noexcept {
  if (name == "expected_generation") {
    return Field::expected_generation;
  }
  if (name == "client_request_id") {
    return Field::client_request_id;
  }
  if (name == "owner_password") {
    return Field::owner_password;
  }
  return Field::invalid;
}

[[nodiscard]] constexpr std::uint8_t field_bit(const Field field) noexcept {
  return field == Field::invalid ? 0U
                                 : static_cast<std::uint8_t>(1U << static_cast<unsigned>(field));
}

[[nodiscard]] InventoryControlParseStatus map_json_status(const JsonReadStatus status) noexcept {
  return status == JsonReadStatus::capacity_exceeded
             ? InventoryControlParseStatus::decoded_value_too_long
             : InventoryControlParseStatus::malformed_json;
}

[[nodiscard]] InventoryControlParseStatus parse_field(
    JsonReader& reader, const Field field, ParsedInventoryControlRequest& output) noexcept {
  switch (field) {
    case Field::expected_generation:
      return reader.unsigned_value(output.expected_generation) &&
                     output.expected_generation <= kMaximumJsonSafeInteger
                 ? InventoryControlParseStatus::ok
                 : InventoryControlParseStatus::invalid_value;
    case Field::client_request_id:
      return reader.unsigned_value(output.client_request_id) && output.client_request_id != 0U &&
                     output.client_request_id <= kMaximumJsonSafeInteger
                 ? InventoryControlParseStatus::ok
                 : InventoryControlParseStatus::invalid_value;
    case Field::owner_password: {
      const JsonReadStatus status =
          reader.in_place_string(auth::kMaximumOwnerPasswordBytes, output.owner_password);
      return status == JsonReadStatus::ok ? InventoryControlParseStatus::ok
                                          : map_json_status(status);
    }
    case Field::invalid:
      return InventoryControlParseStatus::invalid_schema;
  }
  return InventoryControlParseStatus::invalid_schema;
}

}  // namespace

InventoryControlParseStatus parse_inventory_control_request(
    const std::span<std::uint8_t> body, ParsedInventoryControlRequest& output) noexcept {
  output = {};
  if (body.empty() || body.size() > kMaximumInventoryControlRequestBytes) {
    return body.empty() ? InventoryControlParseStatus::malformed_json
                        : InventoryControlParseStatus::decoded_value_too_long;
  }
  JsonReader reader{body};
  if (!reader.consume('{') || reader.consume('}')) {
    return InventoryControlParseStatus::invalid_schema;
  }

  std::uint8_t fields{};
  std::array<std::uint8_t, kMaximumFieldNameBytes> field_name{};
  while (true) {
    std::size_t name_size{};
    const JsonReadStatus name_status = reader.string(field_name, field_name.size(), name_size);
    if (name_status != JsonReadStatus::ok || !reader.consume(':')) {
      return map_json_status(name_status);
    }
    const Field field =
        classify_field({reinterpret_cast<const char*>(field_name.data()), name_size});
    const std::uint8_t bit = field_bit(field);
    if (bit == 0U || (fields & bit) != 0U) {
      return InventoryControlParseStatus::invalid_schema;
    }
    fields |= bit;
    const InventoryControlParseStatus field_status = parse_field(reader, field, output);
    if (field_status != InventoryControlParseStatus::ok) {
      return field_status;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return InventoryControlParseStatus::malformed_json;
    }
  }
  constexpr std::uint8_t required =
      field_bit(Field::expected_generation) | field_bit(Field::client_request_id);
  constexpr std::uint8_t allowed = required | field_bit(Field::owner_password);
  return reader.complete() && (fields & required) == required && (fields & ~allowed) == 0U
             ? InventoryControlParseStatus::ok
             : InventoryControlParseStatus::invalid_schema;
}

InventoryControlSubmitResult InventoryControlMailbox::submit(
    const InventoryControlCommand command, const std::uint64_t expected_generation,
    const std::uint64_t client_request_id) noexcept {
  if (client_request_id == 0U || pending_reserved_ || pending_available_ ||
      snapshot_.state == InventoryControlSubmissionState::queued) {
    return {.status = InventoryControlSubmitStatus::busy, .request_id = snapshot_.request_id};
  }
  const std::uint64_t request_id =
      last_request_id_ == std::numeric_limits<std::uint64_t>::max() ? 1U : last_request_id_ + 1U;
  last_request_id_ = request_id;
  pending_ = {.command = command,
              .request_id = request_id,
              .expected_generation = expected_generation,
              .client_request_id = client_request_id};
  snapshot_ = {.command = command,
               .state = InventoryControlSubmissionState::queued,
               .status = InventoryControlExecutionStatus::none,
               .request_id = request_id,
               .client_request_id = client_request_id,
               .expected_generation = expected_generation};
  pending_reserved_ = true;
  pending_available_ = false;
  return {.status = InventoryControlSubmitStatus::accepted, .request_id = request_id};
}

InventoryControlExecutionStatus execute_inventory_control_request(
    core::SystemControl& control, const core::AcceptedInventory* const authoritative,
    const InventoryControlSubmissionRequest& request) noexcept {
  if (authoritative == nullptr) {
    return InventoryControlExecutionStatus::no_authoritative_inventory;
  }
  const core::SystemControlSnapshot snapshot = control.snapshot();
  if (authoritative->generation != request.expected_generation ||
      ((request.command == InventoryControlCommand::accept ||
        request.command == InventoryControlCommand::reject) &&
       snapshot.base_generation != request.expected_generation)) {
    return InventoryControlExecutionStatus::generation_conflict;
  }
  core::SystemControlStatus status = core::SystemControlStatus::invalid_state;
  switch (request.command) {
    case InventoryControlCommand::rescan:
      status = control.request_rescan();
      break;
    case InventoryControlCommand::accept:
      status = control.request_accept();
      break;
    case InventoryControlCommand::reject:
      status = control.request_reject();
      break;
  }
  return status == core::SystemControlStatus::ok ? InventoryControlExecutionStatus::accepted
                                                 : InventoryControlExecutionStatus::invalid_state;
}

bool InventoryControlMailbox::release_to_station(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || snapshot_.request_id != request_id ||
      snapshot_.state != InventoryControlSubmissionState::queued) {
    return false;
  }
  pending_reserved_ = false;
  pending_available_ = true;
  return true;
}

bool InventoryControlMailbox::cancel_submission(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || snapshot_.request_id != request_id ||
      snapshot_.state != InventoryControlSubmissionState::queued) {
    return false;
  }
  pending_ = {};
  snapshot_ = {};
  pending_reserved_ = false;
  pending_available_ = false;
  return true;
}

bool InventoryControlMailbox::take(InventoryControlSubmissionRequest& output) noexcept {
  if (!pending_available_) {
    return false;
  }
  output = pending_;
  pending_ = {};
  pending_available_ = false;
  return true;
}

void InventoryControlMailbox::publish_result(
    const std::uint64_t request_id, const InventoryControlExecutionStatus status) noexcept {
  if (snapshot_.request_id != request_id ||
      snapshot_.state != InventoryControlSubmissionState::queued) {
    return;
  }
  snapshot_.status = status;
  snapshot_.state = status == InventoryControlExecutionStatus::accepted
                        ? InventoryControlSubmissionState::accepted
                        : InventoryControlSubmissionState::rejected;
}

WebStatusApiStatus stream_inventory_control_operation_json(
    const InventoryControlSubmissionSnapshot& snapshot, const JsonChunkSink sink) noexcept {
  detail::JsonWriter writer{sink};
  const bool encoded =
      writer.append("{\"command\":") && writer.quoted(to_string(snapshot.command)) &&
      writer.append(",\"state\":") && writer.quoted(to_string(snapshot.state)) &&
      writer.append(",\"status\":") && writer.quoted(to_string(snapshot.status)) &&
      writer.append(",\"request_id\":") && writer.unsigned_value(snapshot.request_id) &&
      writer.append(",\"client_request_id\":") &&
      writer.unsigned_value(snapshot.client_request_id) &&
      writer.append(",\"expected_generation\":") &&
      writer.unsigned_value(snapshot.expected_generation) && writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

const char* to_string(const InventoryControlCommand command) noexcept {
  switch (command) {
    case InventoryControlCommand::rescan:
      return "rescan";
    case InventoryControlCommand::accept:
      return "accept";
    case InventoryControlCommand::reject:
      return "reject";
  }
  return "invalid";
}

const char* to_string(const InventoryControlParseStatus status) noexcept {
  switch (status) {
    case InventoryControlParseStatus::ok:
      return "ok";
    case InventoryControlParseStatus::malformed_json:
      return "malformed_json";
    case InventoryControlParseStatus::invalid_schema:
      return "invalid_schema";
    case InventoryControlParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
    case InventoryControlParseStatus::invalid_value:
      return "invalid_value";
  }
  return "invalid";
}

const char* to_string(const InventoryControlSubmissionState state) noexcept {
  switch (state) {
    case InventoryControlSubmissionState::idle:
      return "idle";
    case InventoryControlSubmissionState::queued:
      return "queued";
    case InventoryControlSubmissionState::accepted:
      return "accepted";
    case InventoryControlSubmissionState::rejected:
      return "rejected";
  }
  return "invalid";
}

const char* to_string(const InventoryControlExecutionStatus status) noexcept {
  switch (status) {
    case InventoryControlExecutionStatus::none:
      return "none";
    case InventoryControlExecutionStatus::accepted:
      return "accepted";
    case InventoryControlExecutionStatus::generation_conflict:
      return "generation_conflict";
    case InventoryControlExecutionStatus::invalid_state:
      return "invalid_state";
    case InventoryControlExecutionStatus::no_authoritative_inventory:
      return "no_authoritative_inventory";
  }
  return "invalid";
}

const char* to_string(const InventoryControlSubmitStatus status) noexcept {
  return status == InventoryControlSubmitStatus::accepted ? "accepted" : "busy";
}

}  // namespace enenra::web
