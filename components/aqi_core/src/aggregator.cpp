#include "aqi/core/aggregator.h"

#include <limits>

namespace aqi::core {
namespace {

[[nodiscard]] bool value_is_in_range(const MetricValue& value,
                                     const SourceCapabilityDescriptor& descriptor) noexcept {
  if (value.type != descriptor.value_type) {
    return false;
  }
  if (value.type == ValueType::float32) {
    return value.float32_value >= descriptor.minimum_value &&
           value.float32_value <= descriptor.maximum_value;
  }
  if (value.type == ValueType::uint32) {
    const auto converted = static_cast<float>(value.uint32_value);
    return converted >= descriptor.minimum_value && converted <= descriptor.maximum_value;
  }
  return true;
}

[[nodiscard]] Metric unavailable_metric(const CapabilityId capability,
                                        const MonotonicTimeMs now_ms) noexcept {
  return Metric{
      .capability = capability,
      .value = {},
      .timestamp_ms = now_ms,
      .quality = MetricQuality::unavailable,
      .reason = QualityReason::input_unavailable,
      .kind = MetricKind::canonical,
      .provenance = {},
      .has_value = false,
  };
}

}  // namespace

AggregatorStatus Aggregator::add_source(const SourceCapabilityDescriptor& descriptor,
                                        const std::uint64_t source_instance_id) noexcept {
  if (!is_known_capability(descriptor.capability) || descriptor.source_id.empty() ||
      descriptor.evidence_id.empty() || descriptor.freshness_ms == 0U ||
      !(descriptor.minimum_value <= descriptor.maximum_value) ||
      descriptor.value_type != capability_descriptor(descriptor.capability).value_type) {
    return AggregatorStatus::invalid_descriptor;
  }
  if (source_instance_id == 0U) {
    return AggregatorStatus::invalid_source_id;
  }
  if (descriptor.priority == 0U ||
      descriptor.priority == std::numeric_limits<std::uint16_t>::max()) {
    return AggregatorStatus::invalid_priority;
  }
  if (source_count_ >= sources_.size()) {
    return AggregatorStatus::full;
  }

  for (std::size_t index = 0; index < source_count_; ++index) {
    const SourceSlot& source = sources_[index];
    if (source.descriptor.capability != descriptor.capability) {
      continue;
    }
    if (source.source_instance_id == source_instance_id) {
      return AggregatorStatus::duplicate_source;
    }
    if (source.descriptor.priority == descriptor.priority) {
      return AggregatorStatus::duplicate_priority;
    }
  }

  sources_[source_count_] = SourceSlot{
      .descriptor = descriptor,
      .source_instance_id = source_instance_id,
      .driver_state = DriverState::detected,
      .last_metric = {},
      .has_metric = false,
  };
  ++source_count_;
  return AggregatorStatus::ok;
}

AggregatorStatus Aggregator::ingest(const Metric& raw_metric) noexcept {
  SourceSlot* const source =
      find_source(raw_metric.capability, raw_metric.provenance.source_instance_id);
  if (source == nullptr) {
    return AggregatorStatus::unknown_source;
  }
  if (raw_metric.kind != MetricKind::raw || !raw_metric.has_value ||
      raw_metric.value.type != source->descriptor.value_type ||
      !value_is_in_range(raw_metric.value, source->descriptor)) {
    return AggregatorStatus::type_mismatch;
  }
  if (!is_current(raw_metric.quality)) {
    return AggregatorStatus::invalid_quality;
  }
  if (source->has_metric && raw_metric.timestamp_ms < source->last_metric.timestamp_ms) {
    return AggregatorStatus::out_of_order;
  }

  source->last_metric = raw_metric;
  source->has_metric = true;
  return AggregatorStatus::ok;
}

void Aggregator::set_driver_state(const std::uint64_t source_instance_id,
                                  const DriverState state) noexcept {
  for (std::size_t index = 0; index < source_count_; ++index) {
    SourceSlot& source = sources_[index];
    if (source.source_instance_id == source_instance_id) {
      source.driver_state = state;
    }
  }
}

CanonicalResult Aggregator::canonical(const CapabilityId capability,
                                      const MonotonicTimeMs now_ms) noexcept {
  if (!is_known_capability(capability)) {
    return CanonicalResult{.metric = unavailable_metric(capability, now_ms)};
  }
  const SourceSlot* const selected = select(capability, now_ms);
  const auto capability_index = static_cast<std::size_t>(capability);
  const std::uint64_t previous_source = selected_sources_[capability_index];
  const std::uint64_t selected_source = selected == nullptr ? 0U : selected->source_instance_id;
  selected_sources_[capability_index] = selected_source;

  if (selected == nullptr) {
    const SourceSlot* const previous =
        find_source(capability, last_selected_sources_[capability_index]);
    if (previous != nullptr && previous->has_metric) {
      Metric historical = previous->last_metric;
      historical.kind = MetricKind::canonical;
      const MonotonicTimeMs age = now_ms >= historical.timestamp_ms
                                      ? now_ms - historical.timestamp_ms
                                      : std::numeric_limits<MonotonicTimeMs>::max();
      historical.quality = age > previous->descriptor.freshness_ms ? MetricQuality::stale
                                                                   : MetricQuality::unavailable;
      historical.reason = age > previous->descriptor.freshness_ms
                              ? QualityReason::input_stale
                              : QualityReason::input_unavailable;
      return CanonicalResult{
          .metric = historical,
          .source_changed = previous_source != 0U,
          .previous_source_instance_id = previous_source,
      };
    }
    return CanonicalResult{
        .metric = unavailable_metric(capability, now_ms),
        .source_changed = previous_source != 0U,
        .previous_source_instance_id = previous_source,
    };
  }

  Metric canonical_metric = selected->last_metric;
  canonical_metric.kind = MetricKind::canonical;
  last_selected_sources_[capability_index] = selected_source;
  return CanonicalResult{
      .metric = canonical_metric,
      .source_changed = previous_source != selected_source,
      .previous_source_instance_id = previous_source,
  };
}

const Aggregator::SourceSlot* Aggregator::find_source(
    const CapabilityId capability, const std::uint64_t source_instance_id) const noexcept {
  for (std::size_t index = 0; index < source_count_; ++index) {
    const SourceSlot& source = sources_[index];
    if (source.descriptor.capability == capability &&
        source.source_instance_id == source_instance_id) {
      return &source;
    }
  }
  return nullptr;
}

Aggregator::SourceSlot* Aggregator::find_source(const CapabilityId capability,
                                                const std::uint64_t source_instance_id) noexcept {
  for (std::size_t index = 0; index < source_count_; ++index) {
    SourceSlot& source = sources_[index];
    if (source.descriptor.capability == capability &&
        source.source_instance_id == source_instance_id) {
      return &source;
    }
  }
  return nullptr;
}

const Aggregator::SourceSlot* Aggregator::select(const CapabilityId capability,
                                                 const MonotonicTimeMs now_ms) const noexcept {
  const SourceSlot* selected = nullptr;
  for (std::size_t index = 0; index < source_count_; ++index) {
    const SourceSlot& source = sources_[index];
    if (source.descriptor.capability != capability || !source.has_metric ||
        !is_driver_eligible(source.driver_state) || !is_current(source.last_metric.quality)) {
      continue;
    }

    const MonotonicTimeMs age = now_ms >= source.last_metric.timestamp_ms
                                    ? now_ms - source.last_metric.timestamp_ms
                                    : std::numeric_limits<MonotonicTimeMs>::max();
    if (age > source.descriptor.freshness_ms) {
      continue;
    }
    if (selected == nullptr || source.descriptor.priority > selected->descriptor.priority) {
      selected = &source;
    }
  }
  return selected;
}

}  // namespace aqi::core
