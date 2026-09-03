#include "enenra/web/maintenance_api.h"

#include <array>
#include <limits>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonReader = json::Reader;
using JsonReadStatus = json::ReadStatus;

constexpr std::size_t kMaximumFieldNameBytes = 32U;
constexpr std::size_t kMaximumOperationNameBytes = 48U;
constexpr std::size_t kIdentityTextBytes = 18U;
constexpr std::uint64_t kMaximumJsonSafeInteger = 9'007'199'254'740'991ULL;

enum class Field : std::uint8_t {
  instance,
  operation,
  client_request_id,
  owner_password,
  value,
  confirmed,
  invalid,
};

[[nodiscard]] Field classify_field(const std::string_view name) noexcept {
  if (name == "instance") {
    return Field::instance;
  }
  if (name == "operation") {
    return Field::operation;
  }
  if (name == "client_request_id") {
    return Field::client_request_id;
  }
  if (name == "owner_password") {
    return Field::owner_password;
  }
  if (name == "value") {
    return Field::value;
  }
  if (name == "confirmed") {
    return Field::confirmed;
  }
  return Field::invalid;
}

[[nodiscard]] constexpr std::uint8_t field_bit(const Field field) noexcept {
  return field == Field::invalid ? 0U
                                 : static_cast<std::uint8_t>(1U << static_cast<unsigned>(field));
}

[[nodiscard]] MaintenanceParseStatus map_json_status(const JsonReadStatus status) noexcept {
  return status == JsonReadStatus::capacity_exceeded
             ? MaintenanceParseStatus::decoded_value_too_long
             : MaintenanceParseStatus::malformed_json;
}

[[nodiscard]] bool parse_identity(const std::string_view text, std::uint64_t& output) noexcept {
  if (text.size() != kIdentityTextBytes || text[0] != '0' || text[1] != 'x') {
    return false;
  }
  std::uint64_t value{};
  for (const char character : text.substr(2U)) {
    std::uint8_t nibble{};
    if (character >= '0' && character <= '9') {
      nibble = static_cast<std::uint8_t>(character - '0');
    } else if (character >= 'A' && character <= 'F') {
      nibble = static_cast<std::uint8_t>(character - 'A' + 10);
    } else if (character >= 'a' && character <= 'f') {
      nibble = static_cast<std::uint8_t>(character - 'a' + 10);
    } else {
      return false;
    }
    value = (value << 4U) | nibble;
  }
  output = value;
  return value != 0U;
}

[[nodiscard]] core::MaintenanceOperation parse_operation(const std::string_view text) noexcept {
  for (std::uint8_t value = static_cast<std::uint8_t>(core::MaintenanceOperation::none) + 1U;
       value < static_cast<std::uint8_t>(core::MaintenanceOperation::count); ++value) {
    const auto operation = static_cast<core::MaintenanceOperation>(value);
    if (core::to_string(operation) == text) {
      return operation;
    }
  }
  return core::MaintenanceOperation::none;
}

[[nodiscard]] MaintenanceParseStatus parse_field(JsonReader& reader, const Field field,
                                                 ParsedMaintenanceRequest& output) noexcept {
  switch (field) {
    case Field::instance: {
      std::array<std::uint8_t, kIdentityTextBytes> text{};
      std::size_t size{};
      const JsonReadStatus status = reader.string(text, text.size(), size);
      if (status != JsonReadStatus::ok) {
        return map_json_status(status);
      }
      return parse_identity({reinterpret_cast<const char*>(text.data()), size}, output.instance_id)
                 ? MaintenanceParseStatus::ok
                 : MaintenanceParseStatus::invalid_value;
    }
    case Field::operation: {
      std::array<std::uint8_t, kMaximumOperationNameBytes> text{};
      std::size_t size{};
      const JsonReadStatus status = reader.string(text, text.size(), size);
      if (status != JsonReadStatus::ok) {
        return map_json_status(status);
      }
      output.operation = parse_operation({reinterpret_cast<const char*>(text.data()), size});
      return output.operation == core::MaintenanceOperation::none
                 ? MaintenanceParseStatus::invalid_value
                 : MaintenanceParseStatus::ok;
    }
    case Field::client_request_id:
      return reader.unsigned_value(output.client_request_id) && output.client_request_id != 0U &&
                     output.client_request_id <= kMaximumJsonSafeInteger
                 ? MaintenanceParseStatus::ok
                 : MaintenanceParseStatus::invalid_value;
    case Field::owner_password: {
      const JsonReadStatus status =
          reader.in_place_string(auth::kMaximumOwnerPasswordBytes, output.owner_password);
      return status == JsonReadStatus::ok ? MaintenanceParseStatus::ok : map_json_status(status);
    }
    case Field::value: {
      std::uint64_t value{};
      if (!reader.unsigned_value(value) || value > 65'535U) {
        return MaintenanceParseStatus::invalid_value;
      }
      output.parameters.value = static_cast<std::uint16_t>(value);
      return MaintenanceParseStatus::ok;
    }
    case Field::confirmed:
      return reader.boolean(output.parameters.confirmed) && output.parameters.confirmed
                 ? MaintenanceParseStatus::ok
                 : MaintenanceParseStatus::invalid_value;
    case Field::invalid:
      return MaintenanceParseStatus::invalid_schema;
  }
  return MaintenanceParseStatus::invalid_schema;
}

[[nodiscard]] MaintenanceSubmissionState submission_state(
    const core::MaintenanceState state) noexcept {
  switch (state) {
    case core::MaintenanceState::unavailable:
    case core::MaintenanceState::idle:
      return MaintenanceSubmissionState::unavailable;
    case core::MaintenanceState::accepted:
      return MaintenanceSubmissionState::accepted;
    case core::MaintenanceState::running:
      return MaintenanceSubmissionState::running;
    case core::MaintenanceState::succeeded:
      return MaintenanceSubmissionState::succeeded;
    case core::MaintenanceState::failed:
      return MaintenanceSubmissionState::failed;
  }
  return MaintenanceSubmissionState::failed;
}

[[nodiscard]] bool append_error(json::Writer& writer, const core::OperationError& error) noexcept {
  return writer.append("{\"status\":") && writer.quoted(core::to_string(error.status)) &&
         writer.append(",\"context\":") && writer.quoted(core::to_string(error.context)) &&
         writer.append(",\"io_operation\":") && writer.quoted(core::to_string(error.operation)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(error.detail) && writer.append("}");
}

[[nodiscard]] bool append_nullable_operation(json::Writer& writer,
                                             const core::MaintenanceOperation operation) noexcept {
  return operation == core::MaintenanceOperation::none ? writer.append("null")
                                                       : writer.quoted(core::to_string(operation));
}

[[nodiscard]] bool append_device(json::Writer& writer,
                                 const core::MaintenanceDeviceCapability& capability,
                                 const core::StationDeviceSnapshot& device) noexcept {
  const core::MaintenanceDiagnostic& maintenance = device.health.maintenance;
  const core::AutomaticCalibrationDiagnostic& asc = device.health.automatic_calibration;
  std::string_view asc_enabled{"null"};
  if (asc.available) {
    asc_enabled = asc.enabled ? "true" : "false";
  }
  if (!writer.append("{\"instance\":") || !writer.hex_identity(device.identity.instance_id) ||
      !writer.append(",\"family\":") || !writer.quoted(device.identity.driver_type) ||
      !writer.append(",\"manufacturer\":") || !writer.quoted(device.identity.manufacturer) ||
      !writer.append(",\"model\":") || !writer.quoted(device.identity.model) ||
      !writer.append(",\"bus\":") || !writer.unsigned_value(device.identity.bus_id) ||
      !writer.append(",\"address\":") || !writer.unsigned_value(device.identity.address) ||
      !writer.append(",\"operations\":[")) {
    return false;
  }
  for (std::size_t index = 0U; index < capability.operations.size(); ++index) {
    if ((index != 0U && !writer.append(",")) ||
        !writer.quoted(core::to_string(capability.operations[index]))) {
      return false;
    }
  }
  return writer.append("],\"automatic_calibration\":{\"supported\":") &&
         writer.append(asc.supported ? "true" : "false") && writer.append(",\"enabled\":") &&
         writer.append(asc_enabled) && writer.append(",\"checked_ms\":") &&
         writer.unsigned_value(asc.checked_ms) && writer.append(",\"last_error\":") &&
         append_error(writer, asc.last_read_error) &&
         writer.append(",\"minimum_reference_ppm\":") &&
         writer.unsigned_value(asc.minimum_reference_ppm) &&
         writer.append(",\"maximum_reference_ppm\":") &&
         writer.unsigned_value(asc.maximum_reference_ppm) &&
         writer.append(",\"preparation_ms\":") && writer.unsigned_value(asc.preparation_ms) &&
         writer.append(",\"reference_schedule\":") &&
         writer.quoted(core::to_string(asc.reference_schedule)) &&
         writer.append("},\"maintenance\":{\"available\":") &&
         writer.append(maintenance.available ? "true" : "false") &&
         writer.append(",\"operation\":") &&
         append_nullable_operation(writer, maintenance.operation) && writer.append(",\"state\":") &&
         writer.quoted(core::to_string(maintenance.state)) && writer.append(",\"result\":") &&
         append_error(writer, maintenance.last_result) && writer.append(",\"requested_ms\":") &&
         writer.unsigned_value(maintenance.requested_ms) && writer.append(",\"started_ms\":") &&
         writer.unsigned_value(maintenance.started_ms) && writer.append(",\"completed_ms\":") &&
         writer.unsigned_value(maintenance.completed_ms) && writer.append(",\"deadline_ms\":") &&
         writer.unsigned_value(maintenance.deadline_ms) &&
         writer.append(",\"outcome_uncertain\":") &&
         writer.append(maintenance.outcome_uncertain ? "true" : "false") && writer.append("}}");
}

[[nodiscard]] bool append_submission(json::Writer& writer,
                                     const MaintenanceSubmissionSnapshot& submission) noexcept {
  return writer.append("{\"state\":") && writer.quoted(to_string(submission.state)) &&
         writer.append(",\"result\":") && append_error(writer, submission.result) &&
         writer.append(",\"request_id\":") && writer.unsigned_value(submission.request_id) &&
         writer.append(",\"client_request_id\":") &&
         writer.unsigned_value(submission.client_request_id) && writer.append(",\"instance\":") &&
         (submission.instance_id == 0U ? writer.append("null")
                                       : writer.hex_identity(submission.instance_id)) &&
         writer.append(",\"operation\":") &&
         append_nullable_operation(writer, submission.operation) &&
         writer.append(",\"requested_ms\":") && writer.unsigned_value(submission.requested_ms) &&
         writer.append(",\"started_ms\":") && writer.unsigned_value(submission.started_ms) &&
         writer.append(",\"outcome_uncertain\":") &&
         writer.append(submission.outcome_uncertain ? "true" : "false") &&
         writer.append(",\"completed_ms\":") && writer.unsigned_value(submission.completed_ms) &&
         writer.append(",\"deadline_ms\":") && writer.unsigned_value(submission.deadline_ms) &&
         writer.append("}");
}

[[nodiscard]] MaintenanceParseStatus validate_fields(const ParsedMaintenanceRequest& output,
                                                     const std::uint8_t fields) noexcept {
  constexpr std::uint8_t required = field_bit(Field::instance) | field_bit(Field::operation) |
                                    field_bit(Field::client_request_id);
  const bool expert =
      output.operation == core::MaintenanceOperation::set_automatic_self_calibration ||
      output.operation == core::MaintenanceOperation::forced_recalibration ||
      output.operation == core::MaintenanceOperation::factory_reset;
  const std::uint8_t required_fields =
      expert ? required | field_bit(Field::value) | field_bit(Field::confirmed) : required;
  const std::uint8_t allowed = required_fields | field_bit(Field::owner_password);
  if ((output.operation == core::MaintenanceOperation::set_automatic_self_calibration &&
       output.parameters.value > 1U) ||
      (output.operation == core::MaintenanceOperation::factory_reset &&
       output.parameters.value != 0U)) {
    return MaintenanceParseStatus::invalid_value;
  }
  return (fields & required_fields) == required_fields && (fields & ~allowed) == 0U
             ? MaintenanceParseStatus::ok
             : MaintenanceParseStatus::invalid_schema;
}

}  // namespace

MaintenanceParseStatus parse_maintenance_request(const std::span<std::uint8_t> body,
                                                 ParsedMaintenanceRequest& output) noexcept {
  output = {};
  if (body.empty() || body.size() > kMaximumMaintenanceRequestBytes) {
    return body.empty() ? MaintenanceParseStatus::malformed_json
                        : MaintenanceParseStatus::decoded_value_too_long;
  }
  JsonReader reader{body};
  if (!reader.consume('{') || reader.consume('}')) {
    return MaintenanceParseStatus::invalid_schema;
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
      return MaintenanceParseStatus::invalid_schema;
    }
    fields |= bit;
    const MaintenanceParseStatus status = parse_field(reader, field, output);
    if (status != MaintenanceParseStatus::ok) {
      return status;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return MaintenanceParseStatus::malformed_json;
    }
  }
  return reader.complete() ? validate_fields(output, fields)
                           : MaintenanceParseStatus::invalid_schema;
}

MaintenanceSubmitResult MaintenanceMailbox::submit(
    const std::uint64_t instance_id, const core::MaintenanceOperation operation,
    const std::uint64_t client_request_id, const core::MaintenanceParameters parameters) noexcept {
  const bool active = snapshot_.state == MaintenanceSubmissionState::queued ||
                      snapshot_.state == MaintenanceSubmissionState::accepted ||
                      snapshot_.state == MaintenanceSubmissionState::running;
  if (instance_id == 0U || operation == core::MaintenanceOperation::none ||
      operation == core::MaintenanceOperation::count || client_request_id == 0U ||
      pending_reserved_ || pending_available_ || active) {
    return {.status = MaintenanceSubmitStatus::busy, .request_id = snapshot_.request_id};
  }
  const std::uint64_t request_id =
      last_request_id_ == std::numeric_limits<std::uint64_t>::max() ? 1U : last_request_id_ + 1U;
  last_request_id_ = request_id;
  pending_ = {.request_id = request_id,
              .client_request_id = client_request_id,
              .instance_id = instance_id,
              .operation = operation,
              .parameters = parameters};
  snapshot_ = {.state = MaintenanceSubmissionState::queued,
               .result = core::operation_error(core::OperationStatus::pending,
                                               core::OperationContext::maintenance),
               .request_id = request_id,
               .client_request_id = client_request_id,
               .instance_id = instance_id,
               .operation = operation};
  pending_reserved_ = true;
  pending_available_ = false;
  return {.status = MaintenanceSubmitStatus::accepted, .request_id = request_id};
}

bool MaintenanceMailbox::release_to_station(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || pending_available_ || request_id != pending_.request_id ||
      snapshot_.state != MaintenanceSubmissionState::queued) {
    return false;
  }
  pending_reserved_ = false;
  pending_available_ = true;
  return true;
}

bool MaintenanceMailbox::cancel_submission(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || pending_available_ || request_id != pending_.request_id ||
      snapshot_.state != MaintenanceSubmissionState::queued) {
    return false;
  }
  pending_ = {};
  snapshot_ = {};
  pending_reserved_ = false;
  return true;
}

bool MaintenanceMailbox::take(MaintenanceSubmissionRequest& output) noexcept {
  if (!pending_available_) {
    return false;
  }
  output = pending_;
  pending_ = {};
  pending_available_ = false;
  return true;
}

void MaintenanceMailbox::publish_admission(const std::uint64_t request_id,
                                           const core::OperationStatus status,
                                           const core::MonotonicTimeMs now_ms) noexcept {
  if (request_id != snapshot_.request_id ||
      (snapshot_.state != MaintenanceSubmissionState::queued &&
       snapshot_.state != MaintenanceSubmissionState::accepted)) {
    return;
  }
  snapshot_.result = core::operation_error(status, core::OperationContext::maintenance);
  snapshot_.requested_ms = now_ms;
  if (status == core::OperationStatus::pending) {
    snapshot_.state = MaintenanceSubmissionState::accepted;
  } else if (status == core::OperationStatus::busy) {
    snapshot_.state = MaintenanceSubmissionState::busy;
  } else if (status == core::OperationStatus::not_ready ||
             status == core::OperationStatus::no_match ||
             status == core::OperationStatus::invalid_state ||
             status == core::OperationStatus::unsupported) {
    snapshot_.state = MaintenanceSubmissionState::unavailable;
  } else {
    snapshot_.state = MaintenanceSubmissionState::failed;
    snapshot_.completed_ms = now_ms;
  }
}

void MaintenanceMailbox::publish_progress(const std::uint64_t request_id,
                                          const core::MaintenanceDiagnostic& diagnostic) noexcept {
  if (request_id != snapshot_.request_id || diagnostic.operation != snapshot_.operation) {
    return;
  }
  snapshot_.state = submission_state(diagnostic.state);
  snapshot_.result = diagnostic.last_result;
  snapshot_.requested_ms = diagnostic.requested_ms;
  snapshot_.started_ms = diagnostic.started_ms;
  snapshot_.completed_ms = diagnostic.completed_ms;
  snapshot_.deadline_ms = diagnostic.deadline_ms;
  snapshot_.outcome_uncertain = diagnostic.outcome_uncertain;
}

WebStatusApiStatus stream_maintenance_diagnostics_json(
    const core::MaintenanceDiagnosticsSnapshot* const diagnostics,
    const core::StationSnapshot* const station, const MaintenanceSubmissionSnapshot& submission,
    const JsonChunkSink sink) noexcept {
  if (sink.context == nullptr || sink.write == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  json::Writer writer{sink};
  if (!writer.append("{\"state\":") ||
      !writer.quoted(diagnostics == nullptr || station == nullptr ? "startup" : "ready") ||
      !writer.append(",\"captured_ms\":") ||
      !writer.unsigned_value(diagnostics == nullptr ? 0U : diagnostics->captured_ms) ||
      !writer.append(",\"devices\":[")) {
    return WebStatusApiStatus::write_failed;
  }
  if (diagnostics != nullptr && station != nullptr) {
    for (std::size_t index = 0U; index < diagnostics->devices.size(); ++index) {
      const core::MaintenanceDeviceCapability& capability = diagnostics->devices[index];
      const core::StationDeviceSnapshot* const device =
          station->find_device(capability.instance_id);
      if (device == nullptr) {
        return WebStatusApiStatus::invalid_argument;
      }
      if ((index != 0U && !writer.append(",")) || !append_device(writer, capability, *device)) {
        return WebStatusApiStatus::write_failed;
      }
    }
  }
  return writer.append("],\"control\":") && append_submission(writer, submission) &&
                 writer.append("}") && writer.finish()
             ? WebStatusApiStatus::ok
             : WebStatusApiStatus::write_failed;
}

const char* to_string(const MaintenanceParseStatus status) noexcept {
  switch (status) {
    case MaintenanceParseStatus::ok:
      return "ok";
    case MaintenanceParseStatus::malformed_json:
      return "malformed_json";
    case MaintenanceParseStatus::invalid_schema:
      return "invalid_schema";
    case MaintenanceParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
    case MaintenanceParseStatus::invalid_value:
      return "invalid_value";
  }
  return "invalid_schema";
}

const char* to_string(const MaintenanceSubmissionState state) noexcept {
  switch (state) {
    case MaintenanceSubmissionState::idle:
      return "idle";
    case MaintenanceSubmissionState::queued:
      return "queued";
    case MaintenanceSubmissionState::accepted:
      return "accepted";
    case MaintenanceSubmissionState::running:
      return "running";
    case MaintenanceSubmissionState::succeeded:
      return "succeeded";
    case MaintenanceSubmissionState::failed:
      return "failed";
    case MaintenanceSubmissionState::busy:
      return "busy";
    case MaintenanceSubmissionState::unavailable:
      return "unavailable";
  }
  return "failed";
}

const char* to_string(const MaintenanceSubmitStatus status) noexcept {
  return status == MaintenanceSubmitStatus::accepted ? "accepted" : "busy";
}

}  // namespace enenra::web
