#include "enenra/web/status_api.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <limits>

#include "enenra/core/attention_profile.h"
#include "enenra/core/metric.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/json/json.h"
#include "enenra/presentation/environment_summary.h"
#include "enenra/presentation/metric_presentation.h"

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

[[nodiscard]] bool append_condition(JsonWriter& writer, const core::ConditionResult& condition,
                                    const bool include_factor = false) noexcept {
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
         (!include_factor ||
          (writer.append(",\"factor\":") && writer.quoted(core::to_string(condition.factor)))) &&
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
                                 const core::MonotonicTimeMs now_ms) noexcept {
  const core::DriverIdentity& identity = device.identity;
  const core::DriverDiagnosticSnapshot& health = device.health;
  return writer.append("{\"instance\":") && writer.hex_identity(identity.instance_id) &&
         writer.append(",\"family\":") && writer.quoted(identity.driver_type) &&
         writer.append(",\"manufacturer\":") && writer.quoted(identity.manufacturer) &&
         writer.append(",\"model\":") && writer.quoted(identity.model) &&
         writer.append(",\"bus\":") && writer.unsigned_value(identity.bus_id) &&
         writer.append(",\"address\":") && writer.unsigned_value(identity.address) &&
         writer.append(",\"state\":") && writer.quoted(core::to_string(health.state)) &&
         writer.append(",\"last_success_ms\":") &&
         (health.has_success ? writer.unsigned_value(health.last_success_ms)
                             : writer.append("null")) &&
         writer.append(",\"last_success_age_ms\":") &&
         (health.has_success ? append_age(writer, now_ms, health.last_success_ms)
                             : writer.append("null")) &&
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
         writer.append(",\"device_status\":") &&
         append_device_status(writer, health.device_status, now_ms) && writer.append("}");
}

[[nodiscard]] bool append_devices(JsonWriter& writer, const core::StationSnapshot& snapshot,
                                  const core::MonotonicTimeMs now_ms) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::size_t index = 0U; index < snapshot.devices.size(); ++index) {
    if ((index != 0U && !writer.append(",")) ||
        !append_device(writer, snapshot.devices[index], now_ms)) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_faults(JsonWriter& writer,
                                 const core::StationSnapshot& snapshot) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  bool first = true;
  for (const auto& device : snapshot.devices.values()) {
    const auto state = device.health.state;
    const bool hardware_fault = device.health.device_status.fault_mask != 0U;
    if (!hardware_fault && state != core::DriverState::failed &&
        state != core::DriverState::unavailable && state != core::DriverState::degraded) {
      continue;
    }
    if (!(first || writer.append(",")) || !writer.append("{\"model\":") ||
        !writer.quoted(device.identity.model) || !writer.append(",\"state\":") ||
        !writer.quoted(core::to_string(state)) || !writer.append(",\"hardware_fault\":") ||
        !writer.append(hardware_fault ? "true}" : "false}")) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool append_summary_choice(JsonWriter& writer,
                                         const presentation::SummaryMetricChoice& choice) noexcept {
  return writer.append("{\"metric\":") &&
         writer.quoted(core::capability_descriptor(choice.capability).stable_id) &&
         writer.append(",\"group\":") &&
         writer.quoted(presentation::to_string(
             presentation::metric_presentation_descriptor(choice.capability).group)) &&
         writer.append(choice.fallback ? ",\"proxy\":true}" : ",\"proxy\":false}");
}

[[nodiscard]] bool append_summary(JsonWriter& writer,
                                  const core::StationSnapshot& snapshot) noexcept {
  const auto selected = presentation::EnvironmentSummarySelector::select(snapshot);
  if (!writer.append("[")) {
    return false;
  }
  bool first = true;
  for (const auto& choice : selected.readings.values()) {
    if ((!first && !writer.append(",")) || !append_summary_choice(writer, choice)) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool append_metric(JsonWriter& writer, const core::Metric& metric,
                                 const core::AttentionSnapshot& attention,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  const auto& metadata = presentation::metric_presentation_descriptor(metric.capability);
  const core::ConditionResult* const assessment =
      presentation::reading_assessment(attention, metric.capability);
  return writer.append("{\"id\":") && writer.quoted(descriptor.stable_id) &&
         writer.append(",\"value\":") && append_metric_value(writer, metric) &&
         writer.append(",\"unit\":") && writer.quoted(core::to_string(descriptor.unit)) &&
         writer.append(",\"group\":") && writer.quoted(presentation::to_string(metadata.group)) &&
         writer.append(",\"show_in_summary\":") &&
         writer.append(metadata.show_in_summary ? "true" : "false") &&
         writer.append(",\"acquired_ms\":") && writer.unsigned_value(metric.timestamp_ms) &&
         writer.append(",\"age_ms\":") && append_age(writer, now_ms, metric.timestamp_ms) &&
         writer.append(",\"quality\":") && writer.quoted(core::to_string(metric.quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(metric.reason)) &&
         writer.append(",\"source\":") &&
         writer.hex_identity(metric.provenance.source_instance_id) &&
         writer.append(",\"assessment\":") &&
         (assessment != nullptr ? append_condition(writer, *assessment, true)
                                : writer.append("null")) &&
         writer.append("}");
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

[[nodiscard]] bool has_history_wall_time(const time::WallClockSnapshot& wall_time) noexcept {
  return wall_time.validity == time::WallClockValidity::valid &&
         wall_time.last_sync_unix_seconds >= 0;
}

[[nodiscard]] bool append_history_wall_time(
    JsonWriter& writer, const time::WallClockSnapshot* const wall_time) noexcept {
  if (wall_time == nullptr || !has_history_wall_time(*wall_time)) {
    return writer.append("null");
  }
  return writer.append("{\"captured_ms\":") && writer.unsigned_value(wall_time->last_sync_ms) &&
         writer.append(",\"utc_unix_seconds\":") &&
         writer.unsigned_value(static_cast<std::uint64_t>(wall_time->last_sync_unix_seconds)) &&
         writer.append(",\"time_zone\":") && writer.quoted(wall_time->time_zone.view()) &&
         writer.append(",\"source\":") && writer.quoted(time::to_string(wall_time->source)) &&
         writer.append("}");
}

[[nodiscard]] bool append_history_metric_descriptors(
    JsonWriter& writer, const std::array<bool, history::kTrendMetricCount>& has_samples) noexcept {
  for (std::size_t index = 0U; index < history::kTrendCapabilities.size(); ++index) {
    const core::CapabilityDescriptor& descriptor =
        core::capability_descriptor(history::kTrendCapabilities[index]);
    if ((index != 0U && !writer.append(",")) || !writer.append("{\"id\":") ||
        !writer.quoted(descriptor.stable_id) || !writer.append(",\"unit\":") ||
        !writer.quoted(core::to_string(descriptor.unit)) || !writer.append(",\"has_samples\":") ||
        !writer.append(has_samples[index] ? "true}" : "false}")) {
      return false;
    }
  }
  return true;
}

struct HistoryQueryParseState {
  bool has_metric{false};
  bool has_bucket_limit{false};
};

[[nodiscard]] bool parse_history_metric(const std::string_view value, HistoryRequest& output,
                                        HistoryQueryParseState& state) noexcept {
  if (state.has_metric) {
    return false;
  }
  for (std::size_t index = 0U; index < history::kTrendCapabilities.size(); ++index) {
    if (core::capability_descriptor(history::kTrendCapabilities[index]).stable_id == value) {
      output.metric_index = index;
      state.has_metric = true;
      return true;
    }
  }
  return false;
}

[[nodiscard]] bool parse_history_bucket_limit(const std::string_view value, HistoryRequest& output,
                                              HistoryQueryParseState& state) noexcept {
  if (state.has_bucket_limit) {
    return false;
  }
  std::size_t count = 0U;
  const auto parsed = std::from_chars(value.data(), value.data() + value.size(), count);
  if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || count == 0U ||
      count > history::kTrendBucketCapacity) {
    return false;
  }
  output.maximum_bucket_count = count;
  state.has_bucket_limit = true;
  return true;
}

[[nodiscard]] bool parse_history_query_field(const std::string_view field, HistoryRequest& output,
                                             HistoryQueryParseState& state) noexcept {
  const std::size_t equals = field.find('=');
  if (field.empty() || equals == std::string_view::npos || equals == 0U ||
      equals + 1U >= field.size()) {
    return false;
  }
  const std::string_view key = field.substr(0U, equals);
  const std::string_view value = field.substr(equals + 1U);
  if (key == "metric") {
    return parse_history_metric(value, output, state);
  }
  if (key == "buckets") {
    return parse_history_bucket_limit(value, output, state);
  }
  return false;
}

[[nodiscard]] bool valid_history_request(const TrendHistoryReader& reader,
                                         const HistoryRequest& request) noexcept {
  return reader.snapshot != nullptr && reader.read_metric_batch != nullptr &&
         request.metric_index <= kHistoryCatalogueMetricIndex &&
         (request.includes_series() || request.maximum_bucket_count == 0U) &&
         request.maximum_bucket_count <= history::kTrendBucketCapacity;
}

void apply_history_bucket_limit(history::TrendHistorySnapshot& snapshot,
                                const std::size_t maximum_bucket_count) noexcept {
  if (maximum_bucket_count == 0U || snapshot.bucket_count <= maximum_bucket_count) {
    return;
  }
  const std::size_t skipped = snapshot.bucket_count - maximum_bucket_count;
  snapshot.oldest_bucket_number += skipped;
  snapshot.bucket_count = maximum_bucket_count;
}

[[nodiscard]] bool append_history_preamble(
    JsonWriter& writer, const history::TrendHistorySnapshot& snapshot,
    const time::WallClockSnapshot* const wall_time) noexcept {
  return writer.append("{\"revision\":") && writer.unsigned_value(snapshot.revision) &&
         writer.append(",\"bucket_duration_ms\":") &&
         writer.unsigned_value(snapshot.bucket_duration_ms) &&
         writer.append(",\"oldest_start_ms\":") &&
         writer.unsigned_value(snapshot.oldest_bucket_number * snapshot.bucket_duration_ms) &&
         writer.append(",\"bucket_count\":") && writer.unsigned_value(snapshot.bucket_count) &&
         writer.append(",\"wall_time\":") && append_history_wall_time(writer, wall_time) &&
         writer.append(",\"series\":");
}

[[nodiscard]] bool append_band_boundaries(
    JsonWriter& writer, const std::optional<std::array<float, 3>>& bounds) noexcept {
  return bounds ? writer.append("[") && writer.float_value((*bounds)[0]) && writer.append(",") &&
                      writer.float_value((*bounds)[1]) && writer.append(",") &&
                      writer.float_value((*bounds)[2]) && writer.append("]")
                : writer.append("null");
}

[[nodiscard]] bool append_history_profile_bands(JsonWriter& writer,
                                                const HistoryProfileBands& bands) noexcept {
  return bands.lower || bands.upper
             ? writer.append("{\"configuration_revision\":") &&
                   writer.unsigned_value(bands.configuration_revision) &&
                   writer.append(",\"lower\":") && append_band_boundaries(writer, bands.lower) &&
                   writer.append(",\"upper\":") && append_band_boundaries(writer, bands.upper) &&
                   writer.append("}")
             : writer.append("null");
}

[[nodiscard]] bool append_history_series_preamble(JsonWriter& writer, const HistoryRequest& request,
                                                  const HistoryProfileBands& bands) noexcept {
  if (!request.includes_series()) {
    return writer.append("null");
  }
  const core::CapabilityDescriptor& selected =
      core::capability_descriptor(history::kTrendCapabilities[request.metric_index]);
  return writer.append("{\"metric\":{\"id\":") && writer.quoted(selected.stable_id) &&
         writer.append(",\"unit\":") && writer.quoted(core::to_string(selected.unit)) &&
         writer.append("},\"bands\":") && append_history_profile_bands(writer, bands) &&
         writer.append(",\"buckets\":[");
}

[[nodiscard]] WebStatusApiStatus stream_history_buckets(
    JsonWriter& writer, const TrendHistoryReader& reader,
    const history::TrendHistorySnapshot& snapshot, const HistoryRequest& request,
    history::TrendMetricOccupancy& has_samples) noexcept {
  std::array<history::TrendMetricAggregate, 8> buffer{};
  auto* occupancy = request.maximum_bucket_count != 0U ? &has_samples : nullptr;
  for (std::size_t offset = 0U; offset < snapshot.bucket_count;) {
    const auto batch =
        std::span{buffer}.first(std::min(buffer.size(), snapshot.bucket_count - offset));
    const auto status = reader.read_metric_batch(reader.context, snapshot, offset,
                                                 request.metric_index, batch, occupancy);
    if (status != history::TrendHistoryStatus::ok) {
      return status == history::TrendHistoryStatus::snapshot_expired
                 ? WebStatusApiStatus::history_snapshot_expired
                 : WebStatusApiStatus::history_unavailable;
    }
    for (const auto& metric : batch) {
      const auto start = (snapshot.oldest_bucket_number + offset) * snapshot.bucket_duration_ms;
      const auto end = core::monotonic_deadline_after(start, snapshot.bucket_duration_ms);
      if (!((offset == 0U || writer.append(",")) && writer.append("{\"start_ms\":") &&
            writer.unsigned_value(start) && writer.append(",\"end_ms\":") &&
            writer.unsigned_value(end) && writer.append(",\"value\":") &&
            append_history_metric(writer, metric) && writer.append("}"))) {
        return WebStatusApiStatus::write_failed;
      }
      ++offset;
    }
  }
  return WebStatusApiStatus::ok;
}

}  // namespace

HistoryProfileBands history_profile_bands(const core::ConfigurationSnapshot& configuration,
                                          const HistoryRequest& request) noexcept {
  core::AttentionProfile profile{};
  if (!request.includes_series() || !core::read_attention_profile(configuration, profile)) {
    return {};
  }
  using core::CapabilityId;
  using core::FactorId;
  const auto enabled = [&profile](const FactorId factor) {
    return profile.factor_actions[core::attention_factor_index(factor)] != core::ActionId::none;
  };
  const auto increasing = [&](const auto& bounds, const FactorId factor) -> HistoryProfileBands {
    if (!enabled(factor)) {
      return {};
    }
    return {.configuration_revision = configuration.generation,
            .upper = std::array{static_cast<float>(bounds.good_upper),
                                static_cast<float>(bounds.fair_upper),
                                static_cast<float>(bounds.poor_upper)}};
  };
  const auto comfort = [&](const core::BidirectionalAttentionBands& bounds, const FactorId low,
                           const FactorId high) {
    HistoryProfileBands bands{};
    if (enabled(low)) {
      bands.lower =
          std::array{bounds.low_very_poor_upper, bounds.low_poor_upper, bounds.low_fair_upper};
    }
    if (enabled(high)) {
      bands.upper = std::array{bounds.good_upper, bounds.high_fair_upper, bounds.high_poor_upper};
    }
    if (bands.lower || bands.upper) {
      bands.configuration_revision = configuration.generation;
    }
    return bands;
  };
  switch (history::kTrendCapabilities[request.metric_index]) {
    case CapabilityId::carbon_dioxide:
      return increasing(profile.carbon_dioxide, FactorId::carbon_dioxide);
    case CapabilityId::pm_mass_concentration_2_5:
      return increasing(profile.pm2_5, FactorId::pm2_5);
    case CapabilityId::pm_mass_concentration_10:
      return increasing(profile.pm10, FactorId::pm10);
    case CapabilityId::total_volatile_organic_compounds:
      return increasing(profile.tvoc, FactorId::tvoc);
    case CapabilityId::temperature:
      return comfort(profile.temperature, FactorId::temperature_low, FactorId::temperature_high);
    case CapabilityId::relative_humidity:
      return comfort(profile.relative_humidity, FactorId::humidity_low, FactorId::humidity_high);
    case CapabilityId::voc_index:
      return increasing(profile.voc_index, FactorId::voc_index);
    case CapabilityId::nox_index:
      return increasing(profile.nox_index, FactorId::nox_index);
    case CapabilityId::formaldehyde:
      return increasing(profile.formaldehyde, FactorId::formaldehyde);
    default:
      return {};
  }
}

WebEntityTag station_entity_tag(const std::uint64_t boot_id,
                                const std::uint64_t generation) noexcept {
  WebEntityTag result{};
  const int length = std::snprintf(
      result.value.data(), result.value.size(), "\"station-%016llx-%llu\"",
      static_cast<unsigned long long>(boot_id), static_cast<unsigned long long>(generation));
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

WebEntityTag history_entity_tag(const std::uint64_t boot_id,
                                const history::TrendHistorySnapshot& snapshot,
                                const HistoryRequest& request,
                                const time::WallClockSnapshot& wall_time,
                                const std::uint64_t configuration_revision) noexcept {
  WebEntityTag result{};
  const std::size_t selector = request.includes_series() ? request.metric_index + 1U : 0U;
  const bool valid = has_history_wall_time(wall_time);
  const std::string_view zone = valid ? wall_time.time_zone.view() : "-";
  const int length = std::snprintf(
      result.value.data(), result.value.size(), "\"h-%llx-%llx-%zu-%zu-%llx-%llx-%llx-%x-%.*s\"",
      static_cast<unsigned long long>(boot_id), static_cast<unsigned long long>(snapshot.revision),
      selector, request.maximum_bucket_count,
      static_cast<unsigned long long>(request.includes_series() ? configuration_revision : 0U),
      static_cast<unsigned long long>(valid ? wall_time.last_sync_ms : 0U),
      static_cast<unsigned long long>(valid ? wall_time.last_sync_unix_seconds : 0),
      static_cast<unsigned int>(valid ? wall_time.source : time::WallClockSource::none),
      static_cast<int>(zone.size()), zone.data());
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

bool parse_history_query(const std::string_view query, HistoryRequest& output) noexcept {
  output = {};
  if (query.empty()) {
    return true;
  }
  HistoryQueryParseState state{};
  std::size_t offset = 0U;
  while (offset < query.size()) {
    const std::size_t separator = query.find('&', offset);
    const std::size_t end = separator == std::string_view::npos ? query.size() : separator;
    if (!parse_history_query_field(query.substr(offset, end - offset), output, state)) {
      return false;
    }
    if (separator == std::string_view::npos) {
      break;
    }
    if (separator + 1U >= query.size()) {
      return false;
    }
    offset = separator + 1U;
  }
  return state.has_metric && output.includes_series();
}

bool entity_tag_matches(const std::string_view request_value,
                        const WebEntityTag& current) noexcept {
  return !current.view().empty() && request_value == current.view();
}

WebStatusApiStatus stream_station_devices_json(const core::StationSnapshot& snapshot,
                                               const core::MonotonicTimeMs now_ms,
                                               const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  return append_devices(writer, snapshot, now_ms) && writer.finish()
             ? WebStatusApiStatus::ok
             : WebStatusApiStatus::write_failed;
}

WebStatusApiStatus stream_station_json(const core::StationSnapshot* const snapshot,
                                       const core::MonotonicTimeMs now_ms,
                                       const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  if (snapshot == nullptr) {
    return writer.append(
               "{\"state\":\"starting\",\"generation\":0,\"created_ms\":null,"
               "\"age_ms\":null,\"attention\":null,\"summary\":null,\"faults\":[],\"metrics\":[]"
               "}") &&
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
                 writer.append("},\"summary\":") && append_summary(writer, *snapshot) &&
                 writer.append(",\"faults\":") && append_faults(writer, *snapshot) &&
                 writer.append(",\"metrics\":[");
  for (std::size_t index = 0U; encoded && index < snapshot->canonical_metrics.size(); ++index) {
    encoded =
        (index == 0U || writer.append(",")) &&
        append_metric(writer, snapshot->canonical_metrics[index], snapshot->attention, now_ms);
  }
  encoded = encoded && writer.append("]}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

WebStatusApiStatus stream_assessment_diagnostics_json(const core::AttentionSnapshot* const snapshot,
                                                      const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  if (snapshot == nullptr) {
    return writer.append("{\"state\":\"starting\",\"evaluated_ms\":null,\"domains\":null}") &&
                   writer.finish()
               ? WebStatusApiStatus::ok
               : WebStatusApiStatus::write_failed;
  }

  struct Domain {
    std::string_view id;
    core::ConditionResult core::AttentionSnapshot::* condition;
  };
  static constexpr std::array<Domain, 6> domains{{
      {"co2", &core::AttentionSnapshot::co2},
      {"particulate", &core::AttentionSnapshot::particulate},
      {"voc", &core::AttentionSnapshot::voc},
      {"nox", &core::AttentionSnapshot::nox},
      {"formaldehyde", &core::AttentionSnapshot::formaldehyde},
      {"comfort", &core::AttentionSnapshot::comfort},
  }};
  bool encoded = writer.append("{\"state\":\"ready\",\"evaluated_ms\":") &&
                 writer.unsigned_value(snapshot->evaluated_at_ms) &&
                 writer.append(",\"domains\":{");
  for (std::size_t index = 0U; encoded && index < domains.size(); ++index) {
    const Domain& domain = domains[index];
    encoded = (index == 0U || writer.append(",")) && writer.quoted(domain.id) &&
              writer.append(":") && append_condition(writer, snapshot->*(domain.condition), true);
  }
  return encoded && writer.append("}}") && writer.finish() ? WebStatusApiStatus::ok
                                                           : WebStatusApiStatus::write_failed;
}

WebStatusApiStatus stream_history_json(const TrendHistoryReader& reader,
                                       const time::WallClockSnapshot* const wall_time,
                                       const JsonChunkSink sink, const HistoryRequest& request,
                                       const HistoryProfileBands& bands) noexcept {
  if (!valid_history_request(reader, request)) {
    return WebStatusApiStatus::invalid_argument;
  }
  history::TrendHistorySnapshot snapshot{};
  if (!reader.snapshot(reader.context, snapshot)) {
    return WebStatusApiStatus::history_unavailable;
  }
  apply_history_bucket_limit(snapshot, request.maximum_bucket_count);

  JsonWriter writer{sink};
  if (!append_history_preamble(writer, snapshot, wall_time) ||
      !append_history_series_preamble(writer, request, bands)) {
    return WebStatusApiStatus::write_failed;
  }

  auto has_samples = snapshot.has_samples;
  if (request.includes_series()) {
    if (request.maximum_bucket_count != 0U) {
      has_samples = {};
    }
    const WebStatusApiStatus bucket_status =
        stream_history_buckets(writer, reader, snapshot, request, has_samples);
    if (bucket_status != WebStatusApiStatus::ok) {
      return bucket_status;
    }
    if (!writer.append("]}")) {
      return WebStatusApiStatus::write_failed;
    }
  }
  const bool encoded = writer.append(",\"metrics\":[") &&
                       append_history_metric_descriptors(writer, has_samples) &&
                       writer.append("]}") && writer.finish();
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
