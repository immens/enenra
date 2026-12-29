#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>

#include "enenra/core/attention.h"

namespace {
using namespace enenra::core;

// Independent expectations from SRS 7.6. Order in this table also fixes tie priority.
struct FactorCase {
  FactorId factor;
  ActionId action;
  Metric AttentionInputs::* field;
  CapabilityId capability;
  std::array<float, 3> limits;
  float margin;
  float direction{1};

  void put(AttentionInputs& inputs, float number, MonotonicTimeMs now = 0) const {
    const auto reading = capability_descriptor(capability).value_type == ValueType::uint32
                             ? MetricValue::from_uint32(static_cast<std::uint32_t>(number))
                             : MetricValue::from_float(number);
    inputs.*field = {.capability = capability,
                     .value = reading,
                     .timestamp_ms = now,
                     .quality = MetricQuality::valid,
                     .reason = QualityReason::none,
                     .kind = MetricKind::canonical,
                     .provenance = {"test", 1, capability_bit(capability)},
                     .has_value = true};
  }
};

constexpr auto factors = std::to_array<FactorCase>({
    {FactorId::pm2_5,
     ActionId::reduce_particle_sources,
     &AttentionInputs::pm2_5,
     CapabilityId::pm_mass_concentration_2_5,
     {15, 37.5F, 50},
     2},
    {FactorId::pm10,
     ActionId::reduce_particle_sources,
     &AttentionInputs::pm10,
     CapabilityId::pm_mass_concentration_10,
     {45, 75, 100},
     5},
    {FactorId::formaldehyde,
     ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows,
     &AttentionInputs::formaldehyde,
     CapabilityId::formaldehyde,
     {40, 80, 100},
     10},
    {FactorId::carbon_dioxide,
     ActionId::improve_ventilation_if_outdoor_air_allows,
     &AttentionInputs::carbon_dioxide,
     CapabilityId::carbon_dioxide,
     {800, 1000, 1500},
     50},
    {FactorId::nox_index,
     ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows,
     &AttentionInputs::nox_index,
     CapabilityId::nox_index,
     {20, 150, 300},
     0},
    {FactorId::voc_index,
     ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows,
     &AttentionInputs::voc_index,
     CapabilityId::voc_index,
     {150, 250, 400},
     0},
    {FactorId::tvoc,
     ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows,
     &AttentionInputs::total_volatile_organic_compounds,
     CapabilityId::total_volatile_organic_compounds,
     {200, 600, 2000},
     50},
    {FactorId::humidity_high,
     ActionId::reduce_humidity,
     &AttentionInputs::relative_humidity,
     CapabilityId::relative_humidity,
     {50, 60, 70},
     3},
    {FactorId::humidity_low,
     ActionId::increase_humidity_cautiously,
     &AttentionInputs::relative_humidity,
     CapabilityId::relative_humidity,
     {30, 25, 20},
     3,
     -1},
    {FactorId::temperature_high,
     ActionId::cool_room,
     &AttentionInputs::temperature,
     CapabilityId::temperature,
     {24, 27, 30},
     0.5F},
    {FactorId::temperature_low,
     ActionId::warm_room,
     &AttentionInputs::temperature,
     CapabilityId::temperature,
     {18, 16, 12},
     0.5F,
     -1},
});
static_assert(factors.size() == kAttentionFactorCount);
constexpr AttentionDomains domains{.voc_enabled = true,
                                   .particulate_enabled = true,
                                   .nox_enabled = true,
                                   .formaldehyde_enabled = true,
                                   .voc_index_enabled = true};

TEST_CASE("TEST-016 factory thresholds and advice for every factor and level") {
  for (const auto& item : factors) {
    CAPTURE(item.factor);
    for (std::size_t band = 0; band < item.limits.size(); ++band) {
      for (const auto offset : {0, 1}) {
        const auto level = static_cast<ConditionLevel>(band + offset);
        const float number = item.limits[band] + offset * item.direction;
        CAPTURE(number);
        AttentionInputs inputs;
        item.put(inputs, number);
        const auto result = AttentionEvaluator(domains).evaluate(inputs, 0);
        CHECK(result.overall.has_level);
        CHECK_EQ(result.overall.level, level);
        CHECK_EQ(result.dominant_factor,
                 level == ConditionLevel::good ? FactorId::none : item.factor);
        CHECK_EQ(result.primary_action,
                 level == ConditionLevel::good ? ActionId::none : item.action);
      }
    }
  }
}

TEST_CASE("TEST-016 live expert thresholds change all eleven factor decisions") {
  auto profile = kFactoryAttentionProfile;
  profile.pm2_5.good_upper = 14;
  profile.pm10.good_upper = 44;
  profile.formaldehyde.good_upper = 39;
  profile.carbon_dioxide.good_upper = 799;
  profile.nox_index.good_upper = 19;
  profile.voc_index.good_upper = 149;
  profile.tvoc.good_upper = 199;
  profile.relative_humidity.good_upper = 49;
  profile.relative_humidity.low_fair_upper = 31;
  profile.temperature.good_upper = 23;
  profile.temperature.low_fair_upper = 19;
  CHECK_EQ(validate_attention_profile(profile), AttentionProfileStatus::ok);
  for (const auto& item : factors) {
    CAPTURE(item.factor);
    AttentionInputs inputs;
    item.put(inputs, item.limits.front());
    AttentionEvaluator evaluator(domains);
    evaluator.configure_profile(profile, 2);
    const auto custom = evaluator.evaluate(inputs, 0);
    CHECK_EQ(custom.overall.level, ConditionLevel::fair);
    CHECK_EQ(custom.dominant_factor, item.factor);
    CHECK_EQ(custom.primary_action, item.action);
    evaluator.configure_profile(kFactoryAttentionProfile, 3);
    CHECK_EQ(evaluator.evaluate(inputs, 1).overall.level, ConditionLevel::good);
  }
}

TEST_CASE("TEST-016 every simultaneous tie follows factory or reversed expert order") {
  auto reversed = kFactoryAttentionProfile;
  std::ranges::reverse(reversed.factor_order);
  CHECK_EQ(validate_attention_profile(reversed), AttentionProfileStatus::ok);
  for (std::size_t i = 0; i < factors.size(); ++i) {
    const auto& first = factors[i];
    CHECK_EQ(kFactoryAttentionProfile.factor_order[i], first.factor);
    for (std::size_t j = i + 1; j < factors.size(); ++j) {
      const auto& second = factors[j];
      if (first.field == second.field) continue;  // Opposite sides of the same reading.
      CAPTURE(first.factor);
      CAPTURE(second.factor);
      AttentionInputs inputs;
      first.put(inputs, first.limits[1]);
      second.put(inputs, second.limits[1]);
      AttentionEvaluator evaluator(domains);
      CHECK_EQ(evaluator.evaluate(inputs, 0).dominant_factor, first.factor);
      evaluator.configure_profile(reversed, 2);
      const auto result = evaluator.evaluate(inputs, 1);
      // A current VOC Index always takes precedence over its tVOC fallback.
      const auto& winner =
          first.factor == FactorId::voc_index && second.factor == FactorId::tvoc ? first : second;
      CHECK_EQ(result.dominant_factor, winner.factor);
      CHECK_EQ(result.primary_action, winner.action);
    }
  }
}

TEST_CASE("TEST-016 recovery margins and time boundaries apply to every band") {
  for (const auto& item : factors) {
    CAPTURE(item.factor);
    for (std::size_t band = 0; band < item.limits.size(); ++band) {
      const auto limit = item.limits[band];
      CAPTURE(limit);
      const auto worse = static_cast<ConditionLevel>(band + 1);
      const auto better = static_cast<ConditionLevel>(band);
      for (const bool ready : {false, true}) {
        CAPTURE(ready);
        AttentionEvaluator evaluator(domains);
        auto evaluate = [&](float number, MonotonicTimeMs now) {
          AttentionInputs sample;
          item.put(sample, number, now);
          return evaluator.evaluate(sample, now).overall.level;
        };
        const float start = limit + item.direction;
        CHECK_EQ(evaluate(start, 0), worse);
        const float step =
            capability_descriptor(item.capability).value_type == ValueType::uint32 ? 1.0F : 0.25F;
        const float target = limit - item.direction * (ready ? item.margin : item.margin - step);
        // Set the first bucket mean exactly, then keep it constant across the dwell.
        const bool averaged = item.factor == FactorId::pm2_5 || item.factor == FactorId::pm10 ||
                              item.factor == FactorId::formaldehyde;
        CHECK_EQ(evaluate(averaged ? 2 * target - start : target, 1), worse);
        for (MonotonicTimeMs now = 1000; now < 120'000; now += 1000) {
          static_cast<void>(evaluate(target, now));
        }
        CHECK_EQ(evaluate(target, 120'000), worse);
        CHECK_EQ(evaluate(target, 120'001), ready ? better : worse);
      }
    }
  }
}
}  // namespace
