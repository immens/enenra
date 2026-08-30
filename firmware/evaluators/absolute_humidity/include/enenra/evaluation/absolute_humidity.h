#pragma once

/// @file
/// @brief Versioned canonical temperature/humidity to absolute-humidity evaluator.

#include "enenra/core/evaluator.h"

namespace enenra::evaluation {

/// Stateless Sensirion-compatible absolute-humidity derivation.
///
/// The evaluator owns no input storage. It emits exactly one bounded derived
/// metric per call and preserves both canonical source identities.
class AbsoluteHumidityEvaluator final : public core::IEvaluator {
 public:
  static constexpr std::string_view kProfileId = "absolute_humidity_magnus_v1";

  [[nodiscard]] const core::EvaluatorDescriptor& descriptor() const noexcept override;
  [[nodiscard]] core::EvaluationStatus evaluate(
      std::span<const core::Metric> inputs, core::MonotonicTimeMs now_ms,
      core::BoundedVector<core::Metric, core::kMaximumEvaluatorOutputs>& outputs) noexcept override;
};

}  // namespace enenra::evaluation
