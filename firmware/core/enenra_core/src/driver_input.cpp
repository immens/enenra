#include "enenra/core/driver_input.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace enenra::core {
namespace {

[[nodiscard]] bool same_value(const MetricValue& lhs, const MetricValue& rhs) noexcept {
  if (lhs.type != rhs.type) {
    return false;
  }
  switch (lhs.type) {
    case ValueType::float32:
      return lhs.float32_value == rhs.float32_value;
    case ValueType::uint32:
      return lhs.uint32_value == rhs.uint32_value;
    case ValueType::condition_level:
      return lhs.condition_value == rhs.condition_value;
    case ValueType::factor_id:
      return lhs.factor_value == rhs.factor_value;
    case ValueType::action_id:
      return lhs.action_value == rhs.action_value;
  }
  return false;
}

[[nodiscard]] bool same_observation(const Metric& lhs, const Metric& rhs) noexcept {
  return lhs.capability == rhs.capability && same_value(lhs.value, rhs.value) &&
         lhs.timestamp_ms == rhs.timestamp_ms && lhs.quality == rhs.quality &&
         lhs.reason == rhs.reason && lhs.kind == rhs.kind &&
         lhs.provenance.producer_id == rhs.provenance.producer_id &&
         lhs.provenance.source_instance_id == rhs.provenance.source_instance_id &&
         lhs.provenance.contributor_mask == rhs.provenance.contributor_mask &&
         lhs.provenance.additional_source_instance_ids ==
             rhs.provenance.additional_source_instance_ids &&
         lhs.has_value == rhs.has_value;
}

[[nodiscard]] DriverInputState classify(const DriverInputDescriptor& descriptor,
                                        const Metric* const metric,
                                        const std::size_t matching_metric_count,
                                        const MonotonicTimeMs now_ms) noexcept {
  if (metric == nullptr || metric->quality == MetricQuality::unavailable || !metric->has_value) {
    return DriverInputState::missing;
  }
  if (matching_metric_count != 1 || metric->capability != descriptor.capability ||
      metric->value.type != ValueType::float32 ||
      (metric->kind != MetricKind::canonical && metric->kind != MetricKind::derived) ||
      metric->timestamp_ms > now_ms || !std::isfinite(metric->value.float32_value) ||
      metric->value.float32_value < descriptor.minimum_value ||
      metric->value.float32_value > descriptor.maximum_value) {
    return DriverInputState::rejected;
  }
  if (metric->quality == MetricQuality::stale ||
      monotonic_elapsed(now_ms, metric->timestamp_ms) > descriptor.maximum_age_ms) {
    return DriverInputState::stale;
  }
  if (metric->quality == MetricQuality::invalid ||
      (metric->quality == MetricQuality::degraded &&
       descriptor.quality_policy == DriverInputQualityPolicy::valid_only)) {
    return DriverInputState::rejected;
  }
  return is_current(metric->quality) ? DriverInputState::pending : DriverInputState::rejected;
}

void update_next_action(DriverInputDispatchResult& result,
                        const MonotonicTimeMs candidate_ms) noexcept {
  if (!result.has_next_action || candidate_ms < result.next_action_ms) {
    result.next_action_ms = candidate_ms;
    result.has_next_action = true;
  }
}

}  // namespace

DriverInputGraphStatus DriverInputGraph::register_driver(ISensorDriver& driver) noexcept {
  if (sealed_) {
    return DriverInputGraphStatus::sealed;
  }
  for (std::size_t index = 0; index < driver_count_; ++index) {
    if (drivers_[index] == &driver) {
      return DriverInputGraphStatus::duplicate_driver;
    }
  }
  if (driver_count_ >= drivers_.size()) {
    return DriverInputGraphStatus::capacity_exceeded;
  }
  drivers_[driver_count_] = &driver;
  ++driver_count_;
  return DriverInputGraphStatus::ok;
}

DriverInputGraphStatus DriverInputGraph::register_external_producer(
    const CapabilityId capability) noexcept {
  if (sealed_) {
    return DriverInputGraphStatus::sealed;
  }
  if (!is_known_capability(capability)) {
    return DriverInputGraphStatus::invalid_descriptor;
  }
  for (std::size_t index = 0; index < external_producer_count_; ++index) {
    if (external_producers_[index] == capability) {
      return DriverInputGraphStatus::duplicate_input;
    }
  }
  if (external_producer_count_ >= external_producers_.size()) {
    return DriverInputGraphStatus::capacity_exceeded;
  }
  external_producers_[external_producer_count_] = capability;
  ++external_producer_count_;
  return DriverInputGraphStatus::ok;
}

DriverInputGraphResult DriverInputGraph::build() noexcept {
  if (sealed_) {
    return {.status = DriverInputGraphStatus::sealed};
  }
  sealed_ = true;

  for (std::size_t index = 0; index < driver_count_; ++index) {
    const DriverInputGraphResult result = validate_driver(index);
    if (result.status != DriverInputGraphStatus::ok) {
      return result;
    }
  }

  DriverInputGraphResult result = build_order();
  if (result.status != DriverInputGraphStatus::ok) {
    return result;
  }
  result = build_bindings();
  if (result.status == DriverInputGraphStatus::ok) {
    built_ = true;
  }
  return result;
}

DriverInputDispatchResult DriverInputGraph::dispatch(const std::span<const Metric> metrics,
                                                     const MonotonicTimeMs now_ms) noexcept {
  if (!built_) {
    return {.status = DriverInputGraphStatus::not_built};
  }

  DriverInputDispatchResult result{};
  for (std::size_t binding_index = 0; binding_index < binding_count_; ++binding_index) {
    dispatch_binding(bindings_[binding_index], metrics, now_ms, result);
  }
  return result;
}

DriverInputDiagnosticsStatus DriverInputGraph::diagnostics_snapshot(
    const MonotonicTimeMs now_ms, DriverInputDiagnosticsSnapshot& output) const noexcept {
  output.captured_ms = now_ms;
  output.inputs.clear();
  if (!built_) {
    return DriverInputDiagnosticsStatus::not_built;
  }

  for (std::size_t driver_index = 0U; driver_index < ordered_driver_count_; ++driver_index) {
    const ISensorDriver& driver = *ordered_drivers_[driver_index];
    const std::span<const DriverInputDescriptor> descriptors = driver.input_descriptors();
    const std::span<const DriverInputDiagnostic> diagnostics = driver.input_diagnostics();
    if (descriptors.size() != diagnostics.size()) {
      output.inputs.clear();
      return DriverInputDiagnosticsStatus::inconsistent_driver_contract;
    }
    for (const DriverInputDescriptor& descriptor : descriptors) {
      const DriverInputDiagnostic* match = nullptr;
      for (const DriverInputDiagnostic& diagnostic : diagnostics) {
        if (diagnostic.capability != descriptor.capability) {
          continue;
        }
        if (match != nullptr) {
          output.inputs.clear();
          return DriverInputDiagnosticsStatus::inconsistent_driver_contract;
        }
        match = &diagnostic;
      }
      if (match == nullptr ||
          !output.inputs.push_back(
              {.target = driver.identity(), .descriptor = descriptor, .diagnostic = *match})) {
        output.inputs.clear();
        return match == nullptr ? DriverInputDiagnosticsStatus::inconsistent_driver_contract
                                : DriverInputDiagnosticsStatus::capacity_exceeded;
      }
    }
  }
  return DriverInputDiagnosticsStatus::ok;
}

DriverInputGraph::MetricCandidate DriverInputGraph::find_metric(
    const std::span<const Metric> metrics, const CapabilityId capability) noexcept {
  MetricCandidate result{};
  for (const Metric& metric : metrics) {
    if (metric.capability == capability) {
      result.metric = &metric;
      ++result.matching_count;
    }
  }
  return result;
}

void DriverInputGraph::dispatch_binding(Binding& binding, const std::span<const Metric> metrics,
                                        const MonotonicTimeMs now_ms,
                                        DriverInputDispatchResult& result) noexcept {
  const DriverState driver_state = binding.driver->state();
  if (!binding.has_driver_state || binding.last_driver_state != driver_state) {
    if (driver_state == DriverState::initializing) {
      // Runtime compensation is ephemeral device state. Reinitialization loses it even when the
      // selected metric did not change, so forget dispatcher pacing and force a fresh application.
      binding.has_pending = false;
      binding.has_last_observed = false;
      binding.has_last_dispatch = false;
      binding.has_notified_state = false;
      binding.retry_not_before_ms = 0;
    }
    binding.last_driver_state = driver_state;
    binding.has_driver_state = true;
  }

  const MetricCandidate candidate = find_metric(metrics, binding.descriptor.capability);
  const DriverInputState observed_state =
      classify(binding.descriptor, candidate.metric, candidate.matching_count, now_ms);
  const bool observation_changed =
      candidate.metric != nullptr &&
      (!binding.has_last_observed ||
       !same_observation(binding.last_observed_metric, *candidate.metric));
  if (candidate.metric != nullptr && observation_changed) {
    binding.last_observed_metric = *candidate.metric;
    binding.has_last_observed = true;
  }

  if (observed_state != DriverInputState::pending) {
    notify_ineligible(binding, candidate.metric, observed_state, observation_changed, now_ms,
                      result);
    return;
  }
  if (observation_changed) {
    binding.pending_metric = *candidate.metric;
    binding.has_pending = true;
    binding.last_notified_state = DriverInputState::pending;
    binding.has_notified_state = true;
  }
  apply_pending(binding, now_ms, result);
}

void DriverInputGraph::notify_ineligible(Binding& binding, const Metric* const metric,
                                         const DriverInputState observed_state,
                                         const bool observation_changed,
                                         const MonotonicTimeMs now_ms,
                                         DriverInputDispatchResult& result) noexcept {
  binding.has_pending = false;
  const bool notification_required = !binding.has_notified_state || observation_changed ||
                                     binding.last_notified_state != observed_state;
  if (notification_required) {
    DriverInputUpdate update{
        .capability = binding.descriptor.capability,
        .state = observed_state,
    };
    if (metric != nullptr) {
      update.metric = *metric;
    }
    const DriverInputResult input_result = binding.driver->update_input(update, now_ms);
    binding.last_notified_state = observed_state;
    binding.has_notified_state = true;
    if (input_result.status != OperationStatus::ok) {
      ++result.failed_count;
    }
  }
  if (observed_state == DriverInputState::rejected) {
    ++result.rejected_count;
  }
}

void DriverInputGraph::apply_pending(Binding& binding, const MonotonicTimeMs now_ms,
                                     DriverInputDispatchResult& result) noexcept {
  if (!binding.has_pending) {
    return;
  }

  MonotonicTimeMs due_ms = binding.retry_not_before_ms;
  if (binding.has_last_dispatch) {
    due_ms = std::max(due_ms,
                      monotonic_deadline_after(binding.last_dispatch_ms,
                                               binding.descriptor.minimum_application_interval_ms));
  }
  if (now_ms < due_ms) {
    ++result.pending_count;
    update_next_action(result, due_ms);
    return;
  }

  const DriverInputUpdate update{
      .capability = binding.descriptor.capability,
      .state = DriverInputState::pending,
      .metric = binding.pending_metric,
  };
  const DriverInputResult input_result = binding.driver->update_input(update, now_ms);
  if (input_result.status == OperationStatus::ok &&
      input_result.state == DriverInputState::active &&
      input_result.application != DriverInputApplication::none) {
    binding.has_pending = false;
    binding.has_last_dispatch = true;
    binding.last_dispatch_ms = now_ms;
    binding.retry_not_before_ms = 0;
    binding.last_notified_state = DriverInputState::active;
    if (input_result.application == DriverInputApplication::unchanged) {
      ++result.unchanged_count;
    } else if (input_result.application == DriverInputApplication::staged) {
      ++result.staged_count;
    } else {
      ++result.applied_count;
    }
    return;
  }

  ++result.pending_count;
  if (input_result.status != OperationStatus::pending) {
    ++result.failed_count;
  }
  MonotonicTimeMs retry_ms = input_result.next_action_ms;
  if (retry_ms <= now_ms) {
    const MonotonicTimeMs retry_delay =
        std::max<MonotonicTimeMs>(binding.descriptor.minimum_application_interval_ms, 1);
    retry_ms = monotonic_deadline_after(now_ms, retry_delay);
  }
  binding.retry_not_before_ms = retry_ms;
  binding.last_notified_state = input_result.state;
  update_next_action(result, retry_ms);
}

std::span<ISensorDriver* const> DriverInputGraph::ordered_drivers() const noexcept {
  return {ordered_drivers_.data(), ordered_driver_count_};
}

std::size_t DriverInputGraph::binding_count() const noexcept { return binding_count_; }

bool DriverInputGraph::built() const noexcept { return built_; }

void DriverInputGraph::clear() noexcept {
  drivers_.fill(nullptr);
  ordered_drivers_.fill(nullptr);
  bindings_.fill({});
  external_producers_.fill(CapabilityId::carbon_dioxide);
  driver_count_ = 0;
  ordered_driver_count_ = 0;
  binding_count_ = 0;
  external_producer_count_ = 0;
  built_ = false;
  sealed_ = false;
}

DriverInputGraphResult DriverInputGraph::validate_driver(
    const std::size_t driver_index) const noexcept {
  const ISensorDriver& driver = *drivers_[driver_index];
  const auto descriptors = driver.input_descriptors();
  if (descriptors.size() > kDriverInputCapacity) {
    return {.status = DriverInputGraphStatus::capacity_exceeded,
            .driver_instance_id = driver.identity().instance_id};
  }

  for (std::size_t descriptor_index = 0; descriptor_index < descriptors.size();
       ++descriptor_index) {
    const DriverInputDescriptor& descriptor = descriptors[descriptor_index];
    const CapabilityDescriptor& capability = capability_descriptor(descriptor.capability);
    if (descriptor.contract_version != kDriverInputContractVersion ||
        !is_known_capability(descriptor.capability) ||
        capability.value_type != ValueType::float32 || descriptor.maximum_age_ms == 0 ||
        !std::isfinite(descriptor.minimum_value) || !std::isfinite(descriptor.maximum_value) ||
        descriptor.minimum_value > descriptor.maximum_value) {
      return {.status = DriverInputGraphStatus::invalid_descriptor,
              .capability = descriptor.capability,
              .driver_instance_id = driver.identity().instance_id};
    }
    for (std::size_t previous = 0; previous < descriptor_index; ++previous) {
      if (descriptors[previous].capability == descriptor.capability &&
          descriptors[previous].purpose == descriptor.purpose) {
        return {.status = DriverInputGraphStatus::duplicate_input,
                .capability = descriptor.capability,
                .driver_instance_id = driver.identity().instance_id};
      }
    }
    if (descriptor.purpose != DriverInputPurpose::runtime_compensation) {
      continue;
    }
    if (driver_produces(driver_index, descriptor.capability)) {
      return {.status = DriverInputGraphStatus::self_dependency,
              .capability = descriptor.capability,
              .driver_instance_id = driver.identity().instance_id};
    }
    if (descriptor.requirement == DriverInputRequirement::required &&
        !has_producer(descriptor.capability)) {
      return {.status = DriverInputGraphStatus::missing_required_producer,
              .capability = descriptor.capability,
              .driver_instance_id = driver.identity().instance_id};
    }
  }
  return {};
}

bool DriverInputGraph::has_producer(const CapabilityId capability) const noexcept {
  for (std::size_t index = 0; index < external_producer_count_; ++index) {
    if (external_producers_[index] == capability) {
      return true;
    }
  }
  for (std::size_t index = 0; index < driver_count_; ++index) {
    if (driver_produces(index, capability)) {
      return true;
    }
  }
  return false;
}

bool DriverInputGraph::driver_produces(const std::size_t driver_index,
                                       const CapabilityId capability) const noexcept {
  return std::ranges::any_of(drivers_[driver_index]->capabilities(),
                             [capability](const SourceCapabilityDescriptor& output) {
                               return output.capability == capability;
                             });
}

DriverInputGraphResult DriverInputGraph::build_order() noexcept {
  EdgeMatrix edges{};
  DriverCounts indegree{};
  DriverFlags emitted{};
  add_dependency_edges(edges, indegree);

  ordered_driver_count_ = 0;
  while (ordered_driver_count_ < driver_count_) {
    const std::size_t next = find_ready_driver(indegree, emitted);
    if (next == driver_count_) {
      ordered_driver_count_ = 0;
      return {.status = DriverInputGraphStatus::cycle};
    }
    emit_driver(next, edges, indegree, emitted);
  }
  return {};
}

void DriverInputGraph::add_dependency_edges(EdgeMatrix& edges,
                                            DriverCounts& indegree) const noexcept {
  for (std::size_t consumer = 0; consumer < driver_count_; ++consumer) {
    for (const DriverInputDescriptor& input : drivers_[consumer]->input_descriptors()) {
      if (input.purpose != DriverInputPurpose::runtime_compensation) {
        continue;
      }
      for (std::size_t producer = 0; producer < driver_count_; ++producer) {
        const bool adds_edge = producer != consumer &&
                               driver_produces(producer, input.capability) &&
                               !edges[producer][consumer];
        if (adds_edge) {
          edges[producer][consumer] = true;
          ++indegree[consumer];
        }
      }
    }
  }
}

std::size_t DriverInputGraph::find_ready_driver(const DriverCounts& indegree,
                                                const DriverFlags& emitted) const noexcept {
  for (std::size_t index = 0; index < driver_count_; ++index) {
    if (!emitted[index] && indegree[index] == 0) {
      return index;
    }
  }
  return driver_count_;
}

void DriverInputGraph::emit_driver(const std::size_t driver_index, const EdgeMatrix& edges,
                                   DriverCounts& indegree, DriverFlags& emitted) noexcept {
  emitted[driver_index] = true;
  ordered_drivers_[ordered_driver_count_] = drivers_[driver_index];
  ++ordered_driver_count_;
  for (std::size_t consumer = 0; consumer < driver_count_; ++consumer) {
    if (edges[driver_index][consumer]) {
      --indegree[consumer];
    }
  }
}

DriverInputGraphResult DriverInputGraph::build_bindings() noexcept {
  binding_count_ = 0;
  for (std::size_t ordered_index = 0; ordered_index < ordered_driver_count_; ++ordered_index) {
    ISensorDriver* const driver = ordered_drivers_[ordered_index];
    for (const DriverInputDescriptor& descriptor : driver->input_descriptors()) {
      if (descriptor.purpose != DriverInputPurpose::runtime_compensation) {
        continue;
      }
      if (binding_count_ >= bindings_.size()) {
        binding_count_ = 0;
        return {.status = DriverInputGraphStatus::capacity_exceeded,
                .capability = descriptor.capability,
                .driver_instance_id = driver->identity().instance_id};
      }
      bindings_[binding_count_] = {.driver = driver, .descriptor = descriptor};
      ++binding_count_;
    }
  }
  return {};
}

}  // namespace enenra::core
