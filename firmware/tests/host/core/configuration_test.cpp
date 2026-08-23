#include "enenra/core/configuration.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using namespace enenra::core;

constexpr std::array<SettingOption, 4> kBrightnessOptions{{
    {.value = {.scalar = 0U}, .token = "off"},
    {.value = {.scalar = 1U}, .token = "dim"},
    {.value = {.scalar = 2U}, .token = "normal"},
    {.value = {.scalar = 3U}, .token = "bright"},
}};

constexpr SettingDescriptor kBrightness{
    .id = SettingId::indicator_brightness_level,
    .key = "indicator.brightness_level",
    .type = SettingValueType::enumerated_u8,
    .default_value = {.scalar = 3U},
    .minimum = {.scalar = 0U},
    .maximum = {.scalar = 3U},
    .allowed_values = kBrightnessOptions,
    .mutability = SettingMutability::live,
    .sensitivity = SettingSensitivity::non_secret,
    .disclosure = SettingDisclosure::ordinary,
};

class FakeConfigurationStorage final : public IConfigurationStorage {
 public:
  [[nodiscard]] ConfigurationStorageReadResult read(
      const std::span<std::uint8_t> output) noexcept override {
    if (fail_reads) {
      return {.status = ConfigurationStorageStatus::io_error, .detail = 0x1001U};
    }
    if (!present) {
      return {.status = ConfigurationStorageStatus::not_found};
    }
    if (size > output.size()) {
      return {.status = ConfigurationStorageStatus::capacity_exceeded, .size = size};
    }
    std::copy(bytes.begin(), bytes.begin() + size, output.begin());
    return {.status = ConfigurationStorageStatus::ok, .size = size};
  }

  [[nodiscard]] ConfigurationStorageResult write(
      const std::span<const std::uint8_t> input) noexcept override {
    ++write_count;
    if (fail_writes || input.size() > bytes.size()) {
      return {.status = ConfigurationStorageStatus::io_error, .detail = 0x1002U};
    }
    std::copy(input.begin(), input.end(), bytes.begin());
    size = input.size();
    present = true;
    return {.status = ConfigurationStorageStatus::ok};
  }

  [[nodiscard]] ConfigurationStorageResult erase_domain() noexcept override {
    present = false;
    size = 0U;
    return {.status = ConfigurationStorageStatus::ok};
  }

  std::array<std::uint8_t, kConfigurationBlobCapacity> bytes{};
  std::size_t size{};
  std::size_t write_count{};
  bool present{};
  bool fail_reads{};
  bool fail_writes{};
};

class FakeApplier final : public IConfigurationApplier {
 public:
  [[nodiscard]] bool apply(const ConfigurationSnapshot& snapshot) noexcept override {
    ++apply_count;
    if (fail_next) {
      fail_next = false;
      return false;
    }
    const ConfigurationEntry* const entry =
        find_configuration_entry(snapshot, SettingId::indicator_brightness_level);
    if (entry == nullptr) {
      return false;
    }
    value = entry->value.scalar;
    return true;
  }

  std::size_t apply_count{};
  std::uint32_t value{};
  bool fail_next{};
};

[[nodiscard]] ConfigurationRegistry registry() {
  ConfigurationRegistry result;
  CHECK_EQ(result.register_setting(kBrightness), ConfigurationRegistryStatus::ok);
  return result;
}

}  // namespace

TEST_CASE("configuration registry owns exact bounded descriptor validation") {
  ConfigurationRegistry settings;
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::ok);
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::duplicate_id);

  ConfigurationSnapshot defaults;
  CHECK_EQ(settings.defaults(defaults), ConfigurationValidationStatus::ok);
  CHECK_EQ(defaults.entries.size(), 1U);
  CHECK_EQ(defaults.entries[0].value.scalar, 3U);
  CHECK_EQ(settings.validate(defaults), ConfigurationValidationStatus::ok);

  defaults.entries[0].value.scalar = 4U;
  CHECK_EQ(settings.validate(defaults), ConfigurationValidationStatus::invalid_value);
}

TEST_CASE("configuration codec detects corruption and preserves one complete generation") {
  ConfigurationRegistry settings = registry();
  ConfigurationSnapshot source;
  CHECK_EQ(settings.defaults(source), ConfigurationValidationStatus::ok);
  source.generation = 7U;

  ConfigurationBlob blob;
  CHECK_EQ(encode_configuration(source, blob), ConfigurationCodecStatus::ok);
  ConfigurationSnapshot decoded;
  CHECK_EQ(decode_configuration({blob.bytes.data(), blob.size}, decoded),
           ConfigurationCodecStatus::ok);
  CHECK_EQ(decoded.generation, 7U);
  CHECK_EQ(decoded.entries[0].value.scalar, 3U);

  blob.bytes[8] ^= 0x80U;
  CHECK_EQ(decode_configuration({blob.bytes.data(), blob.size}, decoded),
           ConfigurationCodecStatus::corrupt);
}

TEST_CASE("configuration service persists defaults then applies a live complete generation") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);

  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(storage.write_count, 1U);
  CHECK(service.current() != nullptr);
  CHECK_EQ(service.current()->generation, 1U);

  const SettingUpdate update{.id = SettingId::indicator_brightness_level, .value = {.scalar = 1U}};
  CHECK_EQ(service.update({&update, 1U}), ConfigurationTransactionStatus::applied);
  CHECK_EQ(applier.value, 1U);
  CHECK_EQ(storage.write_count, 2U);
  CHECK_EQ(service.current()->generation, 2U);

  ConfigurationRepository reloaded_repository(settings, storage);
  FakeApplier reloaded_applier;
  ConfigurationService reloaded(settings, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(reloaded_applier.value, 1U);
  CHECK_EQ(storage.write_count, 2U);
}

TEST_CASE("configuration transaction rejects invalid input before apply or persistence") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  const SettingUpdate invalid{.id = SettingId::indicator_brightness_level, .value = {.scalar = 4U}};
  CHECK_EQ(service.update({&invalid, 1U}), ConfigurationTransactionStatus::invalid_update);
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(applier.apply_count, 1U);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("configuration persistence failure reapplies the previous authoritative generation") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  storage.fail_writes = true;
  const SettingUpdate update{.id = SettingId::indicator_brightness_level, .value = {.scalar = 2U}};
  CHECK_EQ(service.update({&update, 1U}),
           ConfigurationTransactionStatus::persistence_failed_rolled_back);
  CHECK_EQ(applier.value, 3U);
  CHECK(service.current() != nullptr);
  CHECK_EQ(service.current()->generation, 1U);
}

TEST_CASE("unreadable configuration uses validated safe defaults without claiming persistence") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  storage.fail_reads = true;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);

  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_safe_defaults);
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(storage.write_count, 0U);
  CHECK(service.current() != nullptr);
  CHECK_EQ(service.current()->generation, 0U);
}
