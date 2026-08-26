#include "enenra/core/aggregator.h"

#include <limits>

namespace enenra::core {
namespace {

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
      raw_metric.value.type != source->descriptor.value_type) {
    return AggregatorStatus::type_mismatch;
  }
  if (!metric_value_is_valid_for_capability(raw_metric.capability, raw_metric.value)) {
    return AggregatorStatus::invalid_value;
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
  const SourceSlot* const preferred_source = preferred(capability);
  const auto capability_index = static_cast<std::size_t>(capability);
  const std::uint64_t previous_source = selected_sources_[capability_index];
  const std::uint64_t selected_source = selected == nullptr ? 0U : selected->source_instance_id;
  const std::uint64_t preferred_source_id =
      preferred_source == nullptr ? 0U : preferred_source->source_instance_id;
  selected_sources_[capability_index] = selected_source;

  if (selected == nullptr) {
    const SourceSlot* const previous =
        find_source(capability, last_selected_sources_[capability_index]);
    if (previous != nullptr && previous->has_metric) {
      Metric historical = previous->last_metric;
      historical.kind = MetricKind::canonical;
      const MonotonicTimeMs age = monotonic_elapsed(now_ms, historical.timestamp_ms);
      historical.quality = age > previous->descriptor.freshness_ms ? MetricQuality::stale
                                                                   : MetricQuality::unavailable;
      historical.reason = age > previous->descriptor.freshness_ms
                              ? QualityReason::input_stale
                              : QualityReason::input_unavailable;
      return CanonicalResult{
          .metric = historical,
          .source_changed = previous_source != 0U,
          .previous_source_instance_id = previous_source,
          .selected_source_instance_id = 0U,
          .preferred_source_instance_id = preferred_source_id,
      };
    }
    return CanonicalResult{
        .metric = unavailable_metric(capability, now_ms),
        .source_changed = previous_source != 0U,
        .previous_source_instance_id = previous_source,
        .selected_source_instance_id = 0U,
        .preferred_source_instance_id = preferred_source_id,
    };
  }

  Metric canonical_metric = selected->last_metric;
  canonical_metric.kind = MetricKind::canonical;
  last_selected_sources_[capability_index] = selected_source;
  return CanonicalResult{
      .metric = canonical_metric,
      .source_changed = previous_source != selected_source,
      .previous_source_instance_id = previous_source,
      .selected_source_instance_id = selected_source,
      .preferred_source_instance_id = preferred_source_id,
      .using_fallback = selected_source != preferred_source_id,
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

    const MonotonicTimeMs age = monotonic_elapsed(now_ms, source.last_metric.timestamp_ms);
    if (age > source.descriptor.freshness_ms) {
      continue;
    }
    if (selected == nullptr || source.descriptor.priority > selected->descriptor.priority) {
      selected = &source;
    }
  }
  return selected;
}

const Aggregator::SourceSlot* Aggregator::preferred(const CapabilityId capability) const noexcept {
  const SourceSlot* preferred_source = nullptr;
  for (std::size_t index = 0; index < source_count_; ++index) {
    const SourceSlot& source = sources_[index];
    if (source.descriptor.capability != capability) {
      continue;
    }
    if (preferred_source == nullptr ||
        source.descriptor.priority > preferred_source->descriptor.priority) {
      preferred_source = &source;
    }
  }
  return preferred_source;
}

}  // namespace enenra::core
