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
  CHECK(policy.target(settings, {}, 0U, 0U).map(kLcd) == 1000U);
  settings.fixed = BrightnessLevel::low;
  CHECK(policy.target(settings, {}, 0U, 0U).map(kLcd) == 300U);
  settings.mode = BrightnessMode::scheduled;
  CHECK(policy.target(settings, {}, 0U, std::nullopt).map(kLcd) == 1000U);
  CHECK(policy.target(settings, {}, 0U, 1379U).map(kLcd) == 1000U);
  CHECK(policy.target(settings, {}, 0U, 1380U).map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 0U).map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 419U).map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 420U).map(kLcd) == 1000U);
  settings.night_start = 60U;
  CHECK(policy.target(settings, {}, 0U, 59U).map(kLcd) == 1000U);
  CHECK(policy.target(settings, {}, 0U, 60U).map(kLcd) == 100U);
  CHECK(policy.target(settings, {}, 0U, 420U).map(kLcd) == 1000U);
}

TEST_CASE("Auto LCD spans intermediate targets within shared limits, even at midnight") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic,
                              .fixed = BrightnessLevel::night,
                              .day = BrightnessLevel::medium,
                              .night = BrightnessLevel::low};
  AmbientLightSnapshot light{.state = AmbientLightState::operational, .has_sample = true};
  CHECK(policy.target(settings, light, 0U, std::nullopt).map(kLcd) == 300U);
  light.illuminance_lux = 10.0F;
  const auto indoor = policy.target(settings, light, 0U, 0U).map(kLcd);
  CHECK(indoor > 300U);
  CHECK(indoor < 600U);
  light.illuminance_lux = 10.1F;
  CHECK(policy.target(settings, light, 0U, 720U).map(kLcd) == indoor);
  light.illuminance_lux = 100.0F;
  CHECK(policy.target(settings, light, 0U, 0U).map(kLcd) > indoor);
  light.saturated = true;
  CHECK(policy.target(settings, light, 0U, 0U).map(kLcd) == 600U);
}

TEST_CASE("Missing light is distinct from darkness and retains the last auto target") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic};
  CHECK(policy.target(settings, {}, 0U, std::nullopt).map(kLcd) == 450U);
  AmbientLightSnapshot light{
      .state = AmbientLightState::operational, .has_sample = true, .illuminance_lux = 1500.0F};
  CHECK(policy.target(settings, light, 0U, std::nullopt).map(kLcd) == 1000U);
  light.illuminance_lux = 0.0F;
  CHECK(policy.target(settings, light, 3001U, std::nullopt).map(kLcd) == 1000U);
  light.sampled_ms = 3001U;
  light.state = AmbientLightState::unavailable;
  CHECK(policy.target(settings, light, 3001U, std::nullopt).map(kLcd) == 1000U);
  light.state = AmbientLightState::operational;
  CHECK(policy.target(settings, light, 3001U, std::nullopt).map(kLcd) == 100U);
  light.illuminance_lux = std::numeric_limits<float>::quiet_NaN();
  CHECK(policy.target(settings, light, 3001U, std::nullopt).map(kLcd) == 100U);
  settings.night = BrightnessLevel::low;
  CHECK(policy.target(settings, {}, 3002U, std::nullopt).map(kLcd) == 300U);
}

TEST_CASE("One continuous position is independent of each output's calibration") {
  BrightnessPolicy policy;
  BrightnessSettings settings{.mode = BrightnessMode::automatic};
  auto target = policy.target(settings, {}, 0U, std::nullopt);
  CHECK(target == BrightnessPosition(1500U));
  CHECK(target.map(kLcd) == 450U);
  AmbientLightSnapshot light{.state = AmbientLightState::operational, .has_sample = true};
  CHECK(policy.target(settings, light, 0U, 720U) == BrightnessLevel::night);
  light.illuminance_lux = 100.0F;
  target = policy.target(settings, light, 0U, 0U);
  CHECK(target == BrightnessPosition(2004U));
  CHECK(policy.target(settings, {}, 5000U, 0U) == target);
  settings.mode = BrightnessMode::scheduled;
  CHECK(policy.target(settings, {}, 5000U, 0U) == BrightnessLevel::night);
  CHECK(policy.target(settings, {}, 5000U, std::nullopt) == BrightnessLevel::high);
  settings.mode = BrightnessMode::fixed;
  for (const auto level : {BrightnessLevel::night, BrightnessLevel::low, BrightnessLevel::medium,
                           BrightnessLevel::high}) {
    settings.fixed = level;
    CHECK(policy.target(settings, {}, 5000U, 0U) == level);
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
