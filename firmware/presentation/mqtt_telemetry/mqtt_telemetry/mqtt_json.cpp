#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/json/json.h"
#include "enenra/mqtt/mqtt_telemetry.h"

namespace enenra::mqtt {
namespace {

constexpr std::array<char, 16> kHexDigits{'0', '1', '2', '3', '4', '5', '6', '7',
                                          '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

struct PayloadSink {
  MqttPayloadStorage* storage{};
  bool failed{};
};

[[nodiscard]] bool write_payload(void* const context, const std::string_view chunk) noexcept {
  auto& sink = *static_cast<PayloadSink*>(context);
  if (sink.storage == nullptr || chunk.size() > sink.storage->bytes.size() - sink.storage->size) {
    sink.failed = true;
    return false;
  }
  std::memcpy(sink.storage->bytes.data() + sink.storage->size, chunk.data(), chunk.size());
  sink.storage->size += chunk.size();
  return true;
}

[[nodiscard]] bool append_age(json::Writer& writer, const core::MonotonicTimeMs now_ms,
                              const core::MonotonicTimeMs timestamp_ms) noexcept {
  const core::MonotonicTimeMs age = core::monotonic_elapsed(now_ms, timestamp_ms);
  return age == std::numeric_limits<core::MonotonicTimeMs>::max() ? writer.append("null")
                                                                  : writer.unsigned_value(age);
}

[[nodiscard]] bool append_value(json::Writer& writer, const core::Metric& metric) noexcept {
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

[[nodiscard]] bool append_room(json::Writer& writer,
                               const core::AttentionSnapshot& attention) noexcept {
  const core::ConditionResult& room = attention.overall;
  if (!writer.append("{\"available\":")) {
    return false;
  }
  if (!writer.append(room.has_level ? "true,\"level\":" : "false,\"level\":null")) {
    return false;
  }
  if (room.has_level && !writer.quoted(core::to_string(room.level))) {
    return false;
  }
  return writer.append(",\"quality\":") && writer.quoted(core::to_string(room.quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(room.reason)) &&
         writer.append(",\"factor\":") &&
         writer.quoted(core::to_string(attention.dominant_factor)) &&
         writer.append(",\"action\":") &&
         writer.quoted(core::to_string(attention.primary_action)) && writer.append("}");
}

[[nodiscard]] bool append_metric(json::Writer& writer, const core::Metric& metric,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  return writer.append("{\"id\":") && writer.quoted(descriptor.stable_id) &&
         writer.append(",\"value\":") && append_value(writer, metric) &&
         writer.append(",\"unit\":") && writer.quoted(core::to_string(descriptor.unit)) &&
         writer.append(",\"acquired_ms\":") && writer.unsigned_value(metric.timestamp_ms) &&
         writer.append(",\"age_ms\":") && append_age(writer, now_ms, metric.timestamp_ms) &&
         writer.append(",\"quality\":") && writer.quoted(core::to_string(metric.quality)) &&
         writer.append(",\"reason\":") && writer.quoted(core::to_string(metric.reason)) &&
         writer.append(",\"source\":") &&
         writer.hex_identity(metric.provenance.source_instance_id) && writer.append("}");
}

[[nodiscard]] bool append_device(json::Writer& writer, const core::StationDeviceSnapshot& device,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  const core::DriverIdentity& identity = device.identity;
  const core::DriverDiagnosticSnapshot& health = device.health;
  return writer.append("{\"instance\":") && writer.hex_identity(identity.instance_id) &&
         writer.append(",\"family\":") && writer.quoted(identity.driver_type) &&
         writer.append(",\"model\":") && writer.quoted(identity.model) &&
         writer.append(",\"state\":") && writer.quoted(core::to_string(health.state)) &&
         writer.append(",\"last_success_ms\":") &&
         (health.has_success ? writer.unsigned_value(health.last_success_ms)
                             : writer.append("null")) &&
         writer.append(",\"age_ms\":") &&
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
         writer.unsigned_value(health.consecutive_errors) && writer.append("}");
}

}  // namespace

bool make_device_identity(const std::span<const std::uint8_t, 6> station_mac,
                          DeviceIdentity& output) noexcept {
  std::array<char, 12> device{};
  for (std::size_t index = 0U; index < station_mac.size(); ++index) {
    device[index * 2U] = kHexDigits[station_mac[index] >> 4U];
    device[(index * 2U) + 1U] = kHexDigits[station_mac[index] & 0x0FU];
  }
  const std::string_view device_id{device.data(), device.size()};
  std::array<char, 39> text{};
  const auto compose = [&text, device_id](const std::string_view prefix,
                                          const std::string_view suffix) {
    const std::size_t size = prefix.size() + device_id.size() + suffix.size();
    if (size > text.size()) {
      return std::string_view{};
    }
    std::copy(prefix.begin(), prefix.end(), text.begin());
    std::copy(device_id.begin(), device_id.end(), text.begin() + prefix.size());
    std::copy(suffix.begin(), suffix.end(), text.begin() + prefix.size() + device_id.size());
    return std::string_view{text.data(), size};
  };
  DeviceIdentity generated{};
  if (!generated.device_id.assign(device_id) ||
      !generated.client_id.assign(compose("enenra-", "")) ||
      !generated.state_topic.assign(compose("enenra/", "/state")) ||
      !generated.availability_topic.assign(compose("enenra/", "/availability"))) {
    return false;
  }
  output = generated;
  return true;
}

EncodeStatus encode_state_json(const core::StationSnapshot& snapshot,
                               const DeviceIdentity& identity, const core::MonotonicTimeMs now_ms,
                               const WallTime wall_time, MqttPayloadStorage& output) noexcept {
  if (identity.device_id.view().size() != 12U) {
    return EncodeStatus::invalid_argument;
  }
  output.size = 0U;
  PayloadSink payload_sink{.storage = &output};
  json::Writer writer{{.context = &payload_sink, .write = write_payload}};
  bool encoded = writer.append("{\"schema\":1,\"device_id\":") &&
                 writer.quoted(identity.device_id.view()) && writer.append(",\"generation\":") &&
                 writer.unsigned_value(snapshot.generation) && writer.append(",\"created_ms\":") &&
                 writer.unsigned_value(snapshot.created_at_ms) && writer.append(",\"age_ms\":") &&
                 append_age(writer, now_ms, snapshot.created_at_ms) &&
                 writer.append(",\"published_at_utc\":");
  if (encoded) {
    encoded = wall_time.valid ? writer.signed_value(wall_time.unix_seconds) : writer.append("null");
  }
  encoded = encoded && writer.append(",\"room\":") && append_room(writer, snapshot.attention) &&
            writer.append(",\"metrics\":[");
  for (std::size_t index = 0U; encoded && index < snapshot.canonical_metrics.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_metric(writer, snapshot.canonical_metrics[index], now_ms);
  }
  encoded = encoded && writer.append("],\"devices\":[");
  for (std::size_t index = 0U; encoded && index < snapshot.devices.size(); ++index) {
    encoded = (index == 0U || writer.append(",")) &&
              append_device(writer, snapshot.devices[index], now_ms);
  }
  encoded = encoded && writer.append("]}") && writer.finish();
  if (!encoded || payload_sink.failed) {
    output.size = 0U;
    return EncodeStatus::capacity_exceeded;
  }
  return EncodeStatus::ok;
}

}  // namespace enenra::mqtt
