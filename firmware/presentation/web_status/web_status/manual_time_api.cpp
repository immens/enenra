#include "enenra/web/manual_time_api.h"

#include <array>
#include <limits>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/json/json.h"

namespace enenra::web {
namespace {

constexpr std::size_t kMaximumFieldNameBytes = 32U;
constexpr std::uint64_t kMaximumJsonSafeInteger = 9'007'199'254'740'991ULL;

enum class Field : std::uint8_t {
  utc_unix_seconds,
  client_request_id,
  owner_password,
  invalid,
};

[[nodiscard]] Field classify_field(const std::string_view name) noexcept {
  if (name == "utc_unix_seconds") {
    return Field::utc_unix_seconds;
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

[[nodiscard]] ManualTimeParseStatus map_json_status(const json::ReadStatus status) noexcept {
  return status == json::ReadStatus::capacity_exceeded
             ? ManualTimeParseStatus::decoded_value_too_long
             : ManualTimeParseStatus::malformed_json;
}

[[nodiscard]] ManualTimeParseStatus parse_field(json::Reader& reader, const Field field,
                                                ParsedManualTimeRequest& output) noexcept {
  switch (field) {
    case Field::utc_unix_seconds:
      return reader.signed_value(output.utc_unix_seconds) &&
                     output.utc_unix_seconds >= time::kMinimumManualUtcUnixSeconds &&
                     output.utc_unix_seconds <= time::kMaximumManualUtcUnixSeconds
                 ? ManualTimeParseStatus::ok
                 : ManualTimeParseStatus::invalid_value;
    case Field::client_request_id:
      return reader.unsigned_value(output.client_request_id) && output.client_request_id != 0U &&
                     output.client_request_id <= kMaximumJsonSafeInteger
                 ? ManualTimeParseStatus::ok
                 : ManualTimeParseStatus::invalid_value;
    case Field::owner_password: {
      const json::ReadStatus status =
          reader.in_place_string(auth::kMaximumOwnerPasswordBytes, output.owner_password);
      return status == json::ReadStatus::ok ? ManualTimeParseStatus::ok : map_json_status(status);
    }
    case Field::invalid:
      return ManualTimeParseStatus::invalid_schema;
  }
  return ManualTimeParseStatus::invalid_schema;
}

}  // namespace

ManualTimeParseStatus parse_manual_time_request(const std::span<std::uint8_t> body,
                                                ParsedManualTimeRequest& output) noexcept {
  output = {};
  if (body.empty() || body.size() > kMaximumManualTimeRequestBytes) {
    return body.empty() ? ManualTimeParseStatus::malformed_json
                        : ManualTimeParseStatus::decoded_value_too_long;
  }
  json::Reader reader{body};
  if (!reader.consume('{') || reader.consume('}')) {
    return ManualTimeParseStatus::invalid_schema;
  }

  std::uint8_t fields{};
  std::array<std::uint8_t, kMaximumFieldNameBytes> field_name{};
  while (true) {
    std::size_t name_size{};
    const json::ReadStatus name_status = reader.string(field_name, field_name.size(), name_size);
    if (name_status != json::ReadStatus::ok || !reader.consume(':')) {
      return map_json_status(name_status);
    }
    const Field field =
        classify_field({reinterpret_cast<const char*>(field_name.data()), name_size});
    const std::uint8_t bit = field_bit(field);
    if (bit == 0U || (fields & bit) != 0U) {
      return ManualTimeParseStatus::invalid_schema;
    }
    fields |= bit;
    const ManualTimeParseStatus status = parse_field(reader, field, output);
    if (status != ManualTimeParseStatus::ok) {
      return status;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return ManualTimeParseStatus::malformed_json;
    }
  }
  constexpr std::uint8_t required =
      field_bit(Field::utc_unix_seconds) | field_bit(Field::client_request_id);
  constexpr std::uint8_t allowed = required | field_bit(Field::owner_password);
  return reader.complete() && (fields & required) == required && (fields & ~allowed) == 0U
             ? ManualTimeParseStatus::ok
             : ManualTimeParseStatus::invalid_schema;
}

ManualTimeSubmitResult ManualTimeMailbox::submit(const std::int64_t utc_unix_seconds,
                                                 const std::uint64_t client_request_id) noexcept {
  const bool active = snapshot_.state == ManualTimeSubmissionState::queued ||
                      snapshot_.state == ManualTimeSubmissionState::running;
  if (client_request_id == 0U || utc_unix_seconds < time::kMinimumManualUtcUnixSeconds ||
      utc_unix_seconds > time::kMaximumManualUtcUnixSeconds || pending_reserved_ ||
      pending_available_ || active) {
    return {.status = ManualTimeSubmitStatus::busy, .request_id = snapshot_.request_id};
  }
  const std::uint64_t request_id =
      last_request_id_ == std::numeric_limits<std::uint64_t>::max() ? 1U : last_request_id_ + 1U;
  last_request_id_ = request_id;
  pending_ = {.request_id = request_id,
              .client_request_id = client_request_id,
              .utc_unix_seconds = utc_unix_seconds};
  snapshot_ = {.state = ManualTimeSubmissionState::queued,
               .request_id = request_id,
               .client_request_id = client_request_id,
               .requested_utc_unix_seconds = utc_unix_seconds};
  pending_reserved_ = true;
  pending_available_ = false;
  return {.status = ManualTimeSubmitStatus::accepted, .request_id = request_id};
}

bool ManualTimeMailbox::release_to_station(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || pending_available_ || request_id != pending_.request_id ||
      snapshot_.state != ManualTimeSubmissionState::queued) {
    return false;
  }
  pending_reserved_ = false;
  pending_available_ = true;
  return true;
}

bool ManualTimeMailbox::cancel_submission(const std::uint64_t request_id) noexcept {
  if (!pending_reserved_ || pending_available_ || request_id != pending_.request_id ||
      snapshot_.state != ManualTimeSubmissionState::queued) {
    return false;
  }
  pending_ = {};
  snapshot_ = {};
  pending_reserved_ = false;
  return true;
}

bool ManualTimeMailbox::take(ManualTimeSubmissionRequest& output,
                             const core::MonotonicTimeMs now_ms) noexcept {
  if (!pending_available_) {
    return false;
  }
  output = pending_;
  pending_ = {};
  pending_available_ = false;
  snapshot_.state = ManualTimeSubmissionState::running;
  snapshot_.started_ms = now_ms;
  return true;
}

void ManualTimeMailbox::publish_result(const std::uint64_t request_id,
                                       const time::ManualTimeSynchronizationResult& result,
                                       const core::MonotonicTimeMs now_ms) noexcept {
  if (request_id != snapshot_.request_id || snapshot_.state != ManualTimeSubmissionState::running) {
    return;
  }
  snapshot_.status = result.status;
  snapshot_.detail = result.detail;
  snapshot_.completed_ms = now_ms;
  switch (result.status) {
    case time::ManualTimeSynchronizationStatus::applied:
      snapshot_.state = ManualTimeSubmissionState::succeeded;
      break;
    case time::ManualTimeSynchronizationStatus::system_updated_rtc_failed:
      snapshot_.state = ManualTimeSubmissionState::warning;
      break;
    case time::ManualTimeSynchronizationStatus::none:
    case time::ManualTimeSynchronizationStatus::invalid_time:
    case time::ManualTimeSynchronizationStatus::platform_error:
      snapshot_.state = ManualTimeSubmissionState::failed;
      break;
  }
}

WebStatusApiStatus stream_manual_time_operation_json(const ManualTimeSubmissionSnapshot& snapshot,
                                                     const JsonChunkSink sink) noexcept {
  json::Writer writer{sink};
  const bool encoded =
      writer.append("{\"state\":") && writer.quoted(to_string(snapshot.state)) &&
      writer.append(",\"status\":") && writer.quoted(time::to_string(snapshot.status)) &&
      writer.append(",\"request_id\":") && writer.unsigned_value(snapshot.request_id) &&
      writer.append(",\"client_request_id\":") &&
      writer.unsigned_value(snapshot.client_request_id) &&
      writer.append(",\"requested_utc_unix_seconds\":") &&
      writer.signed_value(snapshot.requested_utc_unix_seconds) &&
      writer.append(",\"started_ms\":") && writer.unsigned_value(snapshot.started_ms) &&
      writer.append(",\"completed_ms\":") && writer.unsigned_value(snapshot.completed_ms) &&
      writer.append(",\"detail\":") && writer.unsigned_value(snapshot.detail) &&
      writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

const char* to_string(const ManualTimeParseStatus status) noexcept {
  switch (status) {
    case ManualTimeParseStatus::ok:
      return "ok";
    case ManualTimeParseStatus::malformed_json:
      return "malformed_json";
    case ManualTimeParseStatus::invalid_schema:
      return "invalid_schema";
    case ManualTimeParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
    case ManualTimeParseStatus::invalid_value:
      return "invalid_value";
  }
  return "unknown";
}

const char* to_string(const ManualTimeSubmissionState state) noexcept {
  switch (state) {
    case ManualTimeSubmissionState::idle:
      return "idle";
    case ManualTimeSubmissionState::queued:
      return "queued";
    case ManualTimeSubmissionState::running:
      return "running";
    case ManualTimeSubmissionState::succeeded:
      return "succeeded";
    case ManualTimeSubmissionState::warning:
      return "warning";
    case ManualTimeSubmissionState::failed:
      return "failed";
  }
  return "unknown";
}

const char* to_string(const ManualTimeSubmitStatus status) noexcept {
  switch (status) {
    case ManualTimeSubmitStatus::accepted:
      return "accepted";
    case ManualTimeSubmitStatus::busy:
      return "busy";
  }
  return "unknown";
}

}  // namespace enenra::web
