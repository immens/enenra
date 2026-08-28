#include "enenra/core/significant_events.h"

#include <limits>

namespace enenra::core {
namespace {

[[nodiscard]] constexpr std::uint64_t next_nonzero(const std::uint64_t value) noexcept {
  return value == std::numeric_limits<std::uint64_t>::max() ? 1U : value + 1U;
}

}  // namespace

SignificantEventRingStatus SignificantEventRing::append(SignificantEvent event) noexcept {
  if (event.kind == SignificantEventKind::none) {
    return SignificantEventRingStatus::invalid_event;
  }

  event.sequence = next_sequence_;
  next_sequence_ = next_nonzero(next_sequence_);
  events_[write_index_] = event;
  write_index_ = (write_index_ + 1U) % events_.size();
  if (count_ < events_.size()) {
    ++count_;
  } else if (overwritten_count_ != std::numeric_limits<std::uint64_t>::max()) {
    ++overwritten_count_;
  }
  revision_ = next_nonzero(revision_);
  return SignificantEventRingStatus::ok;
}

SignificantEventRingSnapshot SignificantEventRing::snapshot() const noexcept {
  return {
      .revision = revision_,
      .overwritten_count = overwritten_count_,
      .count = count_,
  };
}

SignificantEventRingStatus SignificantEventRing::read(
    const SignificantEventRingSnapshot& snapshot_value, const std::size_t chronological_offset,
    SignificantEvent& output) const noexcept {
  if (snapshot_value.revision != revision_ || snapshot_value.count != count_ ||
      snapshot_value.overwritten_count != overwritten_count_) {
    return SignificantEventRingStatus::snapshot_expired;
  }
  if (chronological_offset >= count_) {
    return SignificantEventRingStatus::out_of_range;
  }
  const std::size_t oldest = (write_index_ + events_.size() - count_) % events_.size();
  output = events_[(oldest + chronological_offset) % events_.size()];
  return SignificantEventRingStatus::ok;
}

SignificantEventCategory significant_event_category(const SignificantEventKind kind) noexcept {
  switch (kind) {
    case SignificantEventKind::sensor_state_changed:
    case SignificantEventKind::sensor_failed:
    case SignificantEventKind::sensor_device_fault:
      return SignificantEventCategory::lifecycle;
    case SignificantEventKind::inventory_enrolled:
    case SignificantEventKind::inventory_reconciled:
    case SignificantEventKind::inventory_device_unavailable:
      return SignificantEventCategory::inventory;
    case SignificantEventKind::source_selected:
    case SignificantEventKind::source_fallback:
    case SignificantEventKind::source_restored:
    case SignificantEventKind::source_unavailable:
      return SignificantEventCategory::source_selection;
    case SignificantEventKind::maintenance_accepted:
    case SignificantEventKind::maintenance_running:
    case SignificantEventKind::maintenance_succeeded:
    case SignificantEventKind::maintenance_failed:
    case SignificantEventKind::maintenance_unavailable:
      return SignificantEventCategory::maintenance;
    case SignificantEventKind::recovery_started:
    case SignificantEventKind::recovery_succeeded:
    case SignificantEventKind::recovery_failed:
      return SignificantEventCategory::recovery;
    case SignificantEventKind::none:
      return SignificantEventCategory::lifecycle;
  }
  return SignificantEventCategory::lifecycle;
}

SignificantEventSeverity significant_event_severity(const SignificantEvent& event) noexcept {
  switch (event.kind) {
    case SignificantEventKind::sensor_state_changed:
      if (event.current_driver_state == DriverState::failed ||
          event.current_driver_state == DriverState::unavailable) {
        return SignificantEventSeverity::error;
      }
      return event.current_driver_state == DriverState::degraded ? SignificantEventSeverity::warning
                                                                 : SignificantEventSeverity::info;
    case SignificantEventKind::sensor_failed:
    case SignificantEventKind::sensor_device_fault:
    case SignificantEventKind::inventory_device_unavailable:
    case SignificantEventKind::maintenance_failed:
      return SignificantEventSeverity::error;
    case SignificantEventKind::source_fallback:
    case SignificantEventKind::source_unavailable:
    case SignificantEventKind::maintenance_unavailable:
    case SignificantEventKind::recovery_started:
    case SignificantEventKind::recovery_failed:
      return SignificantEventSeverity::warning;
    case SignificantEventKind::none:
    case SignificantEventKind::inventory_enrolled:
    case SignificantEventKind::inventory_reconciled:
    case SignificantEventKind::source_selected:
    case SignificantEventKind::source_restored:
    case SignificantEventKind::maintenance_accepted:
    case SignificantEventKind::maintenance_running:
    case SignificantEventKind::maintenance_succeeded:
    case SignificantEventKind::recovery_succeeded:
      return SignificantEventSeverity::info;
  }
  return SignificantEventSeverity::info;
}

std::string_view to_string(const SignificantEventCategory category) noexcept {
  switch (category) {
    case SignificantEventCategory::lifecycle:
      return "lifecycle";
    case SignificantEventCategory::inventory:
      return "inventory";
    case SignificantEventCategory::source_selection:
      return "source_selection";
    case SignificantEventCategory::maintenance:
      return "maintenance";
    case SignificantEventCategory::recovery:
      return "recovery";
  }
  return "lifecycle";
}

std::string_view to_string(const SignificantEventSeverity severity) noexcept {
  switch (severity) {
    case SignificantEventSeverity::info:
      return "info";
    case SignificantEventSeverity::warning:
      return "warning";
    case SignificantEventSeverity::error:
      return "error";
  }
  return "info";
}

std::string_view to_string(const SignificantEventKind kind) noexcept {
  switch (kind) {
    case SignificantEventKind::none:
      return "none";
    case SignificantEventKind::sensor_state_changed:
      return "sensor.state_changed";
    case SignificantEventKind::sensor_failed:
      return "sensor.failed";
    case SignificantEventKind::sensor_device_fault:
      return "sensor.device_fault";
    case SignificantEventKind::inventory_enrolled:
      return "inventory.enrolled";
    case SignificantEventKind::inventory_reconciled:
      return "inventory.reconciled";
    case SignificantEventKind::inventory_device_unavailable:
      return "inventory.device_unavailable";
    case SignificantEventKind::source_selected:
      return "source.selected";
    case SignificantEventKind::source_fallback:
      return "source.fallback";
    case SignificantEventKind::source_restored:
      return "source.restored";
    case SignificantEventKind::source_unavailable:
      return "source.unavailable";
    case SignificantEventKind::maintenance_accepted:
      return "maintenance.accepted";
    case SignificantEventKind::maintenance_running:
      return "maintenance.running";
    case SignificantEventKind::maintenance_succeeded:
      return "maintenance.succeeded";
    case SignificantEventKind::maintenance_failed:
      return "maintenance.failed";
    case SignificantEventKind::maintenance_unavailable:
      return "maintenance.unavailable";
    case SignificantEventKind::recovery_started:
      return "recovery.started";
    case SignificantEventKind::recovery_succeeded:
      return "recovery.succeeded";
    case SignificantEventKind::recovery_failed:
      return "recovery.failed";
  }
  return "none";
}

}  // namespace enenra::core
