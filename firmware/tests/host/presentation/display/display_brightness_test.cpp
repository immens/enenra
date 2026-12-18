#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>

#include "enenra/presentation/brightness.h"

namespace {
using enenra::core::AmbientLightSnapshot;
using enenra::core::AmbientLightState;
using enenra::presentation::BrightnessLevel;
using enenra::presentation::BrightnessMode;
using enenra::presentation::BrightnessPolicy;
using enenra::presentation::BrightnessPosition;
using enenra::presentation::BrightnessSettings;

constexpr std::array<std::uint16_t, 4> kLcd{100, 300, 600, 1000};

TEST_CASE("Fixed and scheduled LCD levels ignore light and use local half-open intervals") {
  BrightnessPolicy policy;
  BrightnessSettings settings;
  CHECK(policy.target(settings, {}, 0U, 0U).position.map(kLcd) == 1000U);
  settings.fixed = BrightnessLevel::low;
  CHECK(policy.target(settings, {}, 0U, 0U).position.map(kLcd) == 300U);
  settings.mode = BrightnessMode::scheduled;
  CHECK(policy.target(settings, {}, 0U, std::nullopt).position.map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 1379U).position.map(kLcd) == 1000U);
  CHECK(policy.target(settings, {}, 0U, 1380U).position.map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 0U).position.map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 419U).position.map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 420U).position.map(kLcd) == 1000U);
  settings.night_start = 60U;
  CHECK(policy.target(settings, {}, 0U, 59U).position.map(kLcd) == 1000U);
  CHECK(policy.target(settings, {}, 0U, 60U).position.map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 420U).position.map(kLcd) == 1000U);
}

TEST_CASE("Scheduled brightness uses the configured night level until local time is valid") {
  BrightnessPolicy policy;
  const BrightnessSettings settings{.mode = BrightnessMode::scheduled,
                                    .day = BrightnessLevel::medium,
                                    .night = BrightnessLevel::low};
  CHECK(policy.target(settings, {}, 0U, std::nullopt).position == settings.night);
  CHECK(policy.target(settings, {}, 500U, 720U).position == settings.day);
  CHECK(policy.target(settings, {}, 1000U, std::nullopt).position == settings.night);
  CHECK(policy.target(settings, {}, 1500U, 1'440U).position == settings.night);
  CHECK(policy.target(settings, {}, 2000U, 0U).position == settings.night);
}

TEST_CASE("Auto LCD spans intermediate targets within shared limits, even at midnight") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic,
                              .fixed = BrightnessLevel::night,
                              .day = BrightnessLevel::medium,
                              .night = BrightnessLevel::low};
  AmbientLightSnapshot light{
      .state = AmbientLightState::operational, .has_sample = true, .illuminance_lux = 10.0F};
  const auto indoor = policy.target(settings, light, 0U, 0U).position.map(kLcd);
  CHECK(indoor > 300U);
  CHECK(indoor < 600U);
  light.illuminance_lux = 11.0F;
  for (auto t : {1000U, 2000U, 3000U, 4000U}) {
    light.sampled_ms = t;
    CHECK(policy.target(settings, light, t, 720U).position.map(kLcd) == indoor);
  }
  light.saturated = true;
  light.sampled_ms = 5000U;
  CHECK(policy.target(settings, light, 5000U, 0U).position.map(kLcd) == indoor);
  CHECK(policy.target(settings, light, 7000U, 0U).position.map(kLcd) == indoor);
  light.sampled_ms = 7000U;
  CHECK(policy.target(settings, light, 7000U, 0U).position.map(kLcd) == 600U);
}

TEST_CASE("Indoor light ignores a passing shadow, then dims slowly and brightens sooner") {
  BrightnessPolicy policy;
  const BrightnessSettings settings{.mode = BrightnessMode::automatic};
  const auto sample = [&](unsigned t, float lux) {
    return policy.target(settings,
                         {.state = AmbientLightState::operational,
                          .has_sample = true,
                          .illuminance_lux = lux,
                          .sampled_ms = t},
                         t, std::nullopt);
  };
  const auto indoor = sample(0U, 50.0F).position;
  CHECK(indoor.map(kLcd) == 689U);
  CHECK(sample(1000U, 0.0F).position == indoor);
  CHECK(sample(3000U, 1.0F).position == indoor);
  CHECK(sample(4000U, 50.0F).position == indoor);
  CHECK(sample(5000U, 0.0F).position == indoor);
  CHECK(sample(7000U, 0.0F).position == indoor);
  CHECK(sample(9999U, 0.0F).position == indoor);
  const auto dark = sample(10000U, 0.0F);
  CHECK(dark.position == BrightnessLevel::night);
  CHECK(dark.fade_ms == 4000U);
  CHECK(sample(11000U, 200.0F).position == BrightnessLevel::night);
  CHECK(sample(12999U, 200.0F).position == BrightnessLevel::night);
  const auto bright = sample(13000U, 200.0F);
  CHECK(bright.position == BrightnessLevel::high);
  CHECK(bright.fade_ms == 2000U);
}

TEST_CASE("Missing light is distinct from darkness and retains the last auto target") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic};
  CHECK(policy.target(settings, {}, 0U, std::nullopt).position.map(kLcd) == 450U);
  AmbientLightSnapshot light{
      .state = AmbientLightState::operational, .has_sample = true, .illuminance_lux = 1500.0F};
  CHECK(policy.target(settings, light, 0U, std::nullopt).position.map(kLcd) == 1000U);
  light.illuminance_lux = 0.0F;
  const auto read = [&](unsigned t) {
    light.sampled_ms = t;
    return policy.target(settings, light, t, std::nullopt).position.map(kLcd);
  };
  CHECK(read(1000U) == 1000U);
  CHECK(policy.target(settings, light, 4001U, std::nullopt).position.map(kLcd) == 1000U);
  CHECK(read(6000U) == 1000U);
  light.state = AmbientLightState::unavailable;
  CHECK(read(7000U) == 1000U);
  light.state = AmbientLightState::operational;
  CHECK(read(8000U) == 1000U);
  CHECK(read(11000U) == 1000U);
  CHECK(read(13000U) == 100U);
  light.illuminance_lux = std::numeric_limits<float>::quiet_NaN();
  CHECK(read(14000U) == 100U);
  settings.night = BrightnessLevel::low;
  CHECK(policy.target(settings, {}, 15000U, std::nullopt).position.map(kLcd) == 300U);
}

TEST_CASE("One continuous position is independent of each output's calibration") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic};
  auto target = policy.target(settings, {}, 0U, std::nullopt).position;
  CHECK(target == BrightnessPosition(1500U));
  CHECK(target.map(kLcd) == 450U);
  AmbientLightSnapshot light{.state = AmbientLightState::operational, .has_sample = true};
  CHECK(policy.target(settings, light, 0U, 720U).position == BrightnessLevel::night);
  light.illuminance_lux = 100.0F;
  light.sampled_ms = 1000U;
  CHECK(policy.target(settings, light, 1000U, 0U).position == BrightnessLevel::night);
  light.sampled_ms = 3000U;
  target = policy.target(settings, light, 3000U, 0U).position;
  CHECK(target == BrightnessPosition(2610U));
  CHECK(policy.target(settings, {}, 5000U, 0U).position == target);
  settings.mode = BrightnessMode::scheduled;
  CHECK(policy.target(settings, {}, 5000U, 0U).position == BrightnessLevel::night);
  CHECK(policy.target(settings, {}, 5000U, std::nullopt).position == BrightnessLevel::night);
  settings.mode = BrightnessMode::fixed;
  for (const auto level : {BrightnessLevel::night, BrightnessLevel::low, BrightnessLevel::medium,
                           BrightnessLevel::high}) {
    settings.fixed = level;
    CHECK(policy.target(settings, {}, 5000U, 0U).position == level);
    CHECK(BrightnessPosition(level).map(kLcd) == kLcd[static_cast<unsigned>(level)]);
  }
}

TEST_CASE("Brightness settings reject inverted ranges and invalid or equal times") {
  using namespace enenra::core;
  using namespace enenra::presentation;
  ConfigurationRegistry registry;
  CHECK(register_brightness_configuration(registry, true) == ConfigurationRegistryStatus::ok);
  ConfigurationSnapshot values;
  CHECK(registry.defaults(values) == ConfigurationValidationStatus::ok);
  BrightnessSettings decoded;
  CHECK(read_brightness_configuration(values, decoded));
  CHECK(decoded.mode == BrightnessMode::fixed);
  CHECK(decoded.fixed == BrightnessLevel::high);
  CHECK(decoded.night == BrightnessLevel::night);
  CHECK(decoded.day == BrightnessLevel::high);
  CHECK(decoded.night_start == 1380U);
  CHECK(decoded.night_end == 420U);
  const auto invalid = [&](SettingId id, std::string_view bytes) {
    auto changed = values;
    const auto* entry = find_configuration_entry(changed, id);
    CHECK(entry != nullptr);
    if (!entry || entry->value_size != bytes.size()) {
      FAIL_CHECK("Unexpected descriptor");
      return;
    }
    std::copy(bytes.begin(), bytes.end(), changed.values.begin() + entry->value_offset);
    CHECK(registry.validate(changed) == ConfigurationValidationStatus::invalid_value);
  };
  invalid(SettingId::brightness_night_start, "24:00");
  invalid(SettingId::brightness_night_end, "23:00");
  invalid(SettingId::brightness_night_end, "09:60");
  invalid(SettingId::brightness_night_start, "09-01");
  auto* day = find_configuration_entry(values, SettingId::brightness_day_level);
  CHECK(day != nullptr);
  if (!day) return;
  values.values[day->value_offset] = 1U;
  invalid(SettingId::brightness_night_level, "\x02");
  ConfigurationRegistry without_light;
  CHECK(register_brightness_configuration(without_light, false) == ConfigurationRegistryStatus::ok);
  CHECK(without_light.find(SettingId::brightness_mode)->allowed_values.size() == 2U);
  const auto* mode = find_configuration_entry(values, SettingId::brightness_mode);
  CHECK(mode != nullptr);
  if (!mode) return;
  values.values[mode->value_offset] = 2U;
  CHECK(without_light.validate(values) == ConfigurationValidationStatus::invalid_value);
  CHECK(registry.validate(values) == ConfigurationValidationStatus::ok);
}
}  // namespace
