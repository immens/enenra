#pragma once

/// @file
/// @brief Fixed-size Room-condition evaluator profile and configuration codec.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/configuration.h"
#include "enenra/core/metric.h"

namespace enenra::core {

inline constexpr std::uint8_t kAttentionFactoryProfileVersion = 3U;
inline constexpr std::size_t kAttentionFactorCount = 11U;
inline constexpr std::size_t kEncodedAttentionProfileSize = 197U;
inline constexpr std::uint16_t kMaximumAttentionDwellSeconds = 3'600U;

struct IncreasingAttentionBands {
  float good_upper{};
  float fair_upper{};
  float poor_upper{};
  friend constexpr bool operator==(const IncreasingAttentionBands&,
                                   const IncreasingAttentionBands&) = default;
};

struct UnsignedIncreasingAttentionBands {
  std::uint32_t good_upper{};
  std::uint32_t fair_upper{};
  std::uint32_t poor_upper{};
  friend constexpr bool operator==(const UnsignedIncreasingAttentionBands&,
                                   const UnsignedIncreasingAttentionBands&) = default;
};

/// Six strictly increasing boundaries from the low very-poor edge through the high poor edge.
struct BidirectionalAttentionBands {
  float low_very_poor_upper{};
  float low_poor_upper{};
  float low_fair_upper{};
  float good_upper{};
  float high_fair_upper{};
  float high_poor_upper{};
  friend constexpr bool operator==(const BidirectionalAttentionBands&,
                                   const BidirectionalAttentionBands&) = default;
};

struct AttentionRecoveryMargins {
  float carbon_dioxide{};
  float pm2_5{};
  float pm10{};
  float formaldehyde{};
  float tvoc{};
  float temperature{};
  float relative_humidity{};
  float voc_index{};
  float nox_index{};
  friend constexpr bool operator==(const AttentionRecoveryMargins&,
                                   const AttentionRecoveryMargins&) = default;
};

/// Complete persisted expert profile. Runtime domain availability is intentionally not stored here.
struct AttentionProfile {
  IncreasingAttentionBands carbon_dioxide{};
  UnsignedIncreasingAttentionBands tvoc{};
  UnsignedIncreasingAttentionBands voc_index{};
  UnsignedIncreasingAttentionBands nox_index{};
  IncreasingAttentionBands pm2_5{};
  IncreasingAttentionBands pm10{};
  IncreasingAttentionBands formaldehyde{};
  BidirectionalAttentionBands temperature{};
  BidirectionalAttentionBands relative_humidity{};
  AttentionRecoveryMargins recovery_margin{};
  std::uint16_t particulate_window_seconds{};
  std::uint16_t worsening_dwell_seconds{};
  std::uint16_t recovery_dwell_seconds{};
  std::array<FactorId, kAttentionFactorCount> factor_order{};
  /// Fixed canonical factor order: none excludes assessment; otherwise the factory action enables
  /// it.
  std::array<ActionId, kAttentionFactorCount> factor_actions{};
  friend constexpr bool operator==(const AttentionProfile&, const AttentionProfile&) = default;
};

inline constexpr AttentionProfile kFactoryAttentionProfile{
    .carbon_dioxide = {.good_upper = 800.0F, .fair_upper = 1'000.0F, .poor_upper = 1'500.0F},
    .tvoc = {.good_upper = 200U, .fair_upper = 600U, .poor_upper = 2'000U},
    .voc_index = {.good_upper = 150U, .fair_upper = 250U, .poor_upper = 400U},
    .nox_index = {.good_upper = 20U, .fair_upper = 150U, .poor_upper = 300U},
    .pm2_5 = {.good_upper = 15.0F, .fair_upper = 37.5F, .poor_upper = 50.0F},
    .pm10 = {.good_upper = 45.0F, .fair_upper = 75.0F, .poor_upper = 100.0F},
    .formaldehyde = {.good_upper = 40.0F, .fair_upper = 80.0F, .poor_upper = 100.0F},
    .temperature = {.low_very_poor_upper = 12.0F,
                    .low_poor_upper = 16.0F,
                    .low_fair_upper = 18.0F,
                    .good_upper = 24.0F,
                    .high_fair_upper = 27.0F,
                    .high_poor_upper = 30.0F},
    .relative_humidity = {.low_very_poor_upper = 20.0F,
                          .low_poor_upper = 25.0F,
                          .low_fair_upper = 30.0F,
                          .good_upper = 50.0F,
                          .high_fair_upper = 60.0F,
                          .high_poor_upper = 70.0F},
    .recovery_margin = {.carbon_dioxide = 50.0F,
                        .pm2_5 = 2.0F,
                        .pm10 = 5.0F,
                        .formaldehyde = 10.0F,
                        .tvoc = 50.0F,
                        .temperature = 0.5F,
                        .relative_humidity = 3.0F,
                        .voc_index = 0.0F,
                        .nox_index = 0.0F},
    .particulate_window_seconds = 300U,
    .worsening_dwell_seconds = 30U,
    .recovery_dwell_seconds = 120U,
    .factor_order = {FactorId::pm2_5, FactorId::pm10, FactorId::formaldehyde,
                     FactorId::carbon_dioxide, FactorId::nox_index, FactorId::voc_index,
                     FactorId::tvoc, FactorId::humidity_high, FactorId::humidity_low,
                     FactorId::temperature_high, FactorId::temperature_low},
    .factor_actions = {ActionId::reduce_particle_sources, ActionId::reduce_particle_sources,
                       ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows,
                       ActionId::improve_ventilation_if_outdoor_air_allows,
                       ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows,
                       ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows,
                       ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows,
                       ActionId::reduce_humidity, ActionId::increase_humidity_cautiously,
                       ActionId::cool_room, ActionId::warm_room},
};

enum class AttentionProfileStatus : std::uint8_t {
  ok,
  invalid_size,
  unsupported_version,
  invalid_thresholds,
  invalid_window,
  invalid_dwell,
  invalid_recovery_margin,
  invalid_factor_order,
  invalid_action_mapping,
};

[[nodiscard]] AttentionProfileStatus validate_attention_profile(
    const AttentionProfile& profile) noexcept;
[[nodiscard]] AttentionProfileStatus encode_attention_profile(
    const AttentionProfile& profile,
    std::span<std::uint8_t, kEncodedAttentionProfileSize> output) noexcept;
[[nodiscard]] AttentionProfileStatus decode_attention_profile(std::span<const std::uint8_t> encoded,
                                                              AttentionProfile& output) noexcept;
[[nodiscard]] bool attention_profile_is_factory(const AttentionProfile& profile) noexcept;
[[nodiscard]] ActionId factory_action_for_factor(FactorId factor) noexcept;
[[nodiscard]] std::size_t attention_factor_index(FactorId factor) noexcept;

[[nodiscard]] ConfigurationRegistryStatus register_attention_configuration(
    ConfigurationRegistry& registry) noexcept;
[[nodiscard]] bool read_attention_profile(const ConfigurationSnapshot& snapshot,
                                          AttentionProfile& output) noexcept;

[[nodiscard]] const char* to_string(AttentionProfileStatus status) noexcept;

}  // namespace enenra::core
