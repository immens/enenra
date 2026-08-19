#pragma once

/// @file
/// @brief Versioned canonical temperature/humidity to absolute-humidity evaluator.

#include "aqi/core/evaluator.h"

namespace aqi::core {

/// Stateless Sensirion-compatible absolute-humidity derivation.
///
/// The evaluator owns no input storage. It emits exactly one bounded derived
/// metric per call and preserves both canonical source identities.
class AbsoluteHumidityEvaluator final : public IEvaluator {
 public:
  static constexpr std::string_view kProfileId = "absolute_humidity_sensirion_v1";

  [[nodiscard]] const EvaluatorDescriptor& descriptor() const noexcept override;
  [[nodiscard]] EvaluationStatus evaluate(
      std::span<const Metric> inputs, MonotonicTimeMs now_ms,
      BoundedVector<Metric, kMaximumEvaluatorOutputs>& outputs) noexcept override;
  void reset() noexcept override;
};

}  // namespace aqi::core
