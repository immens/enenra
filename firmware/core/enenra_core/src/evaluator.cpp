#include "enenra/core/evaluator.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace enenra::core {
namespace {

[[nodiscard]] bool contains(const std::span<const CapabilityId> capabilities,
                            const CapabilityId capability) noexcept {
  return std::ranges::any_of(
      capabilities, [capability](const CapabilityId current) { return current == capability; });
}

[[nodiscard]] bool contains_duplicate(const std::span<const CapabilityId> capabilities) noexcept {
  for (std::size_t left = 0; left < capabilities.size(); ++left) {
    for (std::size_t right = left + 1; right < capabilities.size(); ++right) {
      if (capabilities[left] == capabilities[right]) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

PipelineStatus EvaluatorPipeline::add(IEvaluator& evaluator) noexcept {
  if (built_) {
    return PipelineStatus::already_built;
  }
  if (evaluator_count_ >= evaluators_.size()) {
    return PipelineStatus::full;
  }
  if (!descriptor_is_valid(evaluator.descriptor())) {
    return PipelineStatus::invalid_descriptor;
  }
  for (std::size_t index = 0; index < evaluator_count_; ++index) {
    if (evaluators_[index]->descriptor().evaluator_id == evaluator.descriptor().evaluator_id) {
      return PipelineStatus::duplicate_evaluator;
    }
  }
  evaluators_[evaluator_count_] = &evaluator;
  ++evaluator_count_;
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::build(
    const std::span<const CapabilityId> external_inputs) noexcept {
  if (built_) {
    return PipelineStatus::already_built;
  }
  build_external_.fill(false);
  build_output_owner_.fill(-1);
  build_edges_ = {};
  build_indegree_.fill(0);

  PipelineStatus status = validate_external_inputs(external_inputs, build_external_);
  if (status != PipelineStatus::ok) {
    return status;
  }
  status = index_outputs(build_external_, build_output_owner_);
  if (status != PipelineStatus::ok) {
    return status;
  }

  status =
      connect_dependencies(build_external_, build_output_owner_, build_edges_, build_indegree_);
  if (status != PipelineStatus::ok) {
    return status;
  }
  status = sort_dependencies(build_edges_, build_indegree_);
  if (status != PipelineStatus::ok) {
    return status;
  }

  external_capabilities_ = build_external_;
  built_ = true;
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::evaluate(const std::span<const Metric> external_inputs,
                                           const MonotonicTimeMs now_ms) noexcept {
  derived_begin_ = 0;
  derived_count_ = 0;
  if (!built_) {
    return PipelineStatus::not_built;
  }
  PipelineStatus status = load_external_metrics(external_inputs);
  if (status != PipelineStatus::ok) {
    return status;
  }
  derived_begin_ = workspace_.size();

  for (std::size_t order_index = 0; order_index < execution_count_; ++order_index) {
    IEvaluator& evaluator = *evaluators_[execution_order_[order_index]];
    status = evaluate_one(evaluator, now_ms);
    if (status != PipelineStatus::ok) {
      derived_count_ = 0;
      return status;
    }
  }
  derived_count_ = workspace_.size() - derived_begin_;
  return PipelineStatus::ok;
}

std::span<const Metric> EvaluatorPipeline::derived_outputs() const noexcept {
  return workspace_.values().subspan(derived_begin_, derived_count_);
}

void EvaluatorPipeline::reset_evaluators() noexcept {
  for (std::size_t index = 0; index < evaluator_count_; ++index) {
    evaluators_[index]->reset();
  }
}

bool EvaluatorPipeline::descriptor_is_valid(const EvaluatorDescriptor& descriptor) noexcept {
  if (descriptor.evaluator_id.empty() || descriptor.outputs.empty() ||
      descriptor.required_inputs.size() + descriptor.optional_inputs.size() >
          kMaximumEvaluatorInputs ||
      descriptor.outputs.size() > kMaximumEvaluatorOutputs ||
      contains_duplicate(descriptor.required_inputs) ||
      contains_duplicate(descriptor.optional_inputs) || contains_duplicate(descriptor.outputs)) {
    return false;
  }
  const bool required_valid =
      std::ranges::all_of(descriptor.required_inputs, [&descriptor](const CapabilityId input) {
        return is_known_capability(input) && !contains(descriptor.optional_inputs, input);
      });
  const bool optional_valid =
      std::ranges::all_of(descriptor.optional_inputs,
                          [](const CapabilityId input) { return is_known_capability(input); });
  const bool outputs_valid = std::ranges::all_of(
      descriptor.outputs, [](const CapabilityId output) { return is_known_capability(output); });
  return required_valid && optional_valid && outputs_valid;
}

PipelineStatus EvaluatorPipeline::validate_external_inputs(
    const std::span<const CapabilityId> external_inputs, CapabilityFlags& external) noexcept {
  if (external_inputs.size() > kMaximumPipelineMetrics || contains_duplicate(external_inputs)) {
    return PipelineStatus::invalid_descriptor;
  }
  for (const CapabilityId input : external_inputs) {
    if (!is_known_capability(input)) {
      return PipelineStatus::invalid_descriptor;
    }
    external[static_cast<std::size_t>(input)] = true;
  }
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::index_outputs(const CapabilityFlags& external,
                                                OutputOwners& output_owner) const noexcept {
  for (std::size_t evaluator_index = 0; evaluator_index < evaluator_count_; ++evaluator_index) {
    const EvaluatorDescriptor& descriptor = evaluators_[evaluator_index]->descriptor();
    if (!descriptor_is_valid(descriptor)) {
      return PipelineStatus::invalid_descriptor;
    }
    for (const CapabilityId output : descriptor.outputs) {
      const std::size_t capability_index = static_cast<std::size_t>(output);
      if (external[capability_index] || output_owner[capability_index] >= 0) {
        return PipelineStatus::duplicate_output;
      }
      output_owner[capability_index] = static_cast<int>(evaluator_index);
    }
  }
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::connect_dependencies(const CapabilityFlags& external,
                                                       const OutputOwners& output_owner,
                                                       EdgeMatrix& edges,
                                                       DegreeList& indegree) const noexcept {
  for (std::size_t consumer = 0; consumer < evaluator_count_; ++consumer) {
    const EvaluatorDescriptor& descriptor = evaluators_[consumer]->descriptor();
    for (const CapabilityId input : descriptor.required_inputs) {
      const int producer = output_owner[static_cast<std::size_t>(input)];
      if (producer < 0 && !external[static_cast<std::size_t>(input)]) {
        return PipelineStatus::missing_input;
      }
      if (producer >= 0 && !edges[static_cast<std::size_t>(producer)][consumer]) {
        edges[static_cast<std::size_t>(producer)][consumer] = true;
        ++indegree[consumer];
      }
    }
    for (const CapabilityId input : descriptor.optional_inputs) {
      const int producer = output_owner[static_cast<std::size_t>(input)];
      if (producer >= 0 && !edges[static_cast<std::size_t>(producer)][consumer]) {
        edges[static_cast<std::size_t>(producer)][consumer] = true;
        ++indegree[consumer];
      }
    }
  }
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::sort_dependencies(const EdgeMatrix& edges,
                                                    DegreeList& indegree) noexcept {
  execution_count_ = 0;
  std::array<bool, kMaximumEvaluators> scheduled{};
  while (execution_count_ < evaluator_count_) {
    bool progress = false;
    for (std::size_t candidate = 0; candidate < evaluator_count_; ++candidate) {
      if (scheduled[candidate] || indegree[candidate] != 0U) {
        continue;
      }
      execution_order_[execution_count_++] = candidate;
      scheduled[candidate] = true;
      progress = true;
      for (std::size_t consumer = 0; consumer < evaluator_count_; ++consumer) {
        if (edges[candidate][consumer]) {
          --indegree[consumer];
        }
      }
    }
    if (!progress) {
      execution_count_ = 0;
      return PipelineStatus::cycle;
    }
  }
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::load_external_metrics(
    const std::span<const Metric> external_inputs) noexcept {
  workspace_.clear();
  for (const Metric& metric : external_inputs) {
    if (!is_known_capability(metric.capability) || metric.kind != MetricKind::canonical ||
        !external_capabilities_[static_cast<std::size_t>(metric.capability)] ||
        find_workspace_metric(metric.capability) != nullptr) {
      return PipelineStatus::invalid_input;
    }
    if (!workspace_.push_back(metric)) {
      return PipelineStatus::capacity_exceeded;
    }
  }
  return PipelineStatus::ok;
}

PipelineStatus EvaluatorPipeline::evaluate_one(IEvaluator& evaluator,
                                               const MonotonicTimeMs now_ms) noexcept {
  const EvaluatorDescriptor& descriptor = evaluator.descriptor();
  evaluator_inputs_.clear();
  for (const CapabilityId capability : descriptor.required_inputs) {
    const Metric* const metric = find_workspace_metric(capability);
    if (metric == nullptr || !evaluator_inputs_.push_back(*metric)) {
      return metric == nullptr ? PipelineStatus::missing_input : PipelineStatus::capacity_exceeded;
    }
  }
  for (const CapabilityId capability : descriptor.optional_inputs) {
    const Metric* const metric = find_workspace_metric(capability);
    if (metric != nullptr && !evaluator_inputs_.push_back(*metric)) {
      return PipelineStatus::capacity_exceeded;
    }
  }

  evaluator_outputs_.clear();
  if (evaluator.evaluate(evaluator_inputs_.values(), now_ms, evaluator_outputs_) !=
          EvaluationStatus::ok ||
      evaluator_outputs_.size() != descriptor.outputs.size()) {
    return PipelineStatus::evaluation_failed;
  }
  for (const Metric& metric : evaluator_outputs_.values()) {
    if (!contains(descriptor.outputs, metric.capability) || metric.kind != MetricKind::derived ||
        metric.value.type != capability_descriptor(metric.capability).value_type ||
        find_workspace_metric(metric.capability) != nullptr || !workspace_.push_back(metric)) {
      return PipelineStatus::evaluation_failed;
    }
  }
  return PipelineStatus::ok;
}

const Metric* EvaluatorPipeline::find_workspace_metric(
    const CapabilityId capability) const noexcept {
  const auto metrics = workspace_.values();
  const auto found = std::ranges::find_if(
      metrics, [capability](const Metric& metric) { return metric.capability == capability; });
  return found == metrics.end() ? nullptr : &*found;
}

}  // namespace enenra::core
