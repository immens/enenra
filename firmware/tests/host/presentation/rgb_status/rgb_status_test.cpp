#include "enenra/presentation/rgb_status.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>

namespace {

using enenra::core::ConditionLevel;
using enenra::core::DriverState;
using enenra::core::StationDeviceSnapshot;
using enenra::core::StationSnapshot;
using enenra::presentation::IndicatorBrightnessLevel;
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

  CHECK_EQ(projector.frame(1'000U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(1'330U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(1'340U).channels, RgbChannels{.blue = 1U});
  CHECK_EQ(projector.frame(2'600U).channels, RgbChannels{.blue = 48U});
  CHECK_EQ(projector.frame(4'190U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(4'200U).channels, RgbChannels{});

  std::uint8_t maximum = 0U;
  std::uint8_t previous = 0U;
  bool lit = false;
  bool returned_to_zero = false;
  for (std::uint64_t step = 1U; step < 320U; ++step) {
    const auto frame = projector.frame(1'000U + step * 10U);
    CHECK_EQ(frame.color, RgbStatusColor::startup_blue);
    CHECK_GT(frame.next_transition_ms, 1'000U + step * 10U);
    CHECK_LE(frame.next_transition_ms, 1'000U + (step + 1U) * 10U);
    const std::uint8_t difference = frame.channels.blue > previous ? frame.channels.blue - previous
                                                                   : previous - frame.channels.blue;
    CHECK_LE(difference, 1U);
    if (step < 160U) {
      CHECK_GE(frame.channels.blue, previous);
    } else {
      CHECK_LE(frame.channels.blue, previous);
    }
    if (frame.channels.blue != 0U) {
      CHECK_FALSE(returned_to_zero);
      lit = true;
    } else if (lit) {
      returned_to_zero = true;
    }
    maximum = std::max(maximum, frame.channels.blue);
    previous = frame.channels.blue;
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
  CHECK_EQ(projector.frame(4'199U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(4'200U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(5'800U).channels, RgbChannels{.blue = 48U});
  CHECK_EQ(projector.frame(7'399U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(7'400U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(8'000U).color, RgbStatusColor::fair_amber);
  CHECK_NE(projector.frame(8'000U).channels, RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(8'600U).channels, RgbChannels{.red = 14U, .green = 10U});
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
    CHECK_NE(projector.frame(8'200U).channels, RgbChannels{});
  }
}

TEST_CASE("RGB environmental transition is eased and same-state publication does not restart it") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::good);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).channels, RgbChannels{.green = 14U});

  model.attention.overall.level = ConditionLevel::very_poor;
  projector.update(&model, {}, 9'000U);
  const RgbChannels midway = projector.frame(9'600U).channels;
  CHECK_GT(midway.red, 0U);
  CHECK_GT(midway.green, 0U);
  projector.update(&model, {}, 9'700U);
  CHECK_EQ(projector.frame(10'200U).channels, RgbChannels{.red = 20U});
}

TEST_CASE("RGB brightness levels select direct calibrated output before interpolation") {
  const StationSnapshot model = snapshot(ConditionLevel::very_poor);

  RgbStatusProjector bright;
  bright.update(nullptr, {}, 0U);
  bright.update(&model, {}, 7'000U);
  CHECK_EQ(bright.frame(8'200U).channels, RgbChannels{.red = 20U});

  RgbStatusProjector normal;
  normal.set_brightness_level(IndicatorBrightnessLevel::normal, 0U);
  normal.update(nullptr, {}, 0U);
  normal.update(&model, {}, 7'000U);
  CHECK_EQ(normal.frame(8'200U).channels, RgbChannels{.red = 11U});

  RgbStatusProjector dim;
  dim.set_brightness_level(IndicatorBrightnessLevel::dim, 0U);
  dim.update(nullptr, {}, 0U);
  dim.update(&model, {}, 7'000U);
  CHECK_EQ(dim.frame(8'200U).channels, RgbChannels{.red = 4U});

  RgbStatusProjector off;
  off.set_brightness_level(IndicatorBrightnessLevel::off, 0U);
  off.update(nullptr, {}, 0U);
  off.update(&model, {}, 7'000U);
  CHECK_EQ(off.frame(8'200U).channels, RgbChannels{});
}

TEST_CASE("RGB contributes one exact ordinary live configuration descriptor") {
  enenra::core::ConfigurationRegistry registry;
  CHECK_EQ(enenra::presentation::register_rgb_configuration(registry),
           enenra::core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(registry.descriptors().size(), 1U);
  const auto& descriptor = registry.descriptors()[0];
  CHECK_EQ(descriptor.key, "indicator.brightness_level");
  CHECK_EQ(descriptor.default_value.size(), 1U);
  CHECK_EQ(descriptor.default_value.front(), 3U);
  CHECK_EQ(descriptor.minimum_size, 1U);
  CHECK_EQ(descriptor.maximum_size, 1U);
  CHECK_EQ(descriptor.allowed_values.size(), 4U);
  CHECK_EQ(descriptor.allowed_values[0].token, "off");
  CHECK_EQ(descriptor.allowed_values[1].token, "dim");
  CHECK_EQ(descriptor.allowed_values[2].token, "normal");
  CHECK_EQ(descriptor.allowed_values[3].token, "bright");
  CHECK_EQ(descriptor.mutability, enenra::core::SettingMutability::live);
  CHECK_EQ(descriptor.sensitivity, enenra::core::SettingSensitivity::non_secret);
  CHECK_EQ(descriptor.disclosure, enenra::core::SettingDisclosure::ordinary);
}

TEST_CASE("RGB recovery pulse returns to the environmental base without restart on publication") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::fair);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).channels, RgbChannels{.red = 14U, .green = 10U});

  model.devices[0].health.state = DriverState::degraded;
  projector.update(&model, {}, 9'000U);
  CHECK_EQ(projector.frame(9'000U).channels, RgbChannels{.red = 14U, .green = 10U});
  CHECK_NE(projector.frame(9'200U).channels, RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(9'400U).channels, RgbChannels{.green = 12U, .blue = 12U});
  CHECK_EQ(projector.frame(9'799U).channels, RgbChannels{.green = 12U, .blue = 12U});
  CHECK_NE(projector.frame(10'000U).channels, RgbChannels{.green = 12U, .blue = 12U});
  CHECK_EQ(projector.frame(10'200U).channels, RgbChannels{.red = 14U, .green = 10U});

  projector.update(&model, {}, 9'700U);
  CHECK_EQ(projector.frame(39'400U).channels, RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("RGB ignores isolated acquisition errors until the driver enters recovery") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::fair);
  projector.update(&model, {}, 7'000U);
  const RgbChannels base{.red = 14U, .green = 10U};
  CHECK_EQ(projector.frame(8'200U).channels, base);

  model.devices[0].health.consecutive_errors = 1U;
  projector.update(&model, {}, 9'000U);
  CHECK_EQ(projector.frame(9'400U).channels, base);

  model.devices[0].health.consecutive_errors = 2U;
  projector.update(&model, {}, 10'000U);
  CHECK_EQ(projector.frame(10'400U).channels, base);

  model.devices[0].health.state = DriverState::degraded;
  model.devices[0].health.consecutive_errors = 3U;
  projector.update(&model, {}, 11'000U);
  CHECK_EQ(projector.frame(11'400U).channels, RgbChannels{.green = 12U, .blue = 12U});
}

TEST_CASE("RGB device fault uses a double magenta pulse interleaved with the base") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 0U);
  StationSnapshot model = snapshot(ConditionLevel::poor);
  projector.update(&model, {}, 7'000U);
  CHECK_EQ(projector.frame(8'200U).channels, RgbChannels{.red = 18U, .green = 4U});

  model.devices[0].health.state = DriverState::failed;
  projector.update(&model, {}, 9'000U);

  CHECK_EQ(projector.frame(9'000U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_NE(projector.frame(9'200U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(9'400U).channels, RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(10'100U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(10'500U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(10'900U).channels, RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(11'600U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(19'000U).channels, RgbChannels{.red = 18U, .green = 4U});
  CHECK_EQ(projector.frame(69'400U).channels, RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB inventory and storage faults override recovery even without a model") {
  RgbStatusProjector projector;
  projector.update(nullptr, RgbSystemFaults{.inventory = true}, 50U);
  CHECK_EQ(projector.frame(50U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(6'450U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(6'850U).channels, RgbChannels{.red = 18U, .blue = 18U});

  RgbStatusProjector storage_projector;
  StationSnapshot model = snapshot(ConditionLevel::good, DriverState::degraded);
  storage_projector.update(&model, RgbSystemFaults{.storage = true}, 500U);
  CHECK_EQ(storage_projector.frame(500U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(storage_projector.frame(8'100U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(storage_projector.frame(8'500U).channels, RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB device-status fault has precedence over driver recovery") {
  RgbStatusProjector projector;
  StationSnapshot model = snapshot(ConditionLevel::good, DriverState::degraded);
  model.devices[0].health.device_status.available = true;
  model.devices[0].health.device_status.fault_mask = 1U;
  projector.update(&model, {}, 900U);

  CHECK_EQ(projector.frame(900U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(8'500U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(8'900U).channels, RgbChannels{.red = 18U, .blue = 18U});
}

TEST_CASE("RGB accepted-device fault waits for startup and the first base transition") {
  RgbStatusProjector projector;
  projector.update(nullptr, {}, 1'000U);
  const StationSnapshot model = snapshot(ConditionLevel::fair, DriverState::unavailable);
  projector.update(&model, {}, 1'900U);

  CHECK_EQ(projector.frame(7'399U).color, RgbStatusColor::startup_blue);
  CHECK_EQ(projector.frame(7'400U).channels, RgbChannels{});
  CHECK_EQ(projector.frame(8'599U).color, RgbStatusColor::fair_amber);
  CHECK_NE(projector.frame(8'599U).channels, RgbChannels{.red = 18U, .blue = 18U});
  CHECK_EQ(projector.frame(8'600U).color, RgbStatusColor::fault_magenta);
  CHECK_EQ(projector.frame(8'600U).channels, RgbChannels{.red = 14U, .green = 10U});
  CHECK_EQ(projector.frame(9'000U).channels, RgbChannels{.red = 18U, .blue = 18U});
}
