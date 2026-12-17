#include "enenra/presentation/rgb_status.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>

#include "enenra/presentation/brightness.h"

namespace {

using enenra::core::ConditionLevel;
using enenra::core::DriverState;
using enenra::core::StationDeviceSnapshot;
using enenra::core::StationSnapshot;
using enenra::presentation::BrightnessLevel;
using enenra::presentation::RgbChannels;
using enenra::presentation::RgbStatusColor;
using enenra::presentation::RgbStatusProjector;
using enenra::presentation::RgbSystemFaults;

[[nodiscard]] StationSnapshot snapshot(const ConditionLevel level,
                                       const DriverState state = DriverState::operational) {
  StationSnapshot result{};
  result.attention.overall.has_level = true;
  result.attention.overall.level = level;
  StationDeviceSnapshot device{};
  device.identity.instance_id = 1U;
  device.health.state = state;
  CHECK(result.devices.push_back(device));
  return result;
}

}  // namespace

TEST_CASE("RGB projection breathes dim blue without a complete station generation") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 1'000U);

  CHECK_EQ(projector.frame(1'000U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(1'330U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(1'340U).sample(), RgbChannels{.blue = 1U});
  CHECK_EQ(projector.frame(2'600U).sample(), RgbChannels{.blue = 48U});
  CHECK_EQ(projector.frame(4'190U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(4'200U).sample(), RgbChannels{});

  std::uint8_t maximum = 0U;
  std::uint8_t previous = 0U;
  bool lit = false;
  bool returned_to_zero = false;
  for (std::uint64_t step = 1U; step < 320U; ++step) {
    const auto frame = projector.frame(1'000U + step * 10U);
    CHECK_EQ(frame.color, RgbStatusColor::startup_blue);
    CHECK_FALSE(frame.fractional());
    CHECK_GT(frame.next_transition_ms, 1'000U + step * 10U);
    CHECK_LE(frame.next_transition_ms, 1'000U + (step + 1U) * 10U);
    const std::uint8_t difference = frame.sample().blue > previous ? frame.sample().blue - previous
                                                                   : previous - frame.sample().blue;
    CHECK_LE(difference, 1U);
    if (step < 160U) {
      CHECK_GE(frame.sample().blue, previous);
    } else {
      CHECK_LE(frame.sample().blue, previous);
    }
    if (frame.sample().blue != 0U) {
      CHECK_FALSE(returned_to_zero);
      lit = true;
    } else if (lit) {
      returned_to_zero = true;
    }
    maximum = std::max(maximum, frame.sample().blue);
    previous = frame.sample().blue;
  }
  CHECK_EQ(maximum, 48U);
  CHECK(returned_to_zero);
}

TEST_CASE(
    "RGB projection keeps two full visible startup breaths before the first base transition") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 1'000U);
  const StationSnapshot model = snapshot(ConditionLevel::fair);
  projector.update(&model, {}, 1'900U);

  CHECK_EQ(projector.frame(4'199U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(4'199U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(4'200U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(5'800U).sample(), RgbChannels{.blue = 48U});
  CHECK_EQ(projector.frame(7'399U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(7'400U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(8'000U).color, RgbStatusColor::fair_amber);
  CHECK_NE(projector.frame(8'000U).sample(), RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(8'600U).sample(), RgbChannels{.red = 14U, .green = 10U});
}

TEST_CASE("RGB projection maps each environmental attention level to a transitioned steady base") {
  struct Case {
    ConditionLevel level;
    RgbStatusColor color;
  };
  constexpr Case cases[] = {
      {ConditionLevel::good, RgbStatusColor::good_green},
      {ConditionLevel::fair, RgbStatusColor::fair_amber},
      {ConditionLevel::poor, RgbStatusColor::poor_orange},
      {ConditionLevel::very_poor, RgbStatusColor::very_poor_red},
  };

  for (const Case& test_case : cases) {
    RgbStatusProjector projector;
    projector.update(nullptr, {}, 0U);
    const StationSnapshot model = snapshot(test_case.level);
    projector.update(&model, {}, 7'000U);
    CHECK_EQ(projector.frame(8'200U).color, test_case.color);
    CHECK_NE(projector.frame(8'200U).sample(), RgbChannels{});
    projector.set_brightness_level({.position = BrightnessLevel::night}, 8'200U);
    CHECK_EQ(projector.frame(8'600U).color, test_case.color);
    CHECK_NE(projector.frame(8'600U).sample(), RgbChannels{});
  }
}

TEST_CASE("RGB environmental transition is eased and same-state publication does not restart it") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).sample(), RgbChannels{.green = 14U});

  model.attention.overall.level = ConditionLevel::very_poor;
  projector.update(&model, {}, 9'000U);
  const RgbChannels midway = projector.frame(9'600U).sample();
  CHECK_GT(midway.red, 0U);
  CHECK_GT(midway.green, 0U);
  projector.update(&model, {}, 9'700U);
  CHECK_EQ(projector.frame(10'200U).sample(), RgbChannels{.red = 20U});
}

TEST_CASE("Four RGB samples reproduce every quarter level and leave the nearest code latched") {
  for (unsigned code = 0; code <= 192U; ++code) {
    const auto value = static_cast<std::uint8_t>(code);
    const enenra::presentation::RgbStatusFrame frame{.quarters = {value, value, value}};
    CHECK_EQ(frame.fractional(), code % 4U != 0U);
    unsigned total = 0;
    for (unsigned phase = 0; phase < 4U; ++phase) {
      const auto sample = frame.sample(phase);
      CHECK_EQ(sample.red, sample.green);
      CHECK_EQ(sample.green, sample.blue);
      CHECK_GE(sample.red, code / 4U);
      CHECK_LE(sample.red, (code + 3U) / 4U);
      total += sample.red;
    }
    CHECK_EQ(total, code);
    CHECK_EQ(frame.sample().red, (code + 2U) / 4U);
  }
}

TEST_CASE("Every room fade advances monotonically through fractional colors at a bounded pace") {
  constexpr ConditionLevel levels[]{ConditionLevel::good, ConditionLevel::fair,
                                    ConditionLevel::poor, ConditionLevel::very_poor};
  constexpr auto idle = std::numeric_limits<std::uint64_t>::max();
  for (const auto brightness : {BrightnessLevel::night, BrightnessLevel::low,
                                BrightnessLevel::medium, BrightnessLevel::high}) {
    for (const auto from : levels) {
      for (const auto to : levels) {
        if (from == to) {
          continue;
        }
        RgbStatusProjector projector;
        projector.set_brightness_level({.position = brightness}, 0U);
        auto model = snapshot(from);
        projector.update(&model, {}, 0U);
        const auto start = projector.frame(8'000U).quarters;
        model.attention.overall.level = to;
        projector.update(&model, {}, 8'000U);
        const auto end = projector.frame(9'200U).quarters;
        const auto distance = [](RgbChannels a, RgbChannels b) {
          return std::abs(a.red - b.red) + std::abs(a.green - b.green) + std::abs(a.blue - b.blue);
        };
        const auto steps = distance(start, end);
        const auto duration = static_cast<std::uint64_t>(500 + steps * 5);
        CHECK_LE(duration, 1'200U);
        auto previous = start;
        bool fractional = false;
        for (std::uint64_t t = 0; t <= duration; t += 10U) {
          const auto frame = projector.frame(8'000U + t);
          CHECK_EQ(frame.next_transition_ms, t == duration ? idle : 8'010U + t);
          for (unsigned phase = 0; phase < 4U; ++phase) {
            CHECK_NE(frame.sample(phase), RgbChannels{});
          }
          const auto change = distance(previous, frame.quarters);
          CHECK_LE(change, 2);
          CHECK_EQ(distance(frame.quarters, end), distance(previous, end) - change);
          fractional = fractional || frame.fractional();
          previous = frame.quarters;
        }
        CHECK(fractional);
        CHECK_EQ(previous, end);
        CHECK_FALSE(projector.frame(8'000U + duration).fractional());
      }
    }
  }
}

TEST_CASE("RGB retargets from the current frame and skips missed deadlines without replay") {
  RgbStatusProjector projector;
  auto model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 0U);
  model.attention.overall.level = ConditionLevel::very_poor;
  projector.update(&model, {}, 8'000U);
  const auto visible = projector.frame(8'517U).quarters;
  model.attention.overall.level = ConditionLevel::fair;
  projector.update(&model, {}, 8'517U);
  CHECK_EQ(projector.frame(8'517U).quarters, visible);
  CHECK_EQ(projector.frame(8'524U).next_transition_ms, 8'527U);
  CHECK_EQ(projector.frame(9'717U).sample(), RgbChannels{.red = 14U, .green = 10U});
}

TEST_CASE("RGB separates signals by three times the room-color pause inside a fault pair") {
  RgbStatusProjector projector;
  auto model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 0U);
  model.devices[0].health.state = DriverState::degraded;
  projector.update(&model, {}, 8'000U);
  projector.update(&model, {.storage = true}, 8'200U);
  CHECK_EQ(projector.frame(8'400U).sample(), RgbChannels{.green = 12U, .blue = 12U});
  CHECK_EQ(projector.frame(9'199U).next_transition_ms, 9'200U);
  CHECK_EQ(projector.frame(9'200U).next_transition_ms, 10'400U);
  CHECK_EQ(projector.frame(10'399U).color, RgbStatusColor::good_green);
  CHECK_EQ(projector.frame(10'400U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(10'800U).sample(), RgbChannels{.red = 18U, .blue = 18U});

  // Recovery returns between the two pulses. The pair finishes before recovery starts.
  projector.update(&model, {}, 11'600U);
  CHECK_EQ(projector.frame(11'600U).next_transition_ms, 11'900U);
  CHECK_EQ(projector.frame(12'300U).sample(), RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(12'999U).next_transition_ms, 13'000U);
  CHECK_EQ(projector.frame(13'000U).next_transition_ms, 14'200U);
  CHECK_EQ(projector.frame(14'199U).color, RgbStatusColor::good_green);
  CHECK_EQ(projector.frame(14'200U).color, RgbStatusColor::recovery_cyan);
  CHECK_EQ(projector.frame(14'600U).sample(), RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("The final pause follows live room changes and drops a signal that clears during it") {
  RgbStatusProjector projector;
  auto model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 0U);
  projector.update(&model, {.storage = true}, 8'000U);
  model.devices[0].health.state = DriverState::degraded;
  projector.update(&model, {}, 10'700U);
  CHECK_EQ(projector.frame(10'700U).next_transition_ms, 11'800U);
  model.attention.overall.level = ConditionLevel::poor;
  projector.update(&model, {}, 10'800U);
  CHECK_EQ(projector.frame(10'800U).next_transition_ms, 10'810U);
  CHECK_GT(projector.frame(11'100U).quarters.red, 0U);
  model.devices[0].health.state = DriverState::operational;
  projector.update(&model, {}, 11'799U);
  CHECK_EQ(projector.frame(11'800U).color, RgbStatusColor::poor_orange);
  CHECK_EQ(projector.frame(11'860U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(11'860U).next_transition_ms, std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("RGB drops superseded signals and preserves the repeat clock even in a later cycle") {
  RgbStatusProjector projector;
  auto model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 0U);
  projector.update(&model, {.inventory = true}, 8'000U);
  model.devices[0].health.state = DriverState::degraded;
  projector.update(&model, {}, 69'800U);
  projector.update(&model, {.inventory = true}, 70'100U);
  CHECK_EQ(projector.frame(70'600U).next_transition_ms, 128'000U);
  CHECK_EQ(projector.frame(128'400U).sample(), RgbChannels{.red = 18U, .blue = 18U});

  // A change during the long quiet interval starts immediately.
  projector.update(&model, {}, 132'000U);
  CHECK_EQ(projector.frame(132'400U).sample(), RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("A late first model lets an active no-model fault finish before the first base") {
  RgbStatusProjector projector;
  projector.update(nullptr, {.storage = true}, 0U);
  const auto model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 7'600U);
  CHECK_EQ(projector.frame(8'300U).sample(), RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(10'199U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(10'200U).color, RgbStatusColor::good_green);
  CHECK_EQ(projector.frame(11'400U).sample(), RgbChannels{.green = 14U});
}

TEST_CASE("Connection reminders wait for the first room color and fade through physical zero") {
  RgbStatusProjector rgb;
  const auto good = snapshot(ConditionLevel::good);
  constexpr RgbSystemFaults offline{.connection = true};
  rgb.update(nullptr, offline, 0U);
  rgb.update(&good, offline, 150'000U);
  CHECK_FALSE(rgb.room_ready(151'199U));
  CHECK(rgb.room_ready(151'200U));
  rgb.update(nullptr, {}, 152'000U);
  const auto base = rgb.frame(399'999U);
  CHECK_EQ(base.sample(), RgbChannels{.green = 14U});
  rgb.update(nullptr, offline, 400'000U);
  CHECK_LT(rgb.frame(400'300U).quarters.green, base.quarters.green);
  CHECK_GT(rgb.frame(400'300U).quarters.green, 0U);
  CHECK_EQ(rgb.frame(400'600U).quarters, RgbChannels{});
  CHECK_EQ(rgb.frame(400'600U).next_transition_ms, 401'000U);
  CHECK_EQ(rgb.frame(400'999U).quarters, RgbChannels{});
  CHECK_GT(rgb.frame(401'400U).quarters.green, 0U);
  CHECK_EQ(rgb.frame(401'800U).quarters, base.quarters);
  CHECK_EQ(rgb.frame(401'800U).next_transition_ms, 460'000U);
  CHECK_EQ(rgb.frame(460'700U).quarters, RgbChannels{});
  const auto red = snapshot(ConditionLevel::very_poor);
  rgb.update(&red, {}, 460'800U);
  CHECK_EQ(rgb.frame(460'900U).quarters, RgbChannels{});
  CHECK_EQ(rgb.frame(462'000U).sample(), RgbChannels{.red = 20U});
  CHECK_EQ(rgb.frame(520'700U).sample(), RgbChannels{.red = 20U});
}

TEST_CASE(
    "A connection reminder yields to maintenance after the full return and never repeats early") {
  RgbStatusProjector rgb;
  const auto good = snapshot(ConditionLevel::good);
  const auto recovery = snapshot(ConditionLevel::good, DriverState::degraded);
  constexpr RgbSystemFaults offline{.connection = true};
  rgb.update(&good, {}, 0U);
  rgb.update(nullptr, offline, 130'000U);
  rgb.update(&recovery, offline, 130'300U);
  CHECK_EQ(rgb.frame(130'700U).quarters, RgbChannels{});
  CHECK_EQ(rgb.frame(132'999U).color, RgbStatusColor::good_green);
  CHECK_EQ(rgb.frame(133'400U).color, RgbStatusColor::recovery_cyan);
  rgb.update(&good, offline, 136'000U);
  CHECK_EQ(rgb.frame(136'700U).sample(), RgbChannels{.green = 14U});
  CHECK_EQ(rgb.frame(136'700U).next_transition_ms, 190'000U);
  rgb.update(nullptr, {.storage = true, .connection = true}, 190'000U);
  CHECK_EQ(rgb.frame(190'700U).color, RgbStatusColor::fault_magenta);
  rgb.update(nullptr, offline, 190'800U);
  CHECK_EQ(rgb.frame(192'000U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(rgb.frame(194'500U).quarters, RgbChannels{});
}

TEST_CASE("A connection restored during a fault pair cancels the waiting reminder") {
  RgbStatusProjector rgb;
  const auto good = snapshot(ConditionLevel::good);
  rgb.update(&good, {}, 0U);
  rgb.update(nullptr, {.inventory = true, .connection = true}, 129'500U);
  rgb.update(nullptr, {.connection = true}, 130'000U);
  rgb.update(nullptr, {}, 131'000U);
  CHECK_EQ(rgb.frame(131'400U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(rgb.frame(134'000U).sample(), RgbChannels{.green = 14U});
  CHECK_EQ(rgb.frame(134'000U).next_transition_ms, std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("A new connection problem after a brief recovery shares the minute limit") {
  RgbStatusProjector rgb;
  const auto good = snapshot(ConditionLevel::good);
  rgb.update(&good, {}, 0U);
  rgb.update(nullptr, {.connection = true}, 10'000U);
  rgb.update(nullptr, {}, 10'100U);
  rgb.update(nullptr, {.connection = true}, 10'200U);
  CHECK_EQ(rgb.frame(10'800U).quarters, RgbChannels{});
  rgb.update(nullptr, {.connection = true}, 13'000U);
  CHECK_EQ(rgb.frame(13'800U).sample(), RgbChannels{.green = 14U});
  CHECK_EQ(rgb.frame(13'800U).next_transition_ms, 70'000U);
  rgb.update(nullptr, {.connection = true}, 70'000U);
  CHECK_EQ(rgb.frame(70'800U).quarters, RgbChannels{});
}

TEST_CASE("Minimum brightness preserves a fault signal") {
  RgbStatusProjector projector;
  const auto model = snapshot(ConditionLevel::good, DriverState::failed);
  projector.update(&model, {}, 0U);
  const auto visible = projector.frame(8'000U).quarters;
  projector.set_brightness_level({.position = BrightnessLevel::night}, 8'000U);
  CHECK_EQ(projector.frame(8'000U).quarters, visible);
  CHECK_EQ(projector.frame(9'500U).sample(), RgbChannels{.red = 4U, .blue = 4U});
}

TEST_CASE("RGB brightness levels select direct calibrated output before interpolation") {
  const StationSnapshot model = snapshot(ConditionLevel::very_poor);

  RgbStatusProjector bright;
  bright.update(nullptr, {}, 0U);
  bright.update(&model, {}, 7'000U);
  CHECK_EQ(bright.frame(8'200U).sample(), RgbChannels{.red = 20U});

  RgbStatusProjector normal;
  normal.set_brightness_level({.position = BrightnessLevel::medium}, 0U);
  normal.update(nullptr, {}, 0U);
  normal.update(&model, {}, 7'000U);
  CHECK_EQ(normal.frame(8'200U).sample(), RgbChannels{.red = 11U});

  RgbStatusProjector dim;
  dim.set_brightness_level({.position = BrightnessLevel::night}, 0U);
  dim.update(nullptr, {}, 0U);
  dim.update(&model, {}, 7'000U);
  CHECK_EQ(dim.frame(8'200U).sample(), RgbChannels{.red = 4U});
  dim.set_brightness_level({.position = BrightnessLevel::low}, 8'200U);
  CHECK_EQ(dim.frame(8'600U).sample(), RgbChannels{.red = 8U});
}

TEST_CASE("A live brightness change preserves the startup and double-pulse clocks") {
  RgbStatusProjector projector;
  const auto model = snapshot(ConditionLevel::good, DriverState::failed);
  projector.update(&model, {}, 0U);
  projector.set_brightness_level({.position = BrightnessLevel::medium}, 1'600U);
  CHECK_EQ(projector.frame(1'600U).sample(), RgbChannels{.blue = 48U});
  CHECK_EQ(projector.frame(4'800U).sample(), RgbChannels{.blue = 24U});
  CHECK_EQ(projector.frame(7'600U).sample(), RgbChannels{.green = 8U});
  projector.set_brightness_level({.position = BrightnessLevel::night}, 8'000U);
  CHECK_EQ(projector.frame(8'000U).sample(), RgbChannels{.red = 10U, .blue = 10U});
  CHECK_EQ(projector.frame(8'700U).sample(), RgbChannels{.green = 3U});
  CHECK_EQ(projector.frame(9'500U).sample(), RgbChannels{.red = 4U, .blue = 4U});
  CHECK_EQ(projector.frame(10'200U).next_transition_ms, 67'600U);
}

TEST_CASE("Automatic brightness settles on interpolated whole codes without steady dithering") {
  RgbStatusProjector projector;
  const auto model = snapshot(ConditionLevel::good, DriverState::operational);
  projector.update(&model, {}, 0U);
  projector.set_brightness_level({.position = enenra::presentation::BrightnessPosition(2500U)},
                                 9000U);
  CHECK_EQ(projector.frame(9500U).sample(), RgbChannels{.green = 11U});
  CHECK_FALSE(projector.frame(9500U).fractional());
}

TEST_CASE("Long ambient fades stay monotone and settle without restarting on repeated targets") {
  RgbStatusProjector rgb;
  const auto model = snapshot(ConditionLevel::good);
  rgb.update(&model, {}, 0U);
  rgb.set_brightness_level({.position = BrightnessLevel::night, .fade_ms = 4000U}, 8000U);
  auto previous = rgb.frame(8000U).quarters.green;
  CHECK(previous == 56U);
  for (unsigned t = 8010U; t <= 12000U; t += 10U) {
    const auto green = rgb.frame(t).quarters.green;
    CHECK(green <= previous);
    CHECK(previous - green <= 1);
    previous = green;
    if (t == 10000U) {
      CHECK(green == 34U);
      rgb.set_brightness_level({.position = BrightnessLevel::night}, t);
    }
  }
  CHECK(previous == 12U);
  rgb.set_brightness_level({.position = BrightnessLevel::high, .fade_ms = 2000U}, 12000U);
  CHECK(rgb.frame(13000U).quarters.green == 34U);
  CHECK(rgb.frame(14000U).quarters.green == 56U);
}

TEST_CASE("Ambient updates with identical endpoint codes preserve the entire room fade") {
  using namespace enenra::presentation;
  BrightnessPolicy policy;
  const BrightnessSettings settings{.mode = BrightnessMode::automatic};
  enenra::core::AmbientLightSnapshot light{.state = enenra::core::AmbientLightState::operational,
                                           .has_sample = true,
                                           .illuminance_lux = 195.0F,
                                           .sampled_ms = 7'000U};
  const auto initial = policy.target(settings, light, 7'000U, std::nullopt);
  light.illuminance_lux = 200.0F;
  light.sampled_ms = 8'000U;
  CHECK(policy.target(settings, light, 8'000U, std::nullopt).position == initial.position);
  light.sampled_ms = 10'000U;
  const auto next = policy.target(settings, light, 10'000U, std::nullopt);
  CHECK(initial.position != next.position);
  RgbStatusProjector rgb;
  rgb.set_brightness_level(initial, 0U);
  auto model = snapshot(ConditionLevel::good);
  rgb.update(&model, {}, 0U);
  auto steady = rgb;
  steady.set_brightness_level(next, 10'000U);
  CHECK(steady.frame(10'000U).next_transition_ms == std::numeric_limits<std::uint64_t>::max());
  model.attention.overall.level = ConditionLevel::very_poor;
  rgb.update(&model, {}, 9'900U);
  const auto reference = rgb;
  rgb.set_brightness_level(next, 10'000U);
  for (auto t = 10'000U; t <= 10'800U; t += 10U) {
    CHECK(rgb.frame(t).quarters == reference.frame(t).quarters);
    CHECK(rgb.frame(t).next_transition_ms == reference.frame(t).next_transition_ms);
  }
}

TEST_CASE("Brightness follows both ends of a live transition and preserves interrupted fades") {
  RgbStatusProjector rgb;
  auto model = snapshot(ConditionLevel::good);
  rgb.update(&model, {}, 0U);
  model.attention.overall.level = ConditionLevel::very_poor;
  rgb.update(&model, {}, 8'000U);
  const auto initial = rgb.frame(8'100U).quarters;
  rgb.set_brightness_level({.position = BrightnessLevel::night}, 8'100U);
  CHECK(rgb.frame(8'100U).quarters == initial);
  const auto midway = rgb.frame(8'500U).quarters;
  CHECK(midway.red > 0);
  CHECK(midway.green > 0);
  CHECK(midway.red <= 16);
  CHECK(midway.green <= 12);
  model.attention.overall.level = ConditionLevel::fair;
  rgb.update(&model, {}, 8'500U);
  CHECK(rgb.frame(8'500U).quarters == midway);
  CHECK(rgb.frame(9'700U).sample() == RgbChannels{.red = 3U, .green = 2U});
}

TEST_CASE("Live dimming uses quarter codes, retargets continuously and settles without dithering") {
  RgbStatusProjector rgb;
  const auto model = snapshot(ConditionLevel::good);
  rgb.update(&model, {}, 0U);
  rgb.set_brightness_level({.position = BrightnessLevel::night}, 8'000U);
  auto previous = rgb.frame(8'000U).quarters.green;
  bool fractional = false;
  for (auto t = 8'010U; t <= 8'200U; t += 10U) {
    const auto frame = rgb.frame(t);
    CHECK(frame.quarters.green <= previous);
    CHECK(frame.quarters.green > 0U);
    fractional = fractional || frame.fractional();
    previous = frame.quarters.green;
  }
  CHECK(fractional);
  rgb.set_brightness_level({.position = BrightnessLevel::high}, 8'200U);
  CHECK(rgb.frame(8'200U).quarters.green == previous);
  rgb.set_brightness_level({.position = BrightnessLevel::high}, 8'300U);
  const auto steady = rgb.frame(8'600U);
  CHECK(steady.sample() == RgbChannels{.green = 14U});
  CHECK_FALSE(steady.fractional());
  CHECK(steady.next_transition_ms == std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("Brightness cannot fill a dark interval or shorten the gap in a fault pair") {
  RgbStatusProjector rgb;
  const auto model = snapshot(ConditionLevel::good);
  rgb.update(&model, {}, 0U);
  for (const auto change : {300U, 400U, 500U, 700U}) {
    auto link = rgb;
    link.update(nullptr, {.connection = true}, 9'000U);
    for (auto t = 0U; t < 1'000U; t += 10U) {
      if (t == change) {
        link.set_brightness_level({.position = BrightnessLevel::night}, 9'000U + t);
      }
      if (t >= 600U) {
        CHECK(link.frame(9'000U + t).quarters == RgbChannels{});
        CHECK(link.frame(9'000U + t).next_transition_ms == 10'000U);
      }
    }
  }
  rgb.update(nullptr, {.storage = true}, 9'000U);
  rgb.set_brightness_level({.position = BrightnessLevel::medium}, 9'300U);
  CHECK(rgb.frame(9'400U).quarters.green == 0U);
  rgb.set_brightness_level({.position = BrightnessLevel::night}, 10'000U);
  for (auto t = 10'100U; t < 10'500U; t += 10U) {
    const auto room = rgb.frame(t).quarters;
    CHECK(room.red == 0U);
    CHECK(room.blue == 0U);
    CHECK(room.green > 0U);
  }
  CHECK(rgb.frame(10'900U).sample() == RgbChannels{.red = 4U, .blue = 4U});
}

TEST_CASE("A live startup adjustment keeps the complete zero tail and uses whole codes") {
  RgbStatusProjector rgb;
  rgb.update(nullptr, {}, 0U);
  const auto reference = rgb;
  rgb.set_brightness_level({.position = BrightnessLevel::night}, 2'700U);
  for (auto t = 2'700U; t <= 3'200U; t += 10U) {
    CHECK_FALSE(rgb.frame(t).fractional());
    if (reference.frame(t).quarters == RgbChannels{}) {
      CHECK(rgb.frame(t).quarters == RgbChannels{});
    }
  }
}

TEST_CASE("RGB recovery pulse returns to the environmental base without restart on publication") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::fair);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).sample(), RgbChannels{.red = 14U, .green = 10U});

  model.devices[0].health.state = DriverState::degraded;
  projector.update(&model, {}, 9'000U);
  CHECK_EQ(projector.frame(9'000U).sample(), RgbChannels{.red = 14U, .green = 10U});
  CHECK_NE(projector.frame(9'200U).sample(), RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(9'400U).sample(), RgbChannels{.green = 12U, .blue = 12U});
  CHECK_EQ(projector.frame(9'799U).sample(), RgbChannels{.green = 12U, .blue = 12U});
  CHECK_NE(projector.frame(10'000U).sample(), RgbChannels{.green = 12U, .blue = 12U});
  CHECK_EQ(projector.frame(10'200U).sample(), RgbChannels{.red = 14U, .green = 10U});

  projector.update(&model, {}, 9'700U);
  CHECK_EQ(projector.frame(39'400U).sample(), RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("RGB ignores isolated acquisition errors until the driver enters recovery") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::fair);
  projector.update(&model, {}, 7'000U);
  const RgbChannels base{.red = 14U, .green = 10U};
  CHECK_EQ(projector.frame(8'200U).sample(), base);

  model.devices[0].health.consecutive_errors = 1U;
  projector.update(&model, {}, 9'000U);
  CHECK_EQ(projector.frame(9'400U).sample(), base);

  model.devices[0].health.consecutive_errors = 2U;
  projector.update(&model, {}, 10'000U);
  CHECK_EQ(projector.frame(10'400U).sample(), base);

  model.devices[0].health.state = DriverState::degraded;
  model.devices[0].health.consecutive_errors = 3U;
  projector.update(&model, {}, 11'000U);
  CHECK_EQ(projector.frame(11'400U).sample(), RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("RGB device fault uses a double magenta pulse interleaved with the base") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::poor);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).sample(), RgbChannels{.red = 18U, .green = 4U});

  model.devices[0].health.state = DriverState::failed;
  projector.update(&model, {}, 9'000U);

  CHECK_EQ(projector.frame(9'000U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_NE(projector.frame(9'200U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(9'400U).sample(), RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(10'100U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(10'500U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(10'900U).sample(), RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(11'600U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(19'000U).sample(), RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(69'400U).sample(), RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB inventory and storage faults override recovery even without a model") {
  RgbStatusProjector projector;
  projector.update(nullptr, RgbSystemFaults{.inventory = true}, 50U);
  CHECK_EQ(projector.frame(50U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(6'450U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(6'850U).sample(), RgbChannels{.red = 18U, .blue = 18U});

  RgbStatusProjector storage_projector;
  StationSnapshot model = snapshot(ConditionLevel::good, DriverState::degraded);
  storage_projector.update(&model, RgbSystemFaults{.storage = true}, 500U);
  CHECK_EQ(storage_projector.frame(500U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(storage_projector.frame(8'100U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(storage_projector.frame(8'500U).sample(), RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB device-status fault has precedence over driver recovery") {
  RgbStatusProjector projector;
  StationSnapshot model = snapshot(ConditionLevel::good, DriverState::degraded);
  model.devices[0].health.device_status.available = true;
  model.devices[0].health.device_status.fault_mask = 1U;
  projector.update(&model, {}, 900U);

  CHECK_EQ(projector.frame(900U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(8'500U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(8'900U).sample(), RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB accepted-device fault waits for startup and the first base transition") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 1'000U);
  const StationSnapshot model = snapshot(ConditionLevel::fair, DriverState::unavailable);
  projector.update(&model, {}, 1'900U);

  CHECK_EQ(projector.frame(7'399U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(7'400U).sample(), RgbChannels{});
  CHECK_EQ(projector.frame(8'599U).color, RgbStatusColor::fair_amber);
  CHECK_NE(projector.frame(8'599U).sample(), RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(8'600U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(8'600U).sample(), RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(9'000U).sample(), RgbChannels{.red = 18U, .blue = 18U});
}
