#include "enenra/core/station_model.h"

#include <bit>

namespace enenra::core {

const StationDeviceSnapshot* StationSnapshot::find_device(
    const std::uint64_t instance_id) const noexcept {
  for (const StationDeviceSnapshot& device : devices.values()) {
    if (device.identity.instance_id == instance_id) {
      return &device;
    }
  }
  return nullptr;
}

const Metric* StationSnapshot::find_canonical(const CapabilityId capability) const noexcept {
  for (const Metric& metric : canonical_metrics.values()) {
    if (metric.capability == capability) {
      return &metric;
    }
  }
  return nullptr;
}

StationModelStatus StationModel::begin(const StationGenerationContext& generation,
                                       const AttentionSnapshot& attention) noexcept {
  current_ = false;
  building_ = true;
  snapshot_.generation = generation.generation;
  snapshot_.created_at_ms = generation.created_at_ms;
  snapshot_.expected_capabilities = generation.expected_capabilities;
  snapshot_.devices.clear();
  snapshot_.canonical_metrics.clear();
  snapshot_.attention = attention;
  CapabilityMask remaining = generation.expected_capabilities;
  while (remaining != 0U) {
    const auto index = static_cast<CapabilityId>(std::countr_zero(remaining));
    if (!is_known_capability(index)) {
      return fail(StationModelStatus::invalid_expected_capabilities);
    }
    remaining &= remaining - 1U;
  }
  return StationModelStatus::ok;
}

StationModelStatus StationModel::add_device(const DriverIdentity& identity,
                                            const DriverDiagnosticSnapshot& health) noexcept {
  if (!building_) {
    return StationModelStatus::invalid_state;
  }
  if (identity.instance_id == 0U || identity.driver_type == nullptr ||
      identity.driver_type[0] == '\0' || identity.manufacturer.empty() || identity.model.empty()) {
    return fail(StationModelStatus::invalid_device);
  }
  if (snapshot_.find_device(identity.instance_id) != nullptr) {
    return fail(StationModelStatus::duplicate_device);
  }
  if (!snapshot_.devices.push_back({.identity = identity, .health = health})) {
    return fail(StationModelStatus::device_capacity_exceeded);
  }
  return StationModelStatus::ok;
}

StationModelStatus StationModel::add_canonical(const Metric& metric) noexcept {
  if (!building_) {
    return StationModelStatus::invalid_state;
  }
  if (!is_known_capability(metric.capability) ||
      (snapshot_.expected_capabilities & capability_bit(metric.capability)) == 0U ||
      metric.kind != MetricKind::canonical || (!metric.has_value && is_current(metric.quality)) ||
      (metric.has_value &&
       metric.value.type != capability_descriptor(metric.capability).value_type)) {
    return fail(StationModelStatus::invalid_metric);
  }
  if (snapshot_.find_canonical(metric.capability) != nullptr) {
    return fail(StationModelStatus::duplicate_metric);
  }
  if (!snapshot_.canonical_metrics.push_back(metric)) {
    return fail(StationModelStatus::metric_capacity_exceeded);
  }
  return StationModelStatus::ok;
}

StationModelStatus StationModel::finish(const std::size_t expected_device_count,
                                        const std::size_t expected_metric_count) noexcept {
  if (!building_) {
    return StationModelStatus::invalid_state;
  }
  if (snapshot_.devices.size() != expected_device_count ||
      snapshot_.canonical_metrics.size() != expected_metric_count) {
    return fail(StationModelStatus::incomplete_snapshot);
  }
  building_ = false;
  current_ = true;
  return StationModelStatus::ok;
}

void StationModel::invalidate() noexcept {
  building_ = false;
  current_ = false;
}

const StationSnapshot* StationModel::current() const noexcept {
  return current_ ? &snapshot_ : nullptr;
}

StationModelStatus StationModel::fail(const StationModelStatus status) noexcept {
  invalidate();
  return status;
}

}  // namespace enenra::core
