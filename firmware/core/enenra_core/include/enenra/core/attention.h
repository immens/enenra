#pragma once

/// @file
/// @brief Bounded indoor-attention evaluator contracts.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/core/attention_profile.h"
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
  Metric voc_index{.capability = CapabilityId::voc_index};
  Metric nox_index{.capability = CapabilityId::nox_index};
  Metric formaldehyde{.capability = CapabilityId::formaldehyde};
};

struct AttentionDomains {
  bool co2_enabled{true};
  bool voc_enabled{false};
  bool comfort_enabled{true};
  bool particulate_enabled{false};
  bool nox_enabled{false};
  bool formaldehyde_enabled{false};
  /// Expected VOC contributor before the first current sample; supplied by accepted topology.
  bool voc_index_enabled{false};
  /// Accepted tVOC capability, independent of current data and expert factor participation.
  bool tvoc_enabled{true};
  friend constexpr bool operator==(const AttentionDomains&, const AttentionDomains&) = default;
};

struct AttentionSnapshot {
  ConditionResult co2{};
  ConditionResult particulate{};
  ConditionResult voc{};
  ConditionResult nox{};
  ConditionResult formaldehyde{};
  ConditionResult comfort{};
  /// Existing component results before domain combination; no second threshold/window path.
  ConditionResult pm2_5{};
  ConditionResult pm10{};
  ConditionResult temperature{};
  ConditionResult relative_humidity{};
  ConditionResult overall{};
  FactorId dominant_factor{FactorId::none};
  ActionId primary_action{ActionId::none};
  MonotonicTimeMs evaluated_at_ms{};
  std::uint64_t profile_generation{};
  /// Bits use attention_factor_index(), never the configurable factor priority permutation.
  std::uint16_t excluded_factor_mask{};
  std::uint8_t base_factory_version{kAttentionFactoryProfileVersion};
  bool profile_modified{};
  BoundedVector<Metric, kMaximumEvaluatorOutputs> derived_metrics{};
};

class AttentionEvaluator final : public IEvaluator {
 public:
  static constexpr std::string_view kProfileId = "indoor_attention_v1";

  explicit AttentionEvaluator(AttentionDomains domains = {}) noexcept : domains_(domains) {}

  [[nodiscard]] AttentionSnapshot evaluate(const AttentionInputs& inputs,
                                           MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] const EvaluatorDescriptor& descriptor() const noexcept override;
  [[nodiscard]] EvaluationStatus evaluate(
      std::span<const Metric> inputs, MonotonicTimeMs now_ms,
      BoundedVector<Metric, kMaximumEvaluatorOutputs>& outputs) noexcept override;
  /// Replaces inventory-derived domain enablement and clears transition/window history.
  void configure_domains(AttentionDomains domains) noexcept;
  /// Applies one validated persisted profile generation and clears transition/window history.
  void configure_profile(const AttentionProfile& profile, std::uint64_t generation) noexcept;
  /// Advances the owning configuration generation without changing evaluator state.
  void set_profile_generation(std::uint64_t generation) noexcept {
    profile_generation_ = generation;
  }
  [[nodiscard]] const AttentionSnapshot& last_snapshot() const noexcept { return last_snapshot_; }
  [[nodiscard]] const AttentionProfile& profile() const noexcept { return profile_; }
  [[nodiscard]] const AttentionDomains& domains() const noexcept { return domains_; }
  [[nodiscard]] std::uint64_t profile_generation() const noexcept { return profile_generation_; }

 private:
  void reset_state() noexcept;

  struct ClassifiedValue {
    ConditionLevel level{ConditionLevel::good};
    FactorId factor{FactorId::none};
  };

  struct TransitionDwell {
    MonotonicTimeMs worsening_ms{};
    MonotonicTimeMs recovery_ms{};
  };

  class HysteresisTracker {
   public:
    [[nodiscard]] ClassifiedValue update(ClassifiedValue observed, bool recovery_ready,
                                         MonotonicTimeMs now_ms, TransitionDwell dwell) noexcept;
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

    [[nodiscard]] Result update(const Metric& metric, std::uint16_t window_seconds) noexcept;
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

  class FormaldehydeWindow {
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

    static constexpr std::size_t kBucketCount = 30;
    static constexpr MonotonicTimeMs kWindowDurationMs =
        static_cast<MonotonicTimeMs>(30U) * 60U * 1'000U;
    std::array<Bucket, kBucketCount> buckets_{};
    float bucket_mean_sum_{};
    MonotonicTimeMs last_minute_{};
    MonotonicTimeMs last_sample_timestamp_ms_{};
    MonotonicTimeMs window_started_at_ms_{};
    std::uint16_t populated_bucket_count_{};
    bool has_sample_{};
  };

  [[nodiscard]] static ConditionResult non_current_result(HysteresisTracker& tracker,
                                                          const Metric& metric,
                                                          CapabilityId contributor) noexcept;
  void evaluate_in_place(const AttentionInputs& inputs, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_co2(const Metric& metric, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_formaldehyde(const Metric& metric,
                                                      MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_voc(const AttentionInputs& inputs,
                                             MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_unsigned_gas(const Metric& metric, CapabilityId capability,
                                                      FactorId factor,
                                                      const UnsignedIncreasingAttentionBands& bands,
                                                      float recovery_margin,
                                                      HysteresisTracker& tracker,
                                                      MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] ConditionResult evaluate_particulate_metric(
      const Metric& metric, CapabilityId capability, FactorId factor, float recovery_margin,
      ParticulateWindow& window, HysteresisTracker& tracker, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_particulate(const AttentionInputs& inputs,
                                                     MonotonicTimeMs now_ms) noexcept;
  struct ComfortRange;
  [[nodiscard]] TransitionDwell transition_dwell() const noexcept;
  [[nodiscard]] ConditionResult evaluate_range(const Metric& metric, const ComfortRange& range,
                                               HysteresisTracker& tracker,
                                               MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] ConditionResult evaluate_comfort(const AttentionInputs& inputs,
                                                 MonotonicTimeMs now_ms) noexcept;

  AttentionProfile profile_{kFactoryAttentionProfile};
  AttentionDomains domains_{};
  std::uint64_t profile_generation_{};
  HysteresisTracker co2_tracker_{};
  HysteresisTracker pm2_5_tracker_{};
  HysteresisTracker pm10_tracker_{};
  HysteresisTracker voc_tracker_{};
  HysteresisTracker nox_tracker_{};
  HysteresisTracker formaldehyde_tracker_{};
  CapabilityId selected_voc_capability_{domains_.voc_index_enabled
                                            ? CapabilityId::voc_index
                                            : CapabilityId::total_volatile_organic_compounds};
  HysteresisTracker temperature_tracker_{};
  HysteresisTracker humidity_tracker_{};
  ParticulateWindow pm2_5_window_{};
  ParticulateWindow pm10_window_{};
  FormaldehydeWindow formaldehyde_window_{};
  AttentionSnapshot last_snapshot_{};
};

}  // namespace enenra::core
