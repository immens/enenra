#include <array>

#include "enenra/presentation/brightness.h"

namespace enenra::presentation {
namespace {
using Id = core::SettingId;
using Status = core::ConfigurationRegistryStatus;
constexpr std::array<core::SettingOption, 3> kModes{{
    {0, "fixed"},
    {1, "scheduled"},
    {2, "automatic"},
}};
constexpr std::array<core::SettingOption, 4> kLevels{{
    {0, "night"},
    {1, "low"},
    {2, "medium"},
    {3, "high"},
}};
constexpr std::array<std::uint8_t, 5> kStart{'2', '3', ':', '0', '0'};
constexpr std::array<std::uint8_t, 5> kEnd{'0', '7', ':', '0', '0'};

constexpr core::SettingDescriptor choice(Id id, std::string_view key,
                                         std::span<const core::SettingOption> options,
                                         std::size_t initial) noexcept {
  return {.id = id,
          .key = key,
          .default_value = {&options[initial].value, 1U},
          .minimum_size = 1U,
          .maximum_size = 1U,
          .allowed_values = options};
}

bool valid_time(std::span<const std::uint8_t> bytes) noexcept {
  const auto digit = [](std::uint8_t c) { return c >= '0' && c <= '9'; };
  return bytes.size() == 5U && digit(bytes[0]) && digit(bytes[1]) && bytes[2] == ':' &&
         digit(bytes[3]) && digit(bytes[4]) && bytes[3] < '6' &&
         (bytes[0] < '2' || (bytes[0] == '2' && bytes[1] < '4'));
}

constexpr core::SettingDescriptor clock_time(Id id, std::string_view key,
                                             std::span<const std::uint8_t> initial) noexcept {
  return {.id = id,
          .key = key,
          .type = core::SettingValueType::utf8_text,
          .default_value = initial,
          .minimum_size = 5U,
          .maximum_size = 5U,
          .allowed_values = {},
          .value_validator = valid_time};
}

constexpr std::array kDescriptors{
    choice(Id::brightness_mode, "brightness.mode", kModes, 0),
    choice(Id::brightness_level, "brightness.level", kLevels, 3),
    choice(Id::brightness_day_level, "brightness.day_level", kLevels, 3),
    choice(Id::brightness_night_level, "brightness.night_level", kLevels, 0),
    clock_time(Id::brightness_night_start, "brightness.night_start", kStart),
    clock_time(Id::brightness_night_end, "brightness.night_end", kEnd),
};

bool read_time(const core::ConfigurationSnapshot& snapshot, Id id,
               std::uint16_t& minutes) noexcept {
  const auto* entry = core::find_configuration_entry(snapshot, id);
  if (entry == nullptr) {
    return false;
  }
  const auto bytes = snapshot.value(*entry);
  if (!valid_time(bytes)) {
    return false;
  }
  const auto pair = [bytes](std::size_t offset) {
    return ((bytes[offset] - '0') * 10) + (bytes[offset + 1U] - '0');
  };
  minutes = static_cast<std::uint16_t>((pair(0) * 60) + pair(3));
  return true;
}

bool validate(const core::ConfigurationSnapshot& snapshot) noexcept {
  BrightnessSettings settings;
  return read_brightness_configuration(snapshot, settings);
}
}  // namespace

Status register_brightness_configuration(core::ConfigurationRegistry& registry,
                                         const bool ambient_supported) noexcept {
  for (auto descriptor : kDescriptors) {
    if (descriptor.id == Id::brightness_mode && !ambient_supported) {
      descriptor.allowed_values = descriptor.allowed_values.first(2);
    }
    const auto status = registry.register_setting(descriptor);
    if (status != Status::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(validate);
}

bool read_brightness_configuration(const core::ConfigurationSnapshot& snapshot,
                                   BrightnessSettings& result) noexcept {
  const auto level = [&snapshot](Id id, BrightnessLevel& output) {
    std::uint8_t index{};
    if (!core::read_configuration_u8(snapshot, id, index) || index >= kLevels.size()) {
      return false;
    }
    output = static_cast<BrightnessLevel>(index);
    return true;
  };
  std::uint8_t mode{};
  if (!core::read_configuration_u8(snapshot, Id::brightness_mode, mode) || mode >= kModes.size()) {
    return false;
  }
  result.mode = static_cast<BrightnessMode>(mode);
  return level(Id::brightness_level, result.fixed) && level(Id::brightness_day_level, result.day) &&
         level(Id::brightness_night_level, result.night) &&
         read_time(snapshot, Id::brightness_night_start, result.night_start) &&
         read_time(snapshot, Id::brightness_night_end, result.night_end) &&
         result.day >= result.night && result.night_start != result.night_end;
}

}  // namespace enenra::presentation
