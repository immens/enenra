#include "enenra/mqtt/mqtt_telemetry.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace enenra::mqtt {
namespace {

[[nodiscard]] bool same_error(const core::OperationError& left,
                              const core::OperationError& right) noexcept {
  return left.status == right.status && left.context == right.context &&
         left.operation == right.operation && left.detail == right.detail;
}

[[nodiscard]] bool same_room(const core::ConditionResult& left,
                             const core::ConditionResult& right) noexcept {
  return left.has_level == right.has_level && left.level == right.level &&
         left.quality == right.quality && left.reason == right.reason;
}

[[nodiscard]] bool configuration_valid(const MqttConfiguration& configuration) noexcept {
  return configuration.broker_port != 0U &&
         (!configuration.enabled || !configuration.broker_host.view().empty()) &&
         (configuration.password.empty() || !configuration.username.view().empty());
}

}  // namespace

bool MqttTelemetry::set_device_identity(DeviceIdentity identity) noexcept {
  if (started_ || identity.device_id.view().size() != 12U || identity.client_id.view().empty() ||
      identity.state_topic.view().empty() || identity.availability_topic.view().empty()) {
    return false;
  }
  identity_ = identity;
  identity_valid_ = true;
  return true;
}

bool MqttTelemetry::apply_configuration(const MqttConfiguration& configuration,
                                        const core::MonotonicTimeMs now_ms) noexcept {
  if (!configuration_valid(configuration)) {
    return false;
  }
  if (configuration_applied_ && configuration_ == configuration) {
    return true;
  }
  if (started_) {
    const PlatformResult stopped = platform_->stop(true);
    if (!stopped.succeeded()) {
      record_failure(stopped);
    }
  }
  configuration_ = configuration;
  configuration_applied_ = true;
  started_ = false;
  publication_pending_ = false;
  immediate_publish_ = false;
  online_pending_ = false;
  diagnostics_.enabled = configuration.enabled;
  diagnostics_.session_usable = false;
  diagnostics_.state =
      configuration.enabled ? PublisherState::waiting_for_network : PublisherState::disabled;
  next_publish_ms_ = kNoDeadline;
  transition_publish_ms_ = kNoDeadline;
  retry_ms_ = now_ms;
  return true;
}

void MqttTelemetry::service(const core::StationSnapshot* const snapshot,
                            const bool network_available, const core::MonotonicTimeMs now_ms,
                            const WallTime wall_time) noexcept {
  process_events(now_ms);
  if (!configuration_applied_ || !configuration_.enabled) {
    diagnostics_.state = PublisherState::disabled;
    diagnostics_.enabled = false;
    return;
  }
  diagnostics_.enabled = true;
  if (!network_available || !wall_time.valid) {
    wait_for_prerequisite(network_available, now_ms);
    return;
  }
  if (!started_) {
    if (now_ms < retry_ms_ || !start(now_ms)) {
      return;
    }
  }
  if (!diagnostics_.session_usable) {
    diagnostics_.state = diagnostics_.last_error == PlatformStatus::ok ? PublisherState::connecting
                                                                       : PublisherState::fault;
    return;
  }
  if (online_pending_) {
    const PlatformResult online = platform_->publish_online();
    if (!online.succeeded()) {
      record_failure(online);
      return;
    }
    online_pending_ = false;
  }
  if (snapshot == nullptr || publication_pending_) {
    return;
  }

  const MaterialState material = material_state(*snapshot);
  if (last_material_valid_ && !same_material(material, last_published_material_)) {
    if (transition_publish_ms_ == kNoDeadline) {
      transition_publish_ms_ =
          core::monotonic_deadline_after(now_ms, kMaterialTransitionCoalescingMs);
    }
  } else {
    transition_publish_ms_ = kNoDeadline;
  }
  const bool due =
      immediate_publish_ || now_ms >= next_publish_ms_ || now_ms >= transition_publish_ms_;
  if (due) {
    static_cast<void>(publish(*snapshot, now_ms, wall_time, material));
  }
}

void MqttTelemetry::wait_for_prerequisite(const bool network_available,
                                          const core::MonotonicTimeMs now_ms) noexcept {
  if (started_) {
    static_cast<void>(platform_->stop(false));
    started_ = false;
    retry_ms_ = now_ms;
  }
  publication_pending_ = false;
  diagnostics_.session_usable = false;
  online_pending_ = false;
  diagnostics_.state =
      network_available ? PublisherState::waiting_for_time : PublisherState::waiting_for_network;
}

core::MonotonicTimeMs MqttTelemetry::next_action_ms() const noexcept {
  if (!configuration_applied_ || !configuration_.enabled ||
      diagnostics_.state == PublisherState::waiting_for_time) {
    return kNoDeadline;
  }
  if (!started_) {
    return retry_ms_;
  }
  if (publication_pending_) {
    return kNoDeadline;
  }
  if (diagnostics_.session_usable && (online_pending_ || immediate_publish_)) {
    return 0U;
  }
  return std::min(next_publish_ms_, transition_publish_ms_);
}

MqttTelemetry::MaterialState MqttTelemetry::material_state(
    const core::StationSnapshot& snapshot) noexcept {
  MaterialState result{};
  result.room = snapshot.attention.overall;
  result.factor = snapshot.attention.dominant_factor;
  result.action = snapshot.attention.primary_action;
  for (const core::Metric& metric : snapshot.canonical_metrics.values()) {
    const std::size_t index = static_cast<std::size_t>(metric.capability);
    if (index >= result.metrics.size()) {
      continue;
    }
    result.metrics[index] = {.source = metric.provenance.source_instance_id,
                             .quality = metric.quality,
                             .reason = metric.reason,
                             .present = true,
                             .has_value = metric.has_value};
  }
  std::size_t count{};
  for (const core::StationDeviceSnapshot& device : snapshot.devices.values()) {
    if (count >= result.devices.size()) {
      break;
    }
    result.devices[count] = {.instance = device.identity.instance_id,
                             .state = device.health.state,
                             .error = device.health.last_error,
                             .present = true};
    ++count;
  }
  std::sort(result.devices.begin(), result.devices.begin() + static_cast<std::ptrdiff_t>(count),
            [](const DeviceMaterial& left, const DeviceMaterial& right) {
              return left.instance < right.instance;
            });
  return result;
}

bool MqttTelemetry::same_material(const MaterialState& left, const MaterialState& right) noexcept {
  if (!same_room(left.room, right.room) || left.factor != right.factor ||
      left.action != right.action || left.metrics != right.metrics) {
    return false;
  }
  for (std::size_t index = 0U; index < left.devices.size(); ++index) {
    const DeviceMaterial& left_device = left.devices[index];
    const DeviceMaterial& right_device = right.devices[index];
    if (left_device.instance != right_device.instance || left_device.state != right_device.state ||
        left_device.present != right_device.present ||
        !same_error(left_device.error, right_device.error)) {
      return false;
    }
  }
  return true;
}

void MqttTelemetry::process_events(const core::MonotonicTimeMs now_ms) noexcept {
  PlatformEvent event{};
  for (std::size_t count = 0U; count < 8U && platform_->poll_event(event); ++count) {
    switch (event.id) {
      case PlatformEventId::connected:
        diagnostics_.state = PublisherState::connected;
        diagnostics_.session_usable = true;
        diagnostics_.last_error = PlatformStatus::ok;
        diagnostics_.last_error_detail = 0U;
        ++diagnostics_.connection_count;
        online_pending_ = true;
        immediate_publish_ = true;
        break;
      case PlatformEventId::disconnected:
        publication_pending_ = false;
        diagnostics_.state = PublisherState::fault;
        if (diagnostics_.last_error == PlatformStatus::ok) {
          diagnostics_.last_error = PlatformStatus::unavailable;
          diagnostics_.last_error_detail = event.detail;
        }
        if (diagnostics_.session_usable) {
          ++diagnostics_.disconnect_count;
        }
        diagnostics_.session_usable = false;
        online_pending_ = false;
        if (started_) {
          static_cast<void>(platform_->stop(false));
          started_ = false;
          retry_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
        }
        break;
      case PlatformEventId::error:
        publication_pending_ = false;
        diagnostics_.state = PublisherState::fault;
        if (diagnostics_.session_usable) {
          ++diagnostics_.disconnect_count;
        }
        diagnostics_.session_usable = false;
        diagnostics_.last_error = PlatformStatus::command_failed;
        diagnostics_.last_error_detail = event.detail;
        online_pending_ = false;
        if (started_) {
          static_cast<void>(platform_->stop(false));
          started_ = false;
          retry_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
        }
        break;
      case PlatformEventId::state_published:
        if (publication_pending_ && started_ && diagnostics_.session_usable) {
          complete_publication(now_ms);
        }
        break;
      case PlatformEventId::stop_failed:
        record_failure({.status = PlatformStatus::command_failed, .detail = event.detail});
        break;
    }
  }
}

void MqttTelemetry::record_failure(const PlatformResult result) noexcept {
  diagnostics_.last_error = result.status;
  diagnostics_.last_error_detail = result.detail;
  diagnostics_.state = PublisherState::fault;
  ++diagnostics_.publication_failure_count;
}

bool MqttTelemetry::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (!identity_valid_) {
    record_failure({.status = PlatformStatus::invalid_configuration});
    retry_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
    return false;
  }
  const ConnectionParameters parameters{
      .broker_host = configuration_.broker_host.view(),
      .username = configuration_.username.view(),
      .password = configuration_.password.view(),
      .client_id = identity_.client_id.view(),
      .state_topic = identity_.state_topic.view(),
      .availability_topic = identity_.availability_topic.view(),
      .broker_port = configuration_.broker_port,
  };
  const PlatformResult result = platform_->start(parameters);
  if (!result.succeeded()) {
    record_failure(result);
    retry_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
    return false;
  }
  started_ = true;
  // An accepted asynchronous start is not a recovered broker session.
  diagnostics_.state = diagnostics_.last_error == PlatformStatus::ok ? PublisherState::connecting
                                                                     : PublisherState::fault;
  return true;
}

bool MqttTelemetry::publish(const core::StationSnapshot& snapshot,
                            const core::MonotonicTimeMs now_ms, const WallTime wall_time,
                            const MaterialState& material) noexcept {
  const EncodeStatus encoded =
      encode_state_json(snapshot, identity_, now_ms, wall_time, *payload_storage_);
  if (encoded != EncodeStatus::ok) {
    record_failure(
        {.status = PlatformStatus::command_failed, .detail = static_cast<std::uint32_t>(encoded)});
    immediate_publish_ = false;
    next_publish_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
    return false;
  }
  const PlatformResult result = platform_->publish_state(payload_storage_->view());
  if (result.status == PlatformStatus::busy) {
    immediate_publish_ = false;
    next_publish_ms_ = core::monotonic_deadline_after(now_ms, 100U);
    transition_publish_ms_ = kNoDeadline;
    return false;
  }
  if (result.status == PlatformStatus::pending || result.succeeded()) {
    pending_material_ = material;
    pending_generation_ = snapshot.generation;
    publication_pending_ = true;
    if (result.succeeded()) {
      complete_publication(now_ms);
    }
    return true;
  }
  record_failure(result);
  immediate_publish_ = false;
  next_publish_ms_ = core::monotonic_deadline_after(now_ms, kConnectionRetryMs);
  return false;
}

void MqttTelemetry::complete_publication(const core::MonotonicTimeMs now_ms) noexcept {
  publication_pending_ = false;
  diagnostics_.state = PublisherState::connected;
  diagnostics_.last_error = PlatformStatus::ok;
  diagnostics_.last_error_detail = 0U;
  diagnostics_.last_published_generation = pending_generation_;
  diagnostics_.last_publish_ms = now_ms;
  immediate_publish_ = false;
  next_publish_ms_ =
      core::monotonic_deadline_after(now_ms, publish_interval_ms(configuration_.publish_interval));
  transition_publish_ms_ = kNoDeadline;
  last_published_material_ = pending_material_;
  last_material_valid_ = true;
}

std::string_view to_string(const PublisherState state) noexcept {
  switch (state) {
    case PublisherState::disabled:
      return "disabled";
    case PublisherState::waiting_for_network:
      return "waiting_for_network";
    case PublisherState::waiting_for_time:
      return "waiting_for_time";
    case PublisherState::connecting:
      return "connecting";
    case PublisherState::connected:
      return "connected";
    case PublisherState::fault:
      return "fault";
  }
  return "fault";
}

std::string_view to_string(const PlatformStatus status) noexcept {
  switch (status) {
    case PlatformStatus::ok:
      return "ok";
    case PlatformStatus::pending:
      return "pending";
    case PlatformStatus::busy:
      return "busy";
    case PlatformStatus::invalid_configuration:
      return "invalid_configuration";
    case PlatformStatus::unavailable:
      return "unavailable";
    case PlatformStatus::command_failed:
      return "command_failed";
  }
  return "command_failed";
}

}  // namespace enenra::mqtt
