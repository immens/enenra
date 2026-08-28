#pragma once

/// @file
/// @brief Bounded indoor-attention evaluator contracts.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/core/evaluator.h"
#include "enenra/core/metric.h"

namespace enenra::core {

struct ConditionResult {
  ConditionLevel level{ConditionLevel::good};
  FactorId factor{FactorId::none};
  MetricQuality quality{MetricQuality::unavailable};
  QualityReason reason{QualityReason::input_unavailable};
  CapabilityMask contributor_mask{};
  bool has_level{};
};

struct AttentionInputs {
  Metric carbon_dioxide{};
  Metric total_volatile_organic_compounds{};
  Metric temperature{};
  Metric relative_humidity{};
  Metric pm2_5{};
  Metric pm10{};
};

struct AttentionProfile {
  bool co2_enabled{true};
  bool voc_enabled{false};
  bool comfort_enabled{true};
  bool particulate_enabled{false};
};

struct AttentionSnapshot {
  ConditionResult co2{};
  ConditionResult particulate{};
  ConditionResult voc{};
  ConditionResult comfort{};
  ConditionResult overall{};
  FactorId dominant_factor{FactorId::none};
  ActionId primary_action{ActionId::none};
  MonotonicTimeMs evaluated_at_ms{};
  BoundedVector<Metric, 7> derived_metrics{};
};

class AttentionEvaluator final : public IEvaluator {
 public:
  static constexpr std::string_view kProfileId = "indoor_attention_v1";

  explicit AttentionEvaluator(AttentionProfile profile = {}) noexcept : profile_(profile) {}

  [[nodiscard]] AttentionSnapshot evaluate(const AttentionInputs& inputs,
                                           MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] const EvaluatorDescriptor& descriptor() const noexcept override;
  [[nodiscard]] EvaluationStatus evaluate(
      std::span<const Metric> inputs, MonotonicTimeMs now_ms,
      BoundedVector<Metric, kMaximumEvaluatorOutputs>& outputs) noexcept override;
  /// Replaces the startup profile and clears all transition history.
  void configure(AttentionProfile profile) noexcept;
  void reset() noexcept override;
  [[nodiscard]] const AttentionSnapshot& last_snapshot() const noexcept { return last_snapshot_; }
  [[nodiscard]] const AttentionProfile& profile() const noexcept { return profile_; }

 private:
  struct ClassifiedValue {
    ConditionLevel level{ConditionLevel::good};
    FactorId factor{FactorId::none};
  };

  class HysteresisTracker {
   public:
    [[nodiscard]] ClassifiedValue update(ClassifiedValue observed, bool recovery_ready,
                                         MonotonicTimeMs now_ms) noexcept;
    void suspend() noexcept;
    void reset() noexcept;
    [[nodiscard]] bool has_committed() const noexcept { return has_committed_; }
    [[nodiscard]] ClassifiedValue committed() const noexcept { return committed_; }

   private:
    ClassifiedValue committed_{};
    ClassifiedValue candidate_{};
    MonotonicTimeMs candidate_since_ms_{};
    bool has_committed_{};
    bool active_{};
    bool has_candidate_{};
  };

  class ParticulateWindow {
   public:
    struct Result {
      float mean{};
      bool ready{};
    };

    [[nodiscard]] Result update(const Metric& metric) noexcept;
    void reset() noexcept;

   private:
    struct Bucket {
      float sum{};
      std::uint16_t count{};
    };

    static constexpr std::size_t kBucketCount = 300;
    std::array<Bucket, kBucketCount> buckets_{};
    float bucket_mean_sum_{};
    MonotonicTimeMs first_second_{};
    MonotonicTimeMs last_second_{};
    MonotonicTimeMs last_sample_timestamp_ms_{};
    std::uint16_t populated_bucket_count_{};
    bool has_sample_{};
  };

  [[nodiscard]] static ConditionResult non_current_result(HysteresisTracker& tracker,
                                                          const Metric& metric,
                                                          CapabilityId contributor) noexcept;
  void evaluate_in_place(const AttentionInputs& inputs, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_co2(const Metric& metric, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_voc(const Metric& metric, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] static ConditionResult evaluate_particulate_metric(
      const Metric& metric, CapabilityId capability, FactorId factor, float recovery_margin,
      ParticulateWindow& window, HysteresisTracker& tracker, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_particulate(const AttentionInputs& inputs,
                                                     MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_temperature(const Metric& metric,
                                                     MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_humidity(const Metric& metric,
                                                  MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_comfort(const AttentionInputs& inputs,
                                                 MonotonicTimeMs now_ms) noexcept;

  AttentionProfile profile_;
  HysteresisTracker co2_tracker_{};
  HysteresisTracker pm2_5_tracker_{};
  HysteresisTracker pm10_tracker_{};
  HysteresisTracker voc_tracker_{};
  HysteresisTracker temperature_tracker_{};
  HysteresisTracker humidity_tracker_{};
  ParticulateWindow pm2_5_window_{};
  ParticulateWindow pm10_window_{};
  AttentionSnapshot last_snapshot_{};
};

}  // namespace enenra::core
