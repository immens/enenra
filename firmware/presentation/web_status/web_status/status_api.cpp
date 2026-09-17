#include "enenra/web/status_api.h"

#include <cstdio>
#include <limits>

#include "enenra/core/metric.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool append_excluded_factors(JsonWriter& writer, const std::uint16_t mask) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  bool first = true;
  for (std::size_t index = 0U; index < core::kAttentionFactorCount; ++index) {
    if ((mask & (1U << index)) == 0U) {
      continue;
    }
    if ((!first && !writer.append(",")) ||
        !writer.quoted(core::to_string(static_cast<core::FactorId>(index + 1U)))) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool append_age(JsonWriter& writer, const core::MonotonicTimeMs now_ms,
                              const core::MonotonicTimeMs timestamp_ms) noexcept {
  const core::MonotonicTimeMs age = core::monotonic_elapsed(now_ms, timestamp_ms);
  return age == std::numeric_limits<core::MonotonicTimeMs>::max() ? writer.append("null")
                                                                  : writer.unsigned_value(age);
}

[[nodiscard]] bool append_metric_value(JsonWriter& writer, const core::Metric& metric) noexcept {
  if (!metric.has_value) {
    return writer.append("null");
  }
  switch (metric.value.type) {
    case core::ValueType::float32:
      return writer.float_value(metric.value.float32_value);
    case core::ValueType::uint32:
      return writer.unsigned_value(metric.value.uint32_value);
    case core::ValueType::condition_level:
      return writer.quoted(core::to_string(metric.value.condition_value));
    case core::ValueType::factor_id:
      return writer.quoted(core::to_string(metric.value.factor_value));
    case core::ValueType::action_id:
      return writer.quoted(core::to_string(metric.value.action_value));
  }
  return false;
}

[[nodiscard]] bool append_condition(JsonWriter& writer,
                                    const core::ConditionResult& condition) noexcept {
  if (!writer.append("{\"available\":")) {
    return false;
  }
  if (!writer.append(condition.has_level ? "true,\"level\":" : "false,\"level\":null")) {
    return false;
  }
  if (condition.has_level && !writer.quoted(core::to_string(condition.level))) {
    return false;
  }
  return writer.append(",\"quality\":") && writer.quoted(core::to_string(condition.quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(condition.reason)) &&
         writer.append("}");
}

[[nodiscard]] bool append_last_acquisition_error(JsonWriter& writer,
                                                 const core::DriverDiagnosticSnapshot& health,
                                                 const core::MonotonicTimeMs now_ms) noexcept {
  if (!health.has_acquisition_error) {
    return writer.append("null");
  }
  return writer.append("{\"status\":") &&
         writer.quoted(core::to_string(health.last_acquisition_error.status)) &&
         writer.append(",\"context\":") &&
         writer.quoted(core::to_string(health.last_acquisition_error.context)) &&
         writer.append(",\"io_operation\":") &&
         writer.quoted(core::to_string(health.last_acquisition_error.operation)) &&
         writer.append(",\"detail\":") &&
         writer.unsigned_value(health.last_acquisition_error.detail) &&
         writer.append(",\"occurred_ms\":") &&
         writer.unsigned_value(health.last_acquisition_error_ms) && writer.append(",\"age_ms\":") &&
         append_age(writer, now_ms, health.last_acquisition_error_ms) && writer.append("}");
}

[[nodiscard]] bool append_raw_frame(JsonWriter& writer, const std::array<std::uint8_t, 8>& frame,
                                    const std::uint8_t size) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::uint8_t index = 0U; index < size; ++index) {
    if ((index != 0U && !writer.append(",")) || !writer.unsigned_value(frame[index])) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_first_raw_unavailable(
    JsonWriter& writer, const core::DriverDiagnosticSnapshot::RawUnavailableCapture& capture,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (!capture.present) {
    return writer.append("null");
  }
  if (!writer.append("{\"occurred_ms\":") || !writer.unsigned_value(capture.occurred_ms) ||
      !writer.append(",\"age_ms\":") || !append_age(writer, now_ms, capture.occurred_ms) ||
      !writer.append(",\"trigger_to_read_ms\":") ||
      !writer.unsigned_value(capture.trigger_to_read_ms) ||
      !writer.append(",\"pressure_unavailable\":") ||
      !writer.append((capture.unavailable_mask & 0x01U) != 0U ? "true" : "false") ||
      !writer.append(",\"temperature_unavailable\":") ||
      !writer.append((capture.unavailable_mask & 0x02U) != 0U ? "true" : "false") ||
      !writer.append(",\"humidity_unavailable\":") ||
      !writer.append((capture.unavailable_mask & 0x04U) != 0U ? "true" : "false") ||
      !writer.append(",\"raw_pressure\":") || !writer.unsigned_value(capture.raw_pressure) ||
      !writer.append(",\"raw_temperature\":") || !writer.unsigned_value(capture.raw_temperature) ||
      !writer.append(",\"raw_humidity\":") || !writer.unsigned_value(capture.raw_humidity) ||
      !writer.append(",\"register_start\":") || !writer.unsigned_value(capture.register_start) ||
      !writer.append(",\"register_read_status\":") ||
      !writer.quoted(core::to_string(core::map_io_status(capture.register_read_status))) ||
      !writer.append(",\"register_read_detail\":") ||
      !writer.unsigned_value(capture.register_read_detail) ||
      !writer.append(",\"register_values\":")) {
    return false;
  }
  if (capture.register_read_status != core::IoStatus::ok) {
    return writer.append("null}");
  }
  return writer.append("[") && writer.unsigned_value(capture.register_values[0]) &&
         writer.append(",") && writer.unsigned_value(capture.register_values[1]) &&
         writer.append(",") && writer.unsigned_value(capture.register_values[2]) &&
         writer.append("]}");
}

[[nodiscard]] bool append_detailed_raw_capture(JsonWriter& writer,
                                               const core::RawUnavailableTrace::Capture& capture,
                                               const core::MonotonicTimeMs now_ms) noexcept {
  if (!capture.original.present) {
    return writer.append("null");
  }
  if (!writer.append("{\"original\":") ||
      !append_first_raw_unavailable(writer, capture.original, now_ms) ||
      !writer.append(",\"config_reg\":") ||
      (capture.original.register_read_status == core::IoStatus::ok
           ? !writer.unsigned_value(capture.config_reg)
           : !writer.append("null")) ||
      !writer.append(",\"raw_frame\":") ||
      !append_raw_frame(writer, capture.raw_frame, capture.frame_size) ||
      !writer.append(",\"previous_accepted\":")) {
    return false;
  }
  if (capture.previous_accepted_present) {
    if (!writer.append("{\"occurred_ms\":") ||
        !writer.unsigned_value(capture.previous_accepted_ms) || !writer.append(",\"age_ms\":") ||
        !append_age(writer, now_ms, capture.previous_accepted_ms) ||
        !writer.append(",\"raw_frame\":") ||
        !append_raw_frame(writer, capture.previous_accepted_frame, capture.frame_size) ||
        !writer.append("}")) {
      return false;
    }
  } else if (!writer.append("null")) {
    return false;
  }
  if (!writer.append(",\"repeat\":{\"status\":") ||
      !writer.quoted(core::to_string(core::map_io_status(capture.repeat_read_status))) ||
      !writer.append(",\"detail\":") || !writer.unsigned_value(capture.repeat_read_detail) ||
      !writer.append(",\"raw_frame\":")) {
    return false;
  }
  if (capture.repeat_read_status != core::IoStatus::ok) {
    if (!writer.append("null")) {
      return false;
    }
  } else if (!append_raw_frame(writer, capture.repeated_frame, capture.frame_size)) {
    return false;
  }
  return writer.append(",\"unavailable_mask\":") &&
         writer.unsigned_value(capture.repeat_unavailable_mask) && writer.append("}}");
}

[[nodiscard]] bool append_raw_unavailable_trace(JsonWriter& writer,
                                                const core::RawUnavailableTrace* const trace,
                                                const core::MonotonicTimeMs now_ms) noexcept {
  if (trace == nullptr) {
    return writer.append("null");
  }
  if (!writer.append("{\"count\":") || !writer.unsigned_value(trace->raw_unavailable_count) ||
      !writer.append(",\"overwritten\":") ||
      !writer.unsigned_value(trace->raw_unavailable_overwrite_count) ||
      !writer.append(",\"field_counts\":[") ||
      !writer.unsigned_value(trace->raw_unavailable_field_counts[0]) || !writer.append(",") ||
      !writer.unsigned_value(trace->raw_unavailable_field_counts[1]) || !writer.append(",") ||
      !writer.unsigned_value(trace->raw_unavailable_field_counts[2]) ||
      !writer.append("],\"first\":") ||
      !append_detailed_raw_capture(writer, trace->first, now_ms) || !writer.append(",\"last\":") ||
      !append_detailed_raw_capture(writer, trace->last, now_ms) ||
      !writer.append(",\"recent\":[")) {
    return false;
  }
  for (std::uint8_t index = 0U; index < trace->recent_raw_unavailable_count; ++index) {
    const auto& entry = trace->recent_raw_unavailable[index];
    if ((index != 0U && !writer.append(",")) || !writer.append("{\"occurred_ms\":") ||
        !writer.unsigned_value(entry.occurred_ms) || !writer.append(",\"age_ms\":") ||
        !append_age(writer, now_ms, entry.occurred_ms) ||
        !writer.append(",\"trigger_to_read_ms\":") ||
        !writer.unsigned_value(entry.trigger_to_read_ms) ||
        !writer.append(",\"unavailable_mask\":") ||
        !writer.unsigned_value(entry.unavailable_mask) ||
        !writer.append(",\"repeat_unavailable_mask\":") ||
        !writer.unsigned_value(entry.repeat_unavailable_mask) ||
        !writer.append(",\"register_read_status\":") ||
        !writer.quoted(core::to_string(core::map_io_status(entry.register_read_status))) ||
        !writer.append(",\"repeat_read_status\":") ||
        !writer.quoted(core::to_string(core::map_io_status(entry.repeat_read_status))) ||
        !writer.append(",\"repeated_frame_equal\":") ||
        !writer.append(entry.repeated_frame_equal ? "true" : "false") ||
        !writer.append(",\"status_reg\":") || !writer.unsigned_value(entry.status_reg) ||
        !writer.append(",\"ctrl_meas\":") || !writer.unsigned_value(entry.ctrl_meas) ||
        !writer.append("}")) {
      return false;
    }
  }
  return writer.append("]}");
}

[[nodiscard]] bool append_device_status(JsonWriter& writer,
                                        const core::DriverDiagnosticSnapshot::DeviceStatus& status,
                                        const core::MonotonicTimeMs now_ms) noexcept {
  const bool checked =
      status.supported && (status.available || status.checked_ms != 0U ||
                           status.last_read_error.status != core::OperationStatus::not_ready);
  if (!writer.append("{\"supported\":") ||
      !writer.append(status.supported ? "true,\"available\":" : "false,\"available\":") ||
      !writer.append(status.available ? "true,\"checked_ms\":" : "false,\"checked_ms\":")) {
    return false;
  }
  if (checked) {
    if (!writer.unsigned_value(status.checked_ms)) {
      return false;
    }
  } else if (!writer.append("null")) {
    return false;
  }
  if (!writer.append(",\"age_ms\":")) {
    return false;
  }
  if (checked) {
    if (!append_age(writer, now_ms, status.checked_ms)) {
      return false;
    }
  } else if (!writer.append("null")) {
    return false;
  }
  return writer.append(",\"last_error\":{\"status\":") &&
         writer.quoted(core::to_string(status.last_read_error.status)) &&
         writer.append(",\"context\":") &&
         writer.quoted(core::to_string(status.last_read_error.context)) &&
         writer.append(",\"io_operation\":") &&
         writer.quoted(core::to_string(status.last_read_error.operation)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(status.last_read_error.detail) &&
         writer.append("},\"raw_status\":") && writer.unsigned_value(status.raw_status) &&
         writer.append(",\"fault_mask\":") && writer.unsigned_value(status.fault_mask) &&
         writer.append("}");
}

[[nodiscard]] bool append_device(JsonWriter& writer, const core::StationDeviceSnapshot& device,
                                 const core::MonotonicTimeMs now_ms,
                                 const core::RawUnavailableTrace* const trace) noexcept {
  const core::DriverIdentity& identity = device.identity;
  const core::DriverDiagnosticSnapshot& health = device.health;
  return writer.append("{\"instance\":") && writer.hex_identity(identity.instance_id) &&
         writer.append(",\"family\":") && writer.quoted(identity.driver_type) &&
         writer.append(",\"manufacturer\":") && writer.quoted(identity.manufacturer) &&
         writer.append(",\"model\":") && writer.quoted(identity.model) &&
         writer.append(",\"bus\":") && writer.unsigned_value(identity.bus_id) &&
         writer.append(",\"address\":") && writer.unsigned_value(identity.address) &&
         writer.append(",\"state\":") && writer.quoted(core::to_string(health.state)) &&
         writer.append(",\"last_success_ms\":") && writer.unsigned_value(health.last_success_ms) &&
         writer.append(",\"last_success_age_ms\":") &&
         append_age(writer, now_ms, health.last_success_ms) &&
         writer.append(",\"last_error\":{\"status\":") &&
         writer.quoted(core::to_string(health.last_error.status)) &&
         writer.append(",\"context\":") &&
         writer.quoted(core::to_string(health.last_error.context)) &&
         writer.append(",\"io_operation\":") &&
         writer.quoted(core::to_string(health.last_error.operation)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(health.last_error.detail) &&
         writer.append("},\"consecutive_errors\":") &&
         writer.unsigned_value(health.consecutive_errors) &&
         writer.append(",\"acquisition_error_count\":") &&
         writer.unsigned_value(health.acquisition_error_count) &&
         writer.append(",\"last_acquisition_error\":") &&
         append_last_acquisition_error(writer, health, now_ms) &&
         writer.append(",\"first_raw_unavailable\":") &&
         append_first_raw_unavailable(writer, health.first_raw_unavailable, now_ms) &&
         writer.append(",\"raw_unavailable_trace\":") &&
         append_raw_unavailable_trace(
             writer,
             trace != nullptr && trace->instance_id == identity.instance_id ? trace : nullptr,
             now_ms) &&
         writer.append(",\"device_status\":") &&
         append_device_status(writer, health.device_status, now_ms) && writer.append("}");
}

[[nodiscard]] bool append_metric(JsonWriter& writer, const core::Metric& metric,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  return writer.append("{\"id\":") && writer.quoted(descriptor.stable_id) &&
         writer.append(",\"value\":") && append_metric_value(writer, metric) &&
         writer.append(",\"unit\":") && writer.quoted(core::to_string(descriptor.unit)) &&
         writer.append(",\"acquired_ms\":") && writer.unsigned_value(metric.timestamp_ms) &&
         writer.append(",\"age_ms\":") && append_age(writer, now_ms, metric.timestamp_ms) &&
         writer.append(",\"quality\":") && writer.quoted(core::to_string(metric.quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(metric.reason)) &&
         writer.append(",\"source\":") &&
         writer.hex_identity(metric.provenance.source_instance_id) && writer.append("}");
}

[[nodiscard]] bool append_history_metric(JsonWriter& writer,
                                         const history::TrendMetricAggregate& metric) noexcept {
  if (!metric.has_samples) {
    return writer.append("null");
  }
  return writer.append("{\"mean\":") && writer.float_value(metric.mean) &&
         writer.append(",\"min\":") && writer.float_value(metric.minimum) &&
         writer.append(",\"max\":") && writer.float_value(metric.maximum) &&
         writer.append(",\"count\":") && writer.unsigned_value(metric.sample_count) &&
         writer.append(",\"quality\":") && writer.quoted(core::to_string(metric.worst_quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(metric.worst_reason)) &&
         writer.append(",\"source_changed\":") &&
         writer.append(metric.source_changed ? "true}" : "false}");
}

[[nodiscard]] bool append_history_wall_time(
    JsonWriter& writer, const time::WallClockSnapshot* const wall_time) noexcept {
  const bool valid = wall_time != nullptr &&
                     wall_time->validity == time::WallClockValidity::valid &&
                     wall_time->utc_unix_seconds >= 0;
  if (!valid) {
    return writer.append("null");
  }
  return writer.append("{\"captured_ms\":") && writer.unsigned_value(wall_time->captured_ms) &&
         writer.append(",\"utc_unix_seconds\":") &&
         writer.unsigned_value(static_cast<std::uint64_t>(wall_time->utc_unix_seconds)) &&
         writer.append(",\"time_zone\":") && writer.quoted(wall_time->time_zone.view()) &&
         writer.append(",\"source\":") && writer.quoted(time::to_string(wall_time->source)) &&
         writer.append("}");
}

[[nodiscard]] bool append_history_metric_descriptors(JsonWriter& writer) noexcept {
  for (std::size_t index = 0U; index < history::kTrendCapabilities.size(); ++index) {
    const core::CapabilityDescriptor& descriptor =
        core::capability_descriptor(history::kTrendCapabilities[index]);
    if ((index != 0U && !writer.append(",")) || !writer.append("{\"id\":") ||
        !writer.quoted(descriptor.stable_id) || !writer.append(",\"unit\":") ||
        !writer.quoted(core::to_string(descriptor.unit)) || !writer.append("}")) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] WebStatusApiStatus append_history_bucket(
    JsonWriter& writer, const TrendHistoryReader& reader,
    const history::TrendHistorySnapshot& snapshot, const std::size_t bucket_index) noexcept {
  history::TrendBucket bucket{};
  const history::TrendHistoryStatus status =
      reader.read_bucket(reader.context, snapshot, bucket_index, bucket);
  if (status == history::TrendHistoryStatus::snapshot_expired) {
    return WebStatusApiStatus::history_snapshot_expired;
  }
  if (status != history::TrendHistoryStatus::ok) {
    return WebStatusApiStatus::history_unavailable;
  }
  bool encoded = (bucket_index == 0U || writer.append(",")) && writer.append("{\"start_ms\":") &&
                 writer.unsigned_value(bucket.start_ms) && writer.append(",\"end_ms\":") &&
                 writer.unsigned_value(bucket.end_ms) && writer.append(",\"values\":[");
  for (std::size_t metric_index = 0U; encoded && metric_index < bucket.metrics.size();
       ++metric_index) {
    encoded = (metric_index == 0U || writer.append(",")) &&
              append_history_metric(writer, bucket.metrics[metric_index]);
  }
  return encoded && writer.append("]}") ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace

WebEntityTag station_entity_tag(const std::uint64_t generation) noexcept {
  WebEntityTag result{};
  const int length = std::snprintf(result.value.data(), result.value.size(), "\"station-%llu\"",
                                   static_cast<unsigned long long>(generation));
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

WebEntityTag history_entity_tag(const std::uint64_t revision) noexcept {
  WebEntityTag result{};
  const int length = std::snprintf(result.value.data(), result.value.size(), "\"history-%llu\"",
                                   static_cast<unsigned long long>(revision));
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

bool entity_tag_matches(const std::string_view request_value,
                        const WebEntityTag& current) noexcept {
  return !current.view().empty() && request_value == current.view();
}

WebStatusApiStatus stream_station_json(const core::StationSnapshot* const snapshot,
                                       const core::MonotonicTimeMs now_ms, const JsonChunkSink sink,
                                       const core::RawUnavailableTrace* const trace) noexcept {
  JsonWriter writer{sink};
  if (snapshot == nullptr) {
    return writer.append(
               "{\"state\":\"starting\",\"generation\":0,\"created_ms\":null,"
               "\"age_ms\":null,\"attention\":null,\"devices\":[],\"metrics\":[]}") &&
                   writer.finish()
               ? WebStatusApiStatus::ok
               : WebStatusApiStatus::write_failed;
  }

  bool encoded = writer.append("{\"state\":\"ready\",\"generation\":") &&
                 writer.unsigned_value(snapshot->generation) && writer.append(",\"created_ms\":") &&
                 writer.unsigned_value(snapshot->created_at_ms) && writer.append(",\"age_ms\":") &&
                 append_age(writer, now_ms, snapshot->created_at_ms) &&
                 writer.append(",\"attention\":{\"overall\":") &&
                 append_condition(writer, snapshot->attention.overall) &&
                 writer.append(",\"profile\":{\"id\":") &&
                 writer.quoted(core::AttentionEvaluator::kProfileId) &&
                 writer.append(",\"base_factory_version\":") &&
                 writer.unsigned_value(snapshot->attention.base_factory_version) &&
                 writer.append(",\"configuration_generation\":") &&
                 writer.unsigned_value(snapshot->attention.profile_generation) &&
                 writer.append(",\"modified\":") &&
                 writer.append(snapshot->attention.profile_modified ? "true" : "false") &&
                 writer.append(",\"excluded_factors\":") &&
                 append_excluded_factors(writer, snapshot->attention.excluded_factor_mask) &&
                 writer.append("}") && writer.append(",\"factor\":") &&
                 writer.quoted(core::to_string(snapshot->attention.dominant_factor)) &&
                 writer.append(",\"action\":") &&
                 writer.quoted(core::to_string(snapshot->attention.primary_action)) &&
                 writer.append(",\"action_text\":") &&
                 writer.quoted(core::action_text(snapshot->attention.primary_action)) &&
                 writer.append("},\"devices\":[");
  for (std::size_t index = 0U; encoded && index < snapshot->devices.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_device(writer, snapshot->devices[index], now_ms, trace);
  }
  encoded = encoded && writer.append("],\"metrics\":[");
  for (std::size_t index = 0U; encoded && index < snapshot->canonical_metrics.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_metric(writer, snapshot->canonical_metrics[index], now_ms);
  }
  encoded = encoded && writer.append("]}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

WebStatusApiStatus stream_history_json(const TrendHistoryReader& reader,
                                       const time::WallClockSnapshot* const wall_time,
                                       const JsonChunkSink sink) noexcept {
  if (reader.snapshot == nullptr || reader.read_bucket == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  history::TrendHistorySnapshot snapshot{};
  if (!reader.snapshot(reader.context, snapshot)) {
    return WebStatusApiStatus::history_unavailable;
  }

  JsonWriter writer{sink};
  bool encoded =
      writer.append("{\"revision\":") && writer.unsigned_value(snapshot.revision) &&
      writer.append(",\"bucket_duration_ms\":") &&
      writer.unsigned_value(snapshot.bucket_duration_ms) &&
      writer.append(",\"oldest_start_ms\":") &&
      writer.unsigned_value(snapshot.oldest_bucket_number * snapshot.bucket_duration_ms) &&
      writer.append(",\"bucket_count\":") && writer.unsigned_value(snapshot.bucket_count) &&
      writer.append(",\"wall_time\":") && append_history_wall_time(writer, wall_time) &&
      writer.append(",\"metrics\":[") && append_history_metric_descriptors(writer) &&
      writer.append("],\"buckets\":[");
  if (!encoded) {
    return WebStatusApiStatus::write_failed;
  }
  for (std::size_t bucket_index = 0U; bucket_index < snapshot.bucket_count; ++bucket_index) {
    const WebStatusApiStatus status = append_history_bucket(writer, reader, snapshot, bucket_index);
    if (status != WebStatusApiStatus::ok) {
      return status;
    }
  }
  encoded = writer.append("]}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

const char* to_string(const WebStatusApiStatus status) noexcept {
  switch (status) {
    case WebStatusApiStatus::ok:
      return "ok";
    case WebStatusApiStatus::invalid_argument:
      return "invalid_argument";
    case WebStatusApiStatus::write_failed:
      return "write_failed";
    case WebStatusApiStatus::history_unavailable:
      return "history_unavailable";
    case WebStatusApiStatus::history_snapshot_expired:
      return "history_snapshot_expired";
    case WebStatusApiStatus::diagnostic_events_unavailable:
      return "diagnostic_events_unavailable";
    case WebStatusApiStatus::diagnostic_event_snapshot_expired:
      return "diagnostic_event_snapshot_expired";
  }
  return "invalid_status";
}

}  // namespace enenra::web
