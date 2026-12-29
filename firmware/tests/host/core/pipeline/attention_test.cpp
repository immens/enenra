#include "enenra/core/attention.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

namespace {

using enenra::core::ActionId;
using enenra::core::attention_factor_index;
using enenra::core::AttentionEvaluator;
using enenra::core::AttentionInputs;
using enenra::core::AttentionProfile;
using enenra::core::AttentionProfileStatus;
using enenra::core::AttentionSnapshot;
using enenra::core::CapabilityId;
using enenra::core::ConditionLevel;
using enenra::core::FactorId;
using enenra::core::kAttentionFactoryProfileVersion;
using enenra::core::kFactoryAttentionProfile;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::QualityReason;
using enenra::core::validate_attention_profile;

[[nodiscard]] Metric value(const CapabilityId capability, const float number,
                           const std::uint64_t timestamp = 0,
                           const MetricQuality quality = MetricQuality::valid,
                           const QualityReason reason = QualityReason::none) {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_float(number),
      .timestamp_ms = timestamp,
      .quality = quality,
      .reason = reason,
      .kind = MetricKind::canonical,
      .provenance = {"test", 1, enenra::core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] Metric unavailable(const CapabilityId capability) {
  return Metric{
      .capability = capability,
      .quality = MetricQuality::unavailable,
      .reason = QualityReason::input_unavailable,
      .kind = MetricKind::canonical,
      .has_value = false,
  };
}

[[nodiscard]] Metric unsigned_value(const CapabilityId capability, const std::uint32_t number,
                                    const std::uint64_t timestamp = 0,
                                    const MetricQuality quality = MetricQuality::valid,
                                    const QualityReason reason = QualityReason::none) {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_uint32(number),
      .timestamp_ms = timestamp,
      .quality = quality,
      .reason = reason,
      .kind = MetricKind::canonical,
      .provenance = {"test", 2, enenra::core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] AttentionInputs inputs(const float co2, const float temperature = 21.0F,
                                     const float humidity = 40.0F,
                                     const std::uint64_t timestamp = 0) {
  return AttentionInputs{
      .carbon_dioxide = value(CapabilityId::carbon_dioxide, co2, timestamp),
      .temperature = value(CapabilityId::temperature, temperature, timestamp),
      .relative_humidity = value(CapabilityId::relative_humidity, humidity, timestamp),
  };
}

[[nodiscard]] AttentionInputs particulate_inputs(const float pm2_5, const float pm10,
                                                 const std::uint64_t timestamp = 0) {
  AttentionInputs sample = inputs(700.0F, 21.0F, 40.0F, timestamp);
  sample.pm2_5 = value(CapabilityId::pm_mass_concentration_2_5, pm2_5, timestamp);
  sample.pm10 = value(CapabilityId::pm_mass_concentration_10, pm10, timestamp);
  return sample;
}

[[nodiscard]] AttentionInputs formaldehyde_inputs(
    const float formaldehyde, const std::uint64_t timestamp = 0,
    const MetricQuality quality = MetricQuality::valid,
    const QualityReason reason = QualityReason::none) {
  AttentionInputs sample = inputs(700.0F, 21.0F, 40.0F, timestamp);
  sample.formaldehyde = value(CapabilityId::formaldehyde, formaldehyde, timestamp, quality, reason);
  return sample;
}

TEST_CASE("attention evaluator classifies CO2 boundaries") {
  constexpr std::array<std::pair<float, ConditionLevel>, 8> cases{{
      {0.0F, ConditionLevel::good},
      {800.0F, ConditionLevel::good},
      {800.1F, ConditionLevel::fair},
      {1'000.0F, ConditionLevel::fair},
      {1'000.1F, ConditionLevel::poor},
      {1'500.0F, ConditionLevel::poor},
      {1'500.1F, ConditionLevel::very_poor},
      {40'000.0F, ConditionLevel::very_poor},
  }};
  for (const auto& [co2, expected] : cases) {
    AttentionEvaluator evaluator;
    CAPTURE(co2);
    CHECK_EQ(evaluator.evaluate(inputs(co2), 0).co2.level, expected);
  }
}

TEST_CASE("attention evaluator classifies TVOC boundaries and recovery") {
  constexpr std::array<std::pair<std::uint32_t, ConditionLevel>, 8> cases{{
      {0U, ConditionLevel::good},
      {200U, ConditionLevel::good},
      {201U, ConditionLevel::fair},
      {600U, ConditionLevel::fair},
      {601U, ConditionLevel::poor},
      {2'000U, ConditionLevel::poor},
      {2'001U, ConditionLevel::very_poor},
      {60'000U, ConditionLevel::very_poor},
  }};
  for (const auto& [tvoc, expected] : cases) {
    AttentionEvaluator evaluator{
        {.co2_enabled = true, .voc_enabled = true, .comfort_enabled = true}};
    AttentionInputs sample = inputs(700.0F);
    sample.total_volatile_organic_compounds =
        unsigned_value(CapabilityId::total_volatile_organic_compounds, tvoc);
    CAPTURE(tvoc);
    CHECK_EQ(evaluator.evaluate(sample, 0).voc.level, expected);
  }

  AttentionEvaluator evaluator{{.co2_enabled = true, .voc_enabled = true, .comfort_enabled = true}};
  AttentionInputs sample = inputs(700.0F);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 700U);
  CHECK_EQ(evaluator.evaluate(sample, 0).voc.level, ConditionLevel::poor);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 551U);
  CHECK_EQ(evaluator.evaluate(sample, 1).voc.level, ConditionLevel::poor);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 550U);
  CHECK_EQ(evaluator.evaluate(sample, 10).voc.level, ConditionLevel::poor);
  CHECK_EQ(evaluator.evaluate(sample, 120'010).voc.level, ConditionLevel::fair);
}

TEST_CASE("attention evaluator classifies particulate boundaries provisionally") {
  struct ParticulateCase {
    float pm2_5;
    float pm10;
    ConditionLevel expected;
    FactorId factor;
  };
  constexpr std::array<ParticulateCase, 8> cases{{
      {15.0F, 45.0F, ConditionLevel::good, FactorId::pm2_5},
      {15.1F, 45.0F, ConditionLevel::fair, FactorId::pm2_5},
      {37.5F, 45.0F, ConditionLevel::fair, FactorId::pm2_5},
      {37.6F, 45.0F, ConditionLevel::poor, FactorId::pm2_5},
      {50.1F, 45.0F, ConditionLevel::very_poor, FactorId::pm2_5},
      {10.0F, 45.1F, ConditionLevel::fair, FactorId::pm10},
      {10.0F, 75.1F, ConditionLevel::poor, FactorId::pm10},
      {10.0F, 100.1F, ConditionLevel::very_poor, FactorId::pm10},
  }};
  for (const ParticulateCase& test_case : cases) {
    AttentionEvaluator evaluator{{.co2_enabled = true,
                                  .voc_enabled = false,
                                  .comfort_enabled = true,
                                  .particulate_enabled = true}};
    const auto result = evaluator.evaluate(particulate_inputs(test_case.pm2_5, test_case.pm10), 0);
    CAPTURE(test_case.pm2_5);
    CAPTURE(test_case.pm10);
    CHECK_EQ(result.particulate.level, test_case.expected);
    CHECK_EQ(result.particulate.factor, test_case.factor);
    CHECK_EQ(result.particulate.quality, MetricQuality::degraded);
    CHECK_EQ(result.particulate.reason, QualityReason::warming_window);
  }
}

TEST_CASE("invalid particulate frames withdraw a previously dominant room factor immediately") {
  AttentionEvaluator evaluator{{.co2_enabled = true,
                                .voc_enabled = false,
                                .comfort_enabled = true,
                                .particulate_enabled = true}};
  auto sample = particulate_inputs(100.0F, 200.0F, 100);
  CHECK_EQ(evaluator.evaluate(sample, 100).overall.level, ConditionLevel::very_poor);
  sample.pm2_5.quality = MetricQuality::invalid;
  sample.pm10.quality = MetricQuality::invalid;
  const auto excluded = evaluator.evaluate(sample, 101);
  CHECK_FALSE(excluded.particulate.has_level);
  CHECK_EQ(excluded.overall.level, ConditionLevel::good);
}

TEST_CASE("particulate window becomes valid after 300 seconds and resets after a fresh gap") {
  AttentionEvaluator evaluator{{.co2_enabled = true,
                                .voc_enabled = false,
                                .comfort_enabled = true,
                                .particulate_enabled = true}};
  for (std::uint64_t second = 0; second < 299; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    const auto snapshot =
        evaluator.evaluate(particulate_inputs(12.0F, 30.0F, timestamp), timestamp);
    CHECK_EQ(snapshot.particulate.reason, QualityReason::warming_window);
  }
  const auto ready = evaluator.evaluate(particulate_inputs(12.0F, 30.0F, 299'000), 299'000);
  CHECK_EQ(ready.particulate.level, ConditionLevel::good);
  CHECK_EQ(ready.particulate.quality, MetricQuality::valid);
  CHECK_EQ(ready.particulate.reason, QualityReason::none);

  const auto duplicate = evaluator.evaluate(particulate_inputs(9'000.0F, 30.0F, 299'000), 299'001);
  CHECK_EQ(duplicate.particulate.level, ConditionLevel::good);
  const auto boundary = evaluator.evaluate(particulate_inputs(12.0F, 30.0F, 302'000), 302'000);
  CHECK_EQ(boundary.particulate.quality, MetricQuality::valid);
  auto backward = evaluator;
  const auto earlier = backward.evaluate(particulate_inputs(12.0F, 30.0F, 301'999), 302'001);
  CHECK_EQ(earlier.particulate.reason, QualityReason::warming_window);
  const auto reset = evaluator.evaluate(particulate_inputs(12.0F, 30.0F, 305'001), 305'001);
  CHECK_EQ(reset.particulate.quality, MetricQuality::degraded);
  CHECK_EQ(reset.particulate.reason, QualityReason::warming_window);
}

TEST_CASE("particulate evaluator uses values whose manufacturer accuracy is not guaranteed") {
  AttentionEvaluator evaluator{{.co2_enabled = true,
                                .voc_enabled = false,
                                .comfort_enabled = true,
                                .particulate_enabled = true}};
  enenra::core::AttentionSnapshot snapshot{};
  for (std::uint64_t second = 0; second < 300; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    AttentionInputs sample = particulate_inputs(3'541.34326F, 4'000.0F, timestamp);
    sample.pm2_5.quality = MetricQuality::degraded;
    sample.pm2_5.reason = QualityReason::accuracy_not_guaranteed;
    sample.pm10.quality = MetricQuality::degraded;
    sample.pm10.reason = QualityReason::accuracy_not_guaranteed;
    snapshot = evaluator.evaluate(sample, timestamp);
  }
  CHECK_EQ(snapshot.particulate.level, ConditionLevel::very_poor);
  CHECK_EQ(snapshot.particulate.quality, MetricQuality::degraded);
  CHECK_EQ(snapshot.particulate.reason, QualityReason::input_degraded);
  CHECK_EQ(snapshot.particulate.factor, FactorId::pm2_5);
}

TEST_CASE("particulate evaluator preserves a current partial input") {
  AttentionEvaluator evaluator{{.co2_enabled = true,
                                .voc_enabled = false,
                                .comfort_enabled = true,
                                .particulate_enabled = true}};
  AttentionInputs sample = particulate_inputs(60.0F, 30.0F);
  sample.pm10 = unavailable(CapabilityId::pm_mass_concentration_10);
  const auto snapshot = evaluator.evaluate(sample, 0);
  CHECK_EQ(snapshot.particulate.level, ConditionLevel::very_poor);
  CHECK_EQ(snapshot.particulate.factor, FactorId::pm2_5);
  CHECK_EQ(snapshot.particulate.quality, MetricQuality::degraded);
  CHECK_EQ(snapshot.particulate.reason, QualityReason::partial_inputs);
  CHECK_EQ(snapshot.primary_action, ActionId::reduce_particle_sources);
}

TEST_CASE("AQI-021 formaldehyde boundaries are provisional during the fixed window") {
  constexpr std::array<std::pair<float, ConditionLevel>, 8> cases{{
      {0.0F, ConditionLevel::good},
      {40.0F, ConditionLevel::good},
      {40.1F, ConditionLevel::fair},
      {80.0F, ConditionLevel::fair},
      {80.1F, ConditionLevel::poor},
      {100.0F, ConditionLevel::poor},
      {100.1F, ConditionLevel::very_poor},
      {2'000.0F, ConditionLevel::very_poor},
  }};
  for (const auto& [formaldehyde, expected] : cases) {
    AttentionEvaluator evaluator(
        {.co2_enabled = false, .comfort_enabled = false, .formaldehyde_enabled = true});
    const AttentionSnapshot snapshot = evaluator.evaluate(formaldehyde_inputs(formaldehyde), 0U);
    CAPTURE(formaldehyde);
    CHECK_EQ(snapshot.formaldehyde.level, expected);
    CHECK_EQ(snapshot.formaldehyde.factor, FactorId::formaldehyde);
    CHECK_EQ(snapshot.formaldehyde.quality, MetricQuality::degraded);
    CHECK_EQ(snapshot.formaldehyde.reason, QualityReason::warming_window);
  }
}

TEST_CASE("AQI-021 formaldehyde window becomes valid at 30 minutes and resets after a gap") {
  AttentionEvaluator evaluator(
      {.co2_enabled = false, .comfort_enabled = false, .formaldehyde_enabled = true});
  AttentionSnapshot snapshot{};
  for (std::uint64_t second = 0U; second <= 1'800U; ++second) {
    if (second == 900U) {
      continue;
    }
    const std::uint64_t timestamp = second * 1'000U;
    snapshot = evaluator.evaluate(formaldehyde_inputs(35.0F, timestamp), timestamp);
  }
  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::good);
  CHECK_EQ(snapshot.formaldehyde.quality, MetricQuality::valid);
  CHECK_EQ(snapshot.formaldehyde.reason, QualityReason::none);

  snapshot = evaluator.evaluate(formaldehyde_inputs(35.0F, 1'805'001U), 1'805'001U);
  CHECK_EQ(snapshot.formaldehyde.quality, MetricQuality::degraded);
  CHECK_EQ(snapshot.formaldehyde.reason, QualityReason::warming_window);
}

TEST_CASE("AQI-021 formaldehyde averages bucket means and ignores duplicate observations") {
  AttentionEvaluator evaluator(
      {.co2_enabled = false, .comfort_enabled = false, .formaldehyde_enabled = true});
  AttentionProfile profile = kFactoryAttentionProfile;
  profile.formaldehyde = {.good_upper = 20.0F, .fair_upper = 40.0F, .poor_upper = 60.0F};
  profile.recovery_margin.formaldehyde = 0.0F;
  profile.worsening_dwell_seconds = 0U;
  profile.recovery_dwell_seconds = 0U;
  evaluator.configure_profile(profile, 1U);

  AttentionSnapshot snapshot{};
  for (std::uint64_t second = 0U; second <= 1'800U; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    snapshot = evaluator.evaluate(formaldehyde_inputs(0.0F, timestamp), timestamp);
    if (second >= 60U && second < 120U) {
      static_cast<void>(evaluator.evaluate(formaldehyde_inputs(1'000.0F, timestamp), timestamp));
      snapshot =
          evaluator.evaluate(formaldehyde_inputs(1'000.0F, timestamp + 500U), timestamp + 500U);
    }
  }

  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::good);
  CHECK_EQ(snapshot.formaldehyde.quality, MetricQuality::valid);
}

TEST_CASE("AQI-021 formaldehyde recovery uses the ten ppb margin on its rolling mean") {
  AttentionEvaluator evaluator(
      {.co2_enabled = false, .comfort_enabled = false, .formaldehyde_enabled = true});
  AttentionProfile profile = kFactoryAttentionProfile;
  profile.worsening_dwell_seconds = 0U;
  profile.recovery_dwell_seconds = 0U;
  evaluator.configure_profile(profile, 1U);
  AttentionSnapshot snapshot{};
  for (std::uint64_t second = 0U; second <= 1'800U; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    snapshot = evaluator.evaluate(formaldehyde_inputs(101.0F, timestamp), timestamp);
  }
  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::very_poor);

  for (std::uint64_t second = 1'801U; second <= 2'100U; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    snapshot = evaluator.evaluate(formaldehyde_inputs(89.0F, timestamp), timestamp);
  }
  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::very_poor);

  for (std::uint64_t second = 2'101U; second <= 3'600U; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    snapshot = evaluator.evaluate(formaldehyde_inputs(89.0F, timestamp), timestamp);
  }
  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::poor);
}

TEST_CASE("AQI-021 formaldehyde quality and tie order propagate independently of level") {
  AttentionEvaluator evaluator(
      {.co2_enabled = true, .comfort_enabled = false, .formaldehyde_enabled = true});
  AttentionSnapshot snapshot{};
  for (std::uint64_t second = 0U; second <= 1'800U; ++second) {
    const std::uint64_t timestamp = second * 1'000U;
    AttentionInputs sample = formaldehyde_inputs(250.0F, timestamp, MetricQuality::degraded,
                                                 QualityReason::accuracy_not_guaranteed);
    sample.carbon_dioxide = value(CapabilityId::carbon_dioxide, 900.0F, timestamp);
    snapshot = evaluator.evaluate(sample, timestamp);
  }
  CHECK_EQ(snapshot.formaldehyde.level, ConditionLevel::very_poor);
  CHECK_EQ(snapshot.formaldehyde.quality, MetricQuality::degraded);
  CHECK_EQ(snapshot.formaldehyde.reason, QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(snapshot.dominant_factor, FactorId::formaldehyde);
  CHECK_EQ(snapshot.primary_action,
           ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows);

  evaluator.configure_profile(kFactoryAttentionProfile, 2U);
  AttentionInputs tied = formaldehyde_inputs(50.0F, 0U);
  tied.carbon_dioxide = value(CapabilityId::carbon_dioxide, 900.0F);
  const AttentionSnapshot tie = evaluator.evaluate(tied, 0U);
  CHECK_EQ(tie.overall.level, ConditionLevel::fair);
  CHECK_EQ(tie.dominant_factor, FactorId::formaldehyde);
}

TEST_CASE("attention evaluator classifies comfort boundaries") {
  constexpr std::array<std::pair<float, ConditionLevel>, 12> temperature_cases{{
      {11.9F, ConditionLevel::very_poor},
      {12.0F, ConditionLevel::poor},
      {15.9F, ConditionLevel::poor},
      {16.0F, ConditionLevel::fair},
      {17.9F, ConditionLevel::fair},
      {18.0F, ConditionLevel::good},
      {24.0F, ConditionLevel::good},
      {24.1F, ConditionLevel::fair},
      {27.0F, ConditionLevel::fair},
      {27.1F, ConditionLevel::poor},
      {30.0F, ConditionLevel::poor},
      {30.1F, ConditionLevel::very_poor},
  }};
  for (const auto& [temperature, expected] : temperature_cases) {
    AttentionEvaluator evaluator;
    CAPTURE(temperature);
    CHECK_EQ(evaluator.evaluate(inputs(700.0F, temperature, 40.0F), 0).comfort.level, expected);
  }

  constexpr std::array<std::pair<float, ConditionLevel>, 12> humidity_cases{{
      {19.9F, ConditionLevel::very_poor},
      {20.0F, ConditionLevel::poor},
      {24.9F, ConditionLevel::poor},
      {25.0F, ConditionLevel::fair},
      {29.9F, ConditionLevel::fair},
      {30.0F, ConditionLevel::good},
      {50.0F, ConditionLevel::good},
      {50.1F, ConditionLevel::fair},
      {60.0F, ConditionLevel::fair},
      {60.1F, ConditionLevel::poor},
      {70.0F, ConditionLevel::poor},
      {70.1F, ConditionLevel::very_poor},
  }};
  for (const auto& [humidity, expected] : humidity_cases) {
    AttentionEvaluator evaluator;
    CAPTURE(humidity);
    CHECK_EQ(evaluator.evaluate(inputs(700.0F, 21.0F, humidity), 0).comfort.level, expected);
  }
}

TEST_CASE("attention evaluator applies comfort recovery margins") {
  AttentionEvaluator temperature_high;
  CHECK_EQ(temperature_high.evaluate(inputs(700.0F, 28.0F), 0).comfort.level, ConditionLevel::poor);
  CHECK_EQ(temperature_high.evaluate(inputs(700.0F, 26.6F), 1).comfort.level, ConditionLevel::poor);
  CHECK_EQ(temperature_high.evaluate(inputs(700.0F, 26.5F), 10).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(temperature_high.evaluate(inputs(700.0F, 26.5F), 120'010).comfort.level,
           ConditionLevel::fair);

  AttentionEvaluator temperature_low;
  CHECK_EQ(temperature_low.evaluate(inputs(700.0F, 14.0F), 0).comfort.level, ConditionLevel::poor);
  CHECK_EQ(temperature_low.evaluate(inputs(700.0F, 16.4F), 1).comfort.level, ConditionLevel::poor);
  CHECK_EQ(temperature_low.evaluate(inputs(700.0F, 16.5F), 10).comfort.level, ConditionLevel::poor);
  CHECK_EQ(temperature_low.evaluate(inputs(700.0F, 16.5F), 120'010).comfort.level,
           ConditionLevel::fair);

  AttentionEvaluator humidity_high;
  CHECK_EQ(humidity_high.evaluate(inputs(700.0F, 21.0F, 65.0F), 0).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_high.evaluate(inputs(700.0F, 21.0F, 57.1F), 1).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_high.evaluate(inputs(700.0F, 21.0F, 57.0F), 10).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_high.evaluate(inputs(700.0F, 21.0F, 57.0F), 120'010).comfort.level,
           ConditionLevel::fair);

  AttentionEvaluator humidity_low;
  CHECK_EQ(humidity_low.evaluate(inputs(700.0F, 21.0F, 22.0F), 0).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_low.evaluate(inputs(700.0F, 21.0F, 27.9F), 1).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_low.evaluate(inputs(700.0F, 21.0F, 28.0F), 10).comfort.level,
           ConditionLevel::poor);
  CHECK_EQ(humidity_low.evaluate(inputs(700.0F, 21.0F, 28.0F), 120'010).comfort.level,
           ConditionLevel::fair);
}

TEST_CASE("attention evaluator applies timed hysteresis and resets on profile configuration") {
  AttentionEvaluator evaluator;
  CHECK_EQ(evaluator.evaluate(inputs(700.0F), 0).co2.level, ConditionLevel::good);
  CHECK_EQ(evaluator.evaluate(inputs(1'200.0F), 1).co2.level, ConditionLevel::good);
  evaluator.set_profile_generation(7U);
  const AttentionSnapshot pending = evaluator.evaluate(inputs(1'200.0F), 30'000);
  CHECK_EQ(pending.co2.level, ConditionLevel::good);
  CHECK_EQ(pending.profile_generation, 7U);
  CHECK_EQ(evaluator.evaluate(inputs(1'200.0F), 30'001).co2.level, ConditionLevel::poor);

  CHECK_EQ(evaluator.evaluate(inputs(980.0F), 31'000).co2.level, ConditionLevel::poor);
  CHECK_EQ(evaluator.evaluate(inputs(980.0F), 200'000).co2.level, ConditionLevel::poor);
  CHECK_EQ(evaluator.evaluate(inputs(900.0F), 201'000).co2.level, ConditionLevel::poor);
  CHECK_EQ(evaluator.evaluate(inputs(900.0F), 321'000).co2.level, ConditionLevel::fair);

  static_cast<void>(evaluator.evaluate(inputs(1'600.0F), 321'001));
  const auto profile = evaluator.profile();
  evaluator.configure_profile(profile, 1U);
  CHECK_EQ(evaluator.evaluate(inputs(1'600.0F), 321'002).co2.level, ConditionLevel::very_poor);
}

TEST_CASE("interrupted worsening and recovery restart the entire dwell") {
  AttentionEvaluator evaluator;
  const auto condition = [&](std::uint64_t now, float ppm) {
    return evaluator.evaluate(inputs(ppm, 21, 40, now), now).co2.level;
  };
  CHECK_EQ(condition(0, 700), ConditionLevel::good);
  CHECK_EQ(condition(1, 1800), ConditionLevel::good);
  CHECK_EQ(condition(30'000, 700), ConditionLevel::good);
  CHECK_EQ(condition(30'001, 1800), ConditionLevel::good);
  CHECK_EQ(condition(60'000, 1800), ConditionLevel::good);
  CHECK_EQ(condition(60'001, 1800), ConditionLevel::very_poor);
  CHECK_EQ(condition(60'002, 750), ConditionLevel::very_poor);
  CHECK_EQ(condition(180'001, 751), ConditionLevel::very_poor);
  CHECK_EQ(condition(180'002, 750), ConditionLevel::very_poor);
  CHECK_EQ(condition(300'001, 750), ConditionLevel::very_poor);
  CHECK_EQ(condition(300'002, 750), ConditionLevel::good);
}

TEST_CASE("reboot, topology and profile changes clear both windows and pending dwell") {
  constexpr enenra::core::AttentionDomains domains{.particulate_enabled = true,
                                                   .formaldehyde_enabled = true};
  AttentionEvaluator evaluator(domains);
  const auto sample = [](std::uint64_t now, float ppm) {
    auto reading = particulate_inputs(10, 20, now);
    reading.formaldehyde = value(CapabilityId::formaldehyde, 30, now);
    reading.carbon_dioxide = value(CapabilityId::carbon_dioxide, ppm, now);
    return reading;
  };
  for (std::uint64_t now = 0; now < 1'800'000; now += 3000) {
    static_cast<void>(evaluator.evaluate(sample(now, 700), now));
  }
  const auto ready = evaluator.evaluate(sample(1'800'000, 1600), 1'800'000);
  CHECK_EQ(ready.particulate.quality, MetricQuality::valid);
  CHECK_EQ(ready.formaldehyde.quality, MetricQuality::valid);
  CHECK_EQ(ready.co2.level, ConditionLevel::good);
  SUBCASE("fresh instance") { evaluator = AttentionEvaluator(domains); }
  SUBCASE("different topology") {
    auto changed = domains;
    changed.voc_enabled = true;
    evaluator.configure_domains(changed);
  }
  SUBCASE("live override") {
    auto changed = kFactoryAttentionProfile;
    changed.worsening_dwell_seconds = 60;
    evaluator.configure_profile(changed, 2);
  }
  const auto fresh = evaluator.evaluate(sample(1'801'000, 1600), 1'801'000);
  CHECK_EQ(fresh.particulate.reason, QualityReason::warming_window);
  CHECK_EQ(fresh.formaldehyde.reason, QualityReason::warming_window);
  CHECK_EQ(fresh.co2.level, ConditionLevel::very_poor);
}

TEST_CASE("attention evaluator consumes one validated custom profile generation") {
  AttentionEvaluator evaluator;
  AttentionProfile profile = kFactoryAttentionProfile;
  profile.carbon_dioxide = {.good_upper = 1'000.0F, .fair_upper = 1'200.0F, .poor_upper = 1'600.0F};
  profile.recovery_margin.carbon_dioxide = 25.0F;
  profile.worsening_dwell_seconds = 0U;
  profile.factor_order = {
      FactorId::temperature_high, FactorId::pm2_5,          FactorId::pm10,
      FactorId::formaldehyde,     FactorId::carbon_dioxide, FactorId::tvoc,
      FactorId::humidity_high,    FactorId::humidity_low,   FactorId::temperature_low,
      FactorId::voc_index,        FactorId::nox_index};
  profile.factor_actions[attention_factor_index(FactorId::temperature_high)] = ActionId::none;
  CHECK_EQ(validate_attention_profile(profile), AttentionProfileStatus::ok);
  evaluator.configure_profile(profile, 9U);

  const AttentionSnapshot good = evaluator.evaluate(inputs(900.0F), 1U);
  CHECK_EQ(good.co2.level, ConditionLevel::good);
  CHECK_EQ(good.profile_generation, 9U);
  CHECK_EQ(good.base_factory_version, kAttentionFactoryProfileVersion);
  CHECK(good.profile_modified);

  const AttentionSnapshot tied = evaluator.evaluate(inputs(1'300.0F, 29.0F, 40.0F), 2U);
  CHECK_EQ(tied.overall.level, ConditionLevel::poor);
  CHECK_EQ(tied.dominant_factor, FactorId::carbon_dioxide);
  CHECK_EQ(tied.primary_action, ActionId::improve_ventilation_if_outdoor_air_allows);
}

TEST_CASE("AQI-019 excluded comfort sides do not determine condition or hide the opposite side") {
  constexpr std::array<FactorId, 4> factors{FactorId::humidity_high, FactorId::humidity_low,
                                            FactorId::temperature_high, FactorId::temperature_low};
  for (const FactorId factor : factors) {
    CAPTURE(factor);
    AttentionEvaluator evaluator;
    AttentionProfile profile = kFactoryAttentionProfile;
    profile.worsening_dwell_seconds = 0U;
    profile.factor_actions[attention_factor_index(factor)] = ActionId::none;
    evaluator.configure_profile(profile, 12U);
    auto sample = inputs(700.0F,
                         factor == FactorId::temperature_high  ? 35.0F
                         : factor == FactorId::temperature_low ? 5.0F
                                                               : 21.0F,
                         factor == FactorId::humidity_high  ? 80.0F
                         : factor == FactorId::humidity_low ? 10.0F
                                                            : 40.0F);
    const auto ignored = evaluator.evaluate(sample, 0U);
    CHECK_EQ(ignored.overall.level, ConditionLevel::good);
    CHECK_EQ(ignored.overall.quality, MetricQuality::valid);
    CHECK_EQ(ignored.dominant_factor, FactorId::none);
    CHECK_EQ(ignored.primary_action, ActionId::none);
    CHECK_EQ(ignored.excluded_factor_mask, 1U << attention_factor_index(factor));
    CHECK(ignored.profile_modified);
    // The canonical observation is neither clamped nor rewritten by evaluator preferences.
    CHECK_EQ(sample.relative_humidity.value.float32_value, factor == FactorId::humidity_high ? 80.0F
                                                           : factor == FactorId::humidity_low
                                                               ? 10.0F
                                                               : 40.0F);

    const auto opposite = inputs(700.0F,
                                 factor == FactorId::temperature_high  ? 5.0F
                                 : factor == FactorId::temperature_low ? 35.0F
                                                                       : 21.0F,
                                 factor == FactorId::humidity_high  ? 10.0F
                                 : factor == FactorId::humidity_low ? 80.0F
                                                                    : 40.0F);
    CHECK_EQ(evaluator.evaluate(opposite, 1U).overall.level, ConditionLevel::very_poor);
    evaluator.configure_profile(kFactoryAttentionProfile, 13U);
    const auto restored = evaluator.evaluate(sample, 2U);
    CHECK_EQ(restored.dominant_factor, factor);
    CHECK_NE(restored.primary_action, ActionId::none);
    CHECK_EQ(restored.excluded_factor_mask, 0U);
    CHECK_FALSE(restored.profile_modified);
  }
}

TEST_CASE("AQI-019 intentional exclusions are not missing inputs and do not manufacture GOOD") {
  AttentionEvaluator evaluator;
  auto profile = kFactoryAttentionProfile;
  for (const FactorId factor :
       {FactorId::humidity_high, FactorId::humidity_low, FactorId::carbon_dioxide}) {
    profile.factor_actions[attention_factor_index(factor)] = ActionId::none;
  }
  evaluator.configure_profile(profile, 1U);
  auto sample = inputs(700.0F);
  sample.carbon_dioxide = unavailable(CapabilityId::carbon_dioxide);
  sample.relative_humidity = unavailable(CapabilityId::relative_humidity);
  const auto partial = evaluator.evaluate(sample, 0U);
  CHECK_EQ(partial.overall.level, ConditionLevel::good);
  CHECK_EQ(partial.overall.quality, MetricQuality::valid);
  CHECK_EQ(partial.comfort.contributor_mask,
           enenra::core::capability_bit(CapabilityId::temperature));
  CHECK_FALSE(partial.co2.has_level);

  profile.factor_actions.fill(ActionId::none);
  evaluator.configure_profile(profile, 2U);
  const auto excluded = evaluator.evaluate(sample, 1U);
  CHECK_FALSE(excluded.overall.has_level);
  CHECK_EQ(excluded.overall.quality, MetricQuality::unavailable);
  CHECK_EQ(excluded.overall.contributor_mask, 0U);
  CHECK_EQ(excluded.excluded_factor_mask, (1U << enenra::core::kAttentionFactorCount) - 1U);

  evaluator.configure_profile(kFactoryAttentionProfile, 3U);
  CHECK_EQ(evaluator.evaluate(sample, 2U).overall.quality, MetricQuality::degraded);
}

TEST_CASE("AQI-019 excluded PM2.5 leaves PM10 assessed without false partial coverage") {
  AttentionEvaluator evaluator({.particulate_enabled = true});
  auto profile = kFactoryAttentionProfile;
  profile.particulate_window_seconds = 60U;
  profile.factor_actions[attention_factor_index(FactorId::pm2_5)] = ActionId::none;
  evaluator.configure_profile(profile, 1U);
  for (std::uint64_t second = 0U; second <= 60U; ++second) {
    auto sample = particulate_inputs(900.0F, 60.0F, second * 1'000U);
    sample.pm2_5 = unavailable(CapabilityId::pm_mass_concentration_2_5);
    const auto result = evaluator.evaluate(sample, second * 1'000U);
    CHECK_EQ(result.dominant_factor, FactorId::pm10);
    CHECK_EQ(result.primary_action, ActionId::reduce_particle_sources);
    CHECK_EQ(result.particulate.level, ConditionLevel::fair);
    CHECK_NE(result.particulate.reason, QualityReason::partial_inputs);
    CHECK_EQ(result.particulate.contributor_mask,
             enenra::core::capability_bit(CapabilityId::pm_mass_concentration_10));
  }
  CHECK_EQ(evaluator.last_snapshot().particulate.quality, MetricQuality::valid);
}

TEST_CASE("AQI-019 excluded VOC Index permits tVOC and respects index-only topology") {
  AttentionEvaluator evaluator(
      {.voc_enabled = true, .nox_enabled = true, .voc_index_enabled = true});
  auto profile = kFactoryAttentionProfile;
  profile.factor_actions[attention_factor_index(FactorId::voc_index)] = ActionId::none;
  profile.factor_actions[attention_factor_index(FactorId::nox_index)] = ActionId::none;
  evaluator.configure_profile(profile, 1U);
  auto sample = inputs(500.0F);
  sample.voc_index = unsigned_value(CapabilityId::voc_index, 500U);
  sample.nox_index = unavailable(CapabilityId::nox_index);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 300U);
  const auto result = evaluator.evaluate(sample, 0U);
  CHECK_EQ(result.dominant_factor, FactorId::tvoc);
  CHECK_EQ(result.overall.level, ConditionLevel::fair);
  CHECK_EQ(result.overall.quality, MetricQuality::valid);
  CHECK_FALSE(result.nox.has_level);
  CHECK_EQ(result.voc.contributor_mask,
           enenra::core::capability_bit(CapabilityId::total_volatile_organic_compounds));
  evaluator.configure_domains(
      {.voc_enabled = true, .voc_index_enabled = true, .tvoc_enabled = false});
  const auto index_only = evaluator.evaluate(sample, 1U);
  CHECK_FALSE(index_only.voc.has_level);
  CHECK_EQ(index_only.overall.level, ConditionLevel::good);
  CHECK_EQ(index_only.overall.quality, MetricQuality::valid);
}

TEST_CASE("PM window counts populated seconds equally and omits gaps") {
  AttentionEvaluator evaluator{{.particulate_enabled = true}};
  auto profile = kFactoryAttentionProfile;
  profile.worsening_dwell_seconds = 0;
  profile.recovery_dwell_seconds = 0;
  evaluator.configure_profile(profile, 1);
  // Two readings in second zero average to 10. The next populated second gives
  // (10 + 22) / 2 = 16, above 15 even though the three individual readings average 14.
  static_cast<void>(evaluator.evaluate(particulate_inputs(8, 20, 0), 0));
  static_cast<void>(evaluator.evaluate(particulate_inputs(12, 20, 500), 500));
  const auto result = evaluator.evaluate(particulate_inputs(22, 20, 3000), 3000);
  CHECK_EQ(result.pm2_5.level, ConditionLevel::fair);
}

TEST_CASE("PM expert windows expire the oldest second and warm at the selected boundary") {
  for (const auto seconds : {60U, 180U, 300U}) {
    CAPTURE(seconds);
    AttentionEvaluator evaluator{{.particulate_enabled = true}};
    AttentionProfile profile = kFactoryAttentionProfile;
    profile.particulate_window_seconds = static_cast<std::uint16_t>(seconds);
    profile.recovery_dwell_seconds = 0;
    CHECK_EQ(validate_attention_profile(profile), AttentionProfileStatus::ok);
    evaluator.configure_profile(profile, 4U);

    AttentionSnapshot snapshot{};
    for (std::uint64_t second = 0U; second < seconds; ++second) {
      const auto now = second * 1000;
      snapshot = evaluator.evaluate(particulate_inputs(second == 0 ? 1000 : 13, 20, now), now);
      if (second + 1 < seconds)
        CHECK_EQ(snapshot.particulate.reason, QualityReason::warming_window);
    }
    CHECK_EQ(snapshot.particulate.quality, MetricQuality::valid);
    CHECK_EQ(snapshot.particulate.reason, QualityReason::none);
    CHECK_EQ(snapshot.pm2_5.level, ConditionLevel::fair);
    const auto now = seconds * 1000;
    CHECK_EQ(evaluator.evaluate(particulate_inputs(13, 20, now), now).pm2_5.level,
             ConditionLevel::good);
  }
}

TEST_CASE("attention evaluator reports partial input quality and actions") {
  AttentionEvaluator evaluator;
  AttentionInputs partial = inputs(1'200.0F, 21.0F, 40.0F);
  partial.relative_humidity = unavailable(CapabilityId::relative_humidity);
  const auto first = evaluator.evaluate(partial, 0);
  CHECK_EQ(first.comfort.quality, MetricQuality::degraded);
  CHECK_EQ(first.comfort.reason, QualityReason::partial_inputs);
  CHECK_EQ(first.overall.quality, MetricQuality::degraded);
  CHECK_EQ(first.dominant_factor, FactorId::carbon_dioxide);
  CHECK_EQ(first.primary_action, ActionId::improve_ventilation_if_outdoor_air_allows);

  AttentionEvaluator humidity_evaluator;
  const auto humid = humidity_evaluator.evaluate(inputs(700.0F, 21.0F, 65.0F), 0);
  CHECK_EQ(humid.overall.level, ConditionLevel::poor);
  CHECK_EQ(humid.dominant_factor, FactorId::humidity_high);
  CHECK_EQ(humid.primary_action, ActionId::reduce_humidity);

  AttentionEvaluator tie_evaluator;
  const auto tie = tie_evaluator.evaluate(inputs(1'200.0F, 28.0F, 40.0F), 0);
  CHECK_EQ(tie.overall.level, ConditionLevel::poor);
  CHECK_EQ(tie.dominant_factor, FactorId::carbon_dioxide);
  CHECK_EQ(tie.primary_action, ActionId::improve_ventilation_if_outdoor_air_allows);

  struct ActionCase {
    float temperature;
    float humidity;
    FactorId factor;
    ActionId action;
  };
  constexpr std::array<ActionCase, 4> action_cases{{
      {10.0F, 40.0F, FactorId::temperature_low, ActionId::warm_room},
      {32.0F, 40.0F, FactorId::temperature_high, ActionId::cool_room},
      {21.0F, 10.0F, FactorId::humidity_low, ActionId::increase_humidity_cautiously},
      {21.0F, 80.0F, FactorId::humidity_high, ActionId::reduce_humidity},
  }};
  for (const ActionCase& action_case : action_cases) {
    AttentionEvaluator action_evaluator;
    const auto snapshot =
        action_evaluator.evaluate(inputs(700.0F, action_case.temperature, action_case.humidity), 0);
    CAPTURE(action_case.temperature);
    CAPTURE(action_case.humidity);
    CHECK_EQ(snapshot.dominant_factor, action_case.factor);
    CHECK_EQ(snapshot.primary_action, action_case.action);
  }

  AttentionEvaluator unavailable_evaluator;
  AttentionInputs none{
      .carbon_dioxide = unavailable(CapabilityId::carbon_dioxide),
      .temperature = unavailable(CapabilityId::temperature),
      .relative_humidity = unavailable(CapabilityId::relative_humidity),
  };
  const auto missing = unavailable_evaluator.evaluate(none, 0);
  CHECK_FALSE(missing.overall.has_level);
  CHECK_EQ(missing.overall.quality, MetricQuality::unavailable);
  CHECK_EQ(missing.primary_action, ActionId::none);
}

TEST_CASE("attention evaluator emits the derived metric contract") {
  AttentionEvaluator evaluator;
  const auto snapshot = evaluator.evaluate(inputs(900.0F), 123);
  CHECK_EQ(snapshot.derived_metrics.size(), 9);
  if (snapshot.derived_metrics.size() != 9) {
    return;
  }
  constexpr std::array<CapabilityId, 9> expected{
      CapabilityId::co2_condition,          CapabilityId::particulate_condition,
      CapabilityId::voc_condition,          CapabilityId::comfort_condition,
      CapabilityId::overall_attention,      CapabilityId::dominant_factor,
      CapabilityId::primary_action,         CapabilityId::nox_condition,
      CapabilityId::formaldehyde_condition,
  };
  for (std::size_t index = 0; index < expected.size(); ++index) {
    const Metric& metric = snapshot.derived_metrics[index];
    CAPTURE(index);
    CHECK_EQ(metric.capability, expected[index]);
    CHECK_EQ(metric.kind, MetricKind::derived);
    CHECK_EQ(metric.timestamp_ms, 123);
    CHECK_EQ(metric.provenance.producer_id, AttentionEvaluator::kProfileId);
    CHECK_EQ(metric.value.type, enenra::core::capability_descriptor(metric.capability).value_type);
  }
}

TEST_CASE("attention evaluator preserves explainable level for stale input") {
  AttentionEvaluator evaluator;
  static_cast<void>(evaluator.evaluate(inputs(1'600.0F), 0));
  AttentionInputs stale = inputs(1'600.0F);
  stale.carbon_dioxide.quality = MetricQuality::stale;
  stale.carbon_dioxide.reason = QualityReason::input_stale;
  const auto result = evaluator.evaluate(stale, 20'000);
  CHECK(result.co2.has_level);
  CHECK_EQ(result.co2.level, ConditionLevel::very_poor);
  CHECK_EQ(result.co2.quality, MetricQuality::stale);
}

TEST_CASE("SGP4X-008 SGP30 alone retains concentration assessment without a missing NOx domain") {
  AttentionEvaluator evaluator({.voc_enabled = true});
  auto sample = inputs(500.0F);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 2500U);
  const auto result = evaluator.evaluate(sample, 0);
  CHECK_EQ(result.dominant_factor, FactorId::tvoc);
  CHECK_EQ(result.voc.level, ConditionLevel::very_poor);
  CHECK_FALSE(result.nox.has_level);
  CHECK_EQ(result.overall.quality, MetricQuality::valid);
}

TEST_CASE("SGP4X-008 current VOC Index wins over tVOC without double counting") {
  AttentionEvaluator evaluator({.voc_enabled = true, .voc_index_enabled = true});
  auto sample = inputs(500.0F);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 2500U);
  sample.voc_index = unsigned_value(CapabilityId::voc_index, 100U, 0, MetricQuality::degraded,
                                    QualityReason::accuracy_not_guaranteed);
  const auto result = evaluator.evaluate(sample, 0);
  CHECK_EQ(result.voc.level, ConditionLevel::good);
  CHECK_EQ(result.voc.factor, FactorId::voc_index);
  CHECK_EQ(result.voc.quality, MetricQuality::degraded);
  CHECK_EQ(result.voc.reason, QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(result.voc.contributor_mask, enenra::core::capability_bit(CapabilityId::voc_index));
  CHECK_EQ(result.overall.level, ConditionLevel::good);
  CHECK_EQ(result.overall.quality, MetricQuality::degraded);
  CHECK_EQ(result.overall.contributor_mask &
               enenra::core::capability_bit(CapabilityId::total_volatile_organic_compounds),
           0U);
  CHECK_EQ(result.primary_action, ActionId::none);
}

TEST_CASE("SGP4X-008 index-only blackout and independent NOx preserve domain quality") {
  AttentionEvaluator evaluator(
      {.voc_enabled = true, .nox_enabled = true, .voc_index_enabled = true});
  auto sample = inputs(500.0F);
  sample.total_volatile_organic_compounds =
      unavailable(CapabilityId::total_volatile_organic_compounds);
  auto result = evaluator.evaluate(sample, 0);
  CHECK_FALSE(result.voc.has_level);
  CHECK_EQ(result.voc.contributor_mask, enenra::core::capability_bit(CapabilityId::voc_index));
  CHECK_EQ(result.overall.level, ConditionLevel::good);
  CHECK_EQ(result.overall.quality, MetricQuality::degraded);
  sample.voc_index = unsigned_value(CapabilityId::voc_index, 100U);
  sample.nox_index = unsigned_value(CapabilityId::nox_index, 200U, 1, MetricQuality::degraded,
                                    QualityReason::accuracy_not_guaranteed);
  result = evaluator.evaluate(sample, 1);
  CHECK_EQ(result.voc.quality, MetricQuality::valid);
  CHECK_EQ(result.nox.level, ConditionLevel::poor);
  CHECK_EQ(result.nox.quality, MetricQuality::degraded);
  CHECK_EQ(result.dominant_factor, FactorId::nox_index);
  CHECK_EQ(result.primary_action,
           ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows);
  sample.nox_index = unavailable(CapabilityId::nox_index);
  result = evaluator.evaluate(sample, 2);
  CHECK_EQ(result.overall.level, ConditionLevel::good);
  CHECK_EQ(result.overall.reason, QualityReason::input_unavailable);
}

TEST_CASE("SGP4X-008 fallback switches units immediately without inheriting hysteresis") {
  AttentionEvaluator evaluator({.voc_enabled = true, .voc_index_enabled = true});
  auto sample = inputs(500.0F);
  sample.voc_index = unsigned_value(CapabilityId::voc_index, 450U);
  sample.total_volatile_organic_compounds =
      unsigned_value(CapabilityId::total_volatile_organic_compounds, 100U);
  CHECK_EQ(evaluator.evaluate(sample, 0).voc.level, ConditionLevel::very_poor);
  sample.voc_index.quality = MetricQuality::stale;
  sample.voc_index.reason = QualityReason::input_stale;
  auto result = evaluator.evaluate(sample, 1);
  CHECK_EQ(result.voc.level, ConditionLevel::good);
  CHECK_EQ(result.voc.factor, FactorId::tvoc);
  sample.voc_index.quality = MetricQuality::valid;
  result = evaluator.evaluate(sample, 2);
  CHECK_EQ(result.voc.level, ConditionLevel::very_poor);
  CHECK_EQ(result.voc.factor, FactorId::voc_index);
}

TEST_CASE("DEC-173 index bands and equal-level preference use the accepted factory profile") {
  for (const bool nox : {false, true}) {
    AttentionEvaluator evaluator({.co2_enabled = false,
                                  .voc_enabled = !nox,
                                  .comfort_enabled = false,
                                  .nox_enabled = nox,
                                  .voc_index_enabled = !nox});
    using IndexSamples = std::array<std::uint32_t, 8>;
    const auto values = nox ? IndexSamples{1, 20, 21, 150, 151, 300, 301, 500}
                            : IndexSamples{1, 150, 151, 250, 251, 400, 401, 500};
    for (std::size_t index = 0; index < values.size(); ++index) {
      evaluator.configure_profile(kFactoryAttentionProfile, 0);
      auto sample = inputs(500.0F);
      sample.voc_index = unsigned_value(CapabilityId::voc_index, values[index]);
      sample.nox_index = unsigned_value(CapabilityId::nox_index, values[index]);
      const auto result = evaluator.evaluate(sample, index);
      CHECK_EQ(result.overall.level, static_cast<ConditionLevel>(index / 2));
    }
  }
  AttentionEvaluator evaluator(
      {.voc_enabled = true, .nox_enabled = true, .voc_index_enabled = true});
  auto sample = inputs(500.0F);
  sample.voc_index = unsigned_value(CapabilityId::voc_index, 200U);
  sample.nox_index = unsigned_value(CapabilityId::nox_index, 100U);
  CHECK_EQ(evaluator.evaluate(sample, 0).dominant_factor, FactorId::nox_index);
  sample.carbon_dioxide = value(CapabilityId::carbon_dioxide, 900.0F);
  evaluator.configure_profile(kFactoryAttentionProfile, 1);
  CHECK_EQ(evaluator.evaluate(sample, 1).dominant_factor, FactorId::carbon_dioxide);
}

TEST_CASE("AQI-013 index assessments share dwell while quality changes remain immediate") {
  for (const bool nox : {false, true}) {
    AttentionEvaluator evaluator({.co2_enabled = false,
                                  .voc_enabled = !nox,
                                  .comfort_enabled = false,
                                  .nox_enabled = nox,
                                  .voc_index_enabled = !nox});
    auto sample = inputs(500.0F);
    Metric& gas = nox ? sample.nox_index : sample.voc_index;
    const auto capability = nox ? CapabilityId::nox_index : CapabilityId::voc_index;
    const auto measure = [&](const std::uint32_t reading, const std::uint64_t now_ms,
                             const MetricQuality quality = MetricQuality::valid) {
      gas =
          unsigned_value(capability, reading, now_ms, quality,
                         quality == MetricQuality::degraded ? QualityReason::accuracy_not_guaranteed
                                                            : QualityReason::none);
      return evaluator.evaluate(sample, now_ms);
    };
    CHECK_EQ(measure(1, 0).overall.level, ConditionLevel::good);
    CHECK_EQ(measure(500, 1).overall.level, ConditionLevel::good);
    const auto learning = measure(500, 5'000, MetricQuality::degraded);
    CHECK_EQ(learning.overall.level, ConditionLevel::good);
    CHECK_EQ(learning.overall.quality, MetricQuality::degraded);
    CHECK_EQ(measure(500, 30'000).overall.level, ConditionLevel::good);
    CHECK_EQ(measure(500, 30'001).overall.level, ConditionLevel::very_poor);
    CHECK_EQ(measure(1, 30'002).overall.level, ConditionLevel::very_poor);
    CHECK_EQ(measure(1, 150'001).overall.level, ConditionLevel::very_poor);
    CHECK_EQ(measure(1, 150'002).overall.level, ConditionLevel::good);
  }
}

TEST_CASE("WEB-012 component results retain distinct bands and existing windows") {
  AttentionEvaluator evaluator{{.particulate_enabled = true}};
  AttentionInputs sample = particulate_inputs(12.0F, 90.0F);
  sample.relative_humidity = value(CapabilityId::relative_humidity, 65.0F, 0U);
  const auto result = evaluator.evaluate(sample, 0U);
  CHECK_EQ(result.pm2_5.level, ConditionLevel::good);
  CHECK_EQ(result.pm10.level, ConditionLevel::poor);
  CHECK_EQ(result.particulate.level, result.pm10.level);
  CHECK_EQ(result.pm2_5.reason, QualityReason::warming_window);
  CHECK_EQ(result.pm10.reason, QualityReason::warming_window);
  CHECK_EQ(result.temperature.level, ConditionLevel::good);
  CHECK_EQ(result.relative_humidity.level, ConditionLevel::poor);
  CHECK_EQ(result.comfort.level, result.relative_humidity.level);

  auto profile = kFactoryAttentionProfile;
  profile.factor_actions[attention_factor_index(FactorId::pm2_5)] = ActionId::none;
  profile.factor_actions[attention_factor_index(FactorId::pm10)] = ActionId::none;
  evaluator.configure_profile(profile, 1U);
  const auto excluded = evaluator.evaluate(sample, 1U);
  CHECK_FALSE(excluded.pm2_5.has_level);
  CHECK_FALSE(excluded.pm10.has_level);
}

}  // namespace
