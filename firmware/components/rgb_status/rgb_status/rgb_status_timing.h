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
// One fixed 100 Hz cadence indexes every precomputed animation curve.
inline constexpr core::MonotonicTimeMs kAnimationStepMs = 10;
inline constexpr core::MonotonicTimeMs kOverlayFadeMs = 400;
inline constexpr core::MonotonicTimeMs kRecoveryHoldMs = 400;
inline constexpr core::MonotonicTimeMs kFaultHoldMs = 300;
inline constexpr core::MonotonicTimeMs kFaultInterPulseBaseMs = 400;
inline constexpr std::array<std::uint8_t, 41> kOverlayTransitionProgress{
    0U,   0U,   2U,   4U,   7U,   11U,  15U,  21U,  27U,  33U,  40U,  47U,  55U,  63U,
    72U,  81U,  90U,  99U,  108U, 118U, 128U, 137U, 147U, 156U, 165U, 174U, 183U, 192U,
    200U, 208U, 215U, 222U, 228U, 234U, 240U, 244U, 248U, 251U, 253U, 255U, 255U,
};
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
inline constexpr std::array<std::uint8_t, 121> kBaseTransitionProgress{
    0U,   0U,   0U,   0U,   1U,   1U,   2U,   3U,   3U,   4U,   5U,   6U,   7U,   8U,   10U,  11U,
    12U,  14U,  15U,  17U,  19U,  21U,  23U,  25U,  27U,  29U,  31U,  33U,  35U,  37U,  40U,  42U,
    45U,  47U,  50U,  52U,  55U,  58U,  61U,  63U,  66U,  69U,  72U,  75U,  78U,  81U,  84U,  87U,
    90U,  93U,  96U,  99U,  102U, 105U, 108U, 112U, 115U, 118U, 121U, 124U, 128U, 131U, 134U, 137U,
    140U, 143U, 147U, 150U, 153U, 156U, 159U, 162U, 165U, 168U, 171U, 174U, 177U, 180U, 183U, 186U,
    189U, 192U, 194U, 197U, 200U, 203U, 205U, 208U, 210U, 213U, 215U, 218U, 220U, 222U, 224U, 226U,
    228U, 230U, 232U, 234U, 236U, 238U, 240U, 241U, 243U, 244U, 245U, 247U, 248U, 249U, 250U, 251U,
    252U, 252U, 253U, 254U, 254U, 255U, 255U, 255U, 255U,
};
inline constexpr core::MonotonicTimeMs kBaseTransitionDurationMs =
    kAnimationStepMs * (kBaseTransitionProgress.size() - 1U);

}  // namespace enenra::presentation::timing
