#pragma once

/// @file
/// @brief Immutable timing and precomputed perceptual curves for RGB status effects.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/core/metric.h"

namespace enenra::presentation::timing {

inline constexpr core::MonotonicTimeMs kFaultPeriodMs = 60'000;
inline constexpr core::MonotonicTimeMs kRecoveryPeriodMs = 30'000;
inline constexpr core::MonotonicTimeMs kConnectionPeriodMs = 60'000;
inline constexpr core::MonotonicTimeMs kAnimationStepMs = 10;
inline constexpr core::MonotonicTimeMs kOverlayFadeMs = 400;
inline constexpr core::MonotonicTimeMs kBrightnessFadeMs = 400;
inline constexpr core::MonotonicTimeMs kRecoveryHoldMs = 400;
inline constexpr core::MonotonicTimeMs kFaultHoldMs = 300;
inline constexpr core::MonotonicTimeMs kBasePauseMs = 400;
// Project-owned offline sample of round(48 * sin(pi * index / 319)^4). Each physical
// channel code is held monotonically until the next code, so the zero boundary cannot dither.
inline constexpr std::array<std::uint8_t, 320> kBreathingBlueIntensity{
    0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,
    0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  1U,  1U,  1U,  1U,
    1U,  1U,  1U,  1U,  1U,  1U,  1U,  2U,  2U,  2U,  2U,  2U,  2U,  3U,  3U,  3U,  3U,  3U,  4U,
    4U,  4U,  4U,  5U,  5U,  5U,  5U,  6U,  6U,  6U,  7U,  7U,  7U,  8U,  8U,  9U,  9U,  9U,  10U,
    10U, 11U, 11U, 12U, 12U, 13U, 13U, 14U, 14U, 15U, 15U, 16U, 16U, 17U, 17U, 18U, 18U, 19U, 20U,
    20U, 21U, 21U, 22U, 23U, 23U, 24U, 24U, 25U, 26U, 26U, 27U, 27U, 28U, 29U, 29U, 30U, 30U, 31U,
    32U, 32U, 33U, 33U, 34U, 35U, 35U, 36U, 36U, 37U, 37U, 38U, 38U, 39U, 39U, 40U, 40U, 41U, 41U,
    42U, 42U, 43U, 43U, 43U, 44U, 44U, 45U, 45U, 45U, 46U, 46U, 46U, 46U, 47U, 47U, 47U, 47U, 47U,
    47U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 48U, 47U, 47U, 47U, 47U,
    47U, 47U, 46U, 46U, 46U, 46U, 45U, 45U, 45U, 44U, 44U, 43U, 43U, 43U, 42U, 42U, 41U, 41U, 40U,
    40U, 39U, 39U, 38U, 38U, 37U, 37U, 36U, 36U, 35U, 35U, 34U, 33U, 33U, 32U, 32U, 31U, 30U, 30U,
    29U, 29U, 28U, 27U, 27U, 26U, 26U, 25U, 24U, 24U, 23U, 23U, 22U, 21U, 21U, 20U, 20U, 19U, 18U,
    18U, 17U, 17U, 16U, 16U, 15U, 15U, 14U, 14U, 13U, 13U, 12U, 12U, 11U, 11U, 10U, 10U, 9U,  9U,
    9U,  8U,  8U,  7U,  7U,  7U,  6U,  6U,  6U,  5U,  5U,  5U,  5U,  4U,  4U,  4U,  4U,  3U,  3U,
    3U,  3U,  3U,  2U,  2U,  2U,  2U,  2U,  2U,  1U,  1U,  1U,  1U,  1U,  1U,  1U,  1U,  1U,  1U,
    1U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,
    0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,  0U,
};
inline constexpr std::size_t kStartupBreathCount = 2U;
inline constexpr core::MonotonicTimeMs kStartupMinimumMs =
    kAnimationStepMs * kBreathingBlueIntensity.size() * kStartupBreathCount;
inline constexpr core::MonotonicTimeMs kFirstBaseFadeMs = 1'200;

}  // namespace enenra::presentation::timing
