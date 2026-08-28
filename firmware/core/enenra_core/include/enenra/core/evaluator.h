#pragma once

/// @file
/// @brief Fixed-capacity evaluator and dependency-pipeline contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"

namespace enenra::core {

inline constexpr std::size_t kMaximumEvaluatorInputs = 16;
inline constexpr std::size_t kMaximumEvaluatorOutputs = 8;
inline constexpr std::size_t kMaximumEvaluators = 8;
inline constexpr std::size_t kMaximumPipelineMetrics =
    static_cast<std::size_t>(CapabilityId::count);

enum class EvaluatorTrigger : std::uint8_t {
  input_update,
};

struct EvaluatorDescriptor {
  std::string_view evaluator_id;
  std::span<const CapabilityId> required_inputs;
  std::span<const CapabilityId> optional_inputs;
  std::span<const CapabilityId> outputs;
  EvaluatorTrigger trigger{EvaluatorTrigger::input_update};
};

enum class EvaluationStatus : std::uint8_t {
  ok,
  missing_input,
  invalid_input,
  invalid_output,
  capacity_exceeded,
};

class IEvaluator {
 public:
  virtual ~IEvaluator() = default;
  /// Returns immutable metadata whose referenced storage outlives this evaluator.
  [[nodiscard]] virtual const EvaluatorDescriptor& descriptor() const noexcept = 0;
  /// Appends at most kMaximumEvaluatorOutputs values without allocating memory.
  [[nodiscard]] virtual EvaluationStatus evaluate(
      std::span<const Metric> inputs, MonotonicTimeMs now_ms,
      BoundedVector<Metric, kMaximumEvaluatorOutputs>& outputs) noexcept = 0;
  virtual void reset() noexcept = 0;
};

enum class PipelineStatus : std::uint8_t {
  ok,
  full,
  invalid_descriptor,
  duplicate_evaluator,
  duplicate_output,
  missing_input,
  cycle,
  already_built,
  not_built,
  invalid_input,
  evaluation_failed,
  capacity_exceeded,
};

class EvaluatorPipeline {
 public:
  // Evaluators are non-owning registrations and must outlive the pipeline.
  [[nodiscard]] PipelineStatus add(IEvaluator& evaluator) noexcept;
  [[nodiscard]] PipelineStatus build(std::span<const CapabilityId> external_inputs) noexcept;
  [[nodiscard]] PipelineStatus evaluate(std::span<const Metric> external_inputs,
                                        MonotonicTimeMs now_ms) noexcept;
  /// Returns pipeline-owned output storage, valid until the next evaluate() or pipeline
  /// destruction.
  [[nodiscard]] std::span<const Metric> derived_outputs() const noexcept;
  void reset_evaluators() noexcept;

  [[nodiscard]] bool built() const noexcept { return built_; }
  [[nodiscard]] std::size_t size() const noexcept { return evaluator_count_; }

 private:
  using CapabilityFlags = std::array<bool, static_cast<std::size_t>(CapabilityId::count)>;
  using OutputOwners = std::array<int, static_cast<std::size_t>(CapabilityId::count)>;
  using EdgeMatrix = std::array<std::array<bool, kMaximumEvaluators>, kMaximumEvaluators>;
  using DegreeList = std::array<std::size_t, kMaximumEvaluators>;

  [[nodiscard]] static bool descriptor_is_valid(const EvaluatorDescriptor& descriptor) noexcept;
  [[nodiscard]] static PipelineStatus validate_external_inputs(
      std::span<const CapabilityId> external_inputs, CapabilityFlags& external) noexcept;
  [[nodiscard]] PipelineStatus index_outputs(const CapabilityFlags& external,
                                             OutputOwners& output_owner) const noexcept;
  [[nodiscard]] PipelineStatus connect_dependencies(const CapabilityFlags& external,
                                                    const OutputOwners& output_owner,
                                                    EdgeMatrix& edges,
                                                    DegreeList& indegree) const noexcept;
  [[nodiscard]] PipelineStatus sort_dependencies(const EdgeMatrix& edges,
                                                 DegreeList& indegree) noexcept;
  [[nodiscard]] PipelineStatus load_external_metrics(
      std::span<const Metric> external_inputs) noexcept;
  [[nodiscard]] PipelineStatus evaluate_one(IEvaluator& evaluator, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] const Metric* find_workspace_metric(CapabilityId capability) const noexcept;

  std::array<IEvaluator*, kMaximumEvaluators> evaluators_{};
  std::array<std::size_t, kMaximumEvaluators> execution_order_{};
  CapabilityFlags external_capabilities_{};
  std::size_t evaluator_count_{};
  std::size_t execution_count_{};
  std::size_t derived_begin_{};
  std::size_t derived_count_{};
  bool built_{};
  BoundedVector<Metric, kMaximumPipelineMetrics> workspace_{};
  BoundedVector<Metric, kMaximumEvaluatorInputs> evaluator_inputs_{};
  BoundedVector<Metric, kMaximumEvaluatorOutputs> evaluator_outputs_{};
  // Pipeline construction is rare but its bounded graph scratch space is too
  // large for the deliberately small ESP-IDF main-task stack.
  CapabilityFlags build_external_{};
  OutputOwners build_output_owner_{};
  EdgeMatrix build_edges_{};
  DegreeList build_indegree_{};
};

}  // namespace enenra::core
