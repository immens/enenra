#include "enenra/core/configuration.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/crc32.h"
#include "enenra/weather/weather_configuration.h"

namespace {

using namespace enenra::core;

constexpr std::array<SettingOption, 4> kBrightnessOptions{{
    {.value = 0U, .token = "off"},
    {.value = 1U, .token = "dim"},
    {.value = 2U, .token = "normal"},
    {.value = 3U, .token = "bright"},
}};
constexpr std::array<std::uint8_t, 1> kDim{1U};
constexpr std::array<std::uint8_t, 1> kNormal{2U};
constexpr std::array<std::uint8_t, 1> kBright{3U};
constexpr std::array<std::uint8_t, 1> kInvalidBrightness{4U};
constexpr std::array<std::uint8_t, 3> kUtc{'U', 'T', 'C'};

constexpr SettingDescriptor kBrightness{
    .id = SettingId::indicator_brightness_level,
    .key = "indicator.brightness_level",
    .type = SettingValueType::enumerated_u8,
    .default_value = kBright,
    .minimum_size = 1,
    .maximum_size = 1,
    .allowed_values = kBrightnessOptions,
    .mutability = SettingMutability::live,
    .sensitivity = SettingSensitivity::non_secret,
    .disclosure = SettingDisclosure::ordinary,
};

constexpr SettingDescriptor kTimeZone{
    .id = SettingId::system_time_zone,
    .key = "system.time_zone",
    .type = SettingValueType::utf8_text,
    .default_value = kUtc,
    .minimum_size = 1,
    .maximum_size = 64,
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
    std::uint8_t decoded{};
    if (!read_configuration_u8(snapshot, SettingId::indicator_brightness_level, decoded)) {
      return false;
    }
    value = decoded;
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

void rewrite_as_previous_schema(ConfigurationBlob& blob) noexcept {
  blob.bytes[4] = static_cast<std::uint8_t>(kPreviousConfigurationSchemaVersion);
  blob.bytes[5] = static_cast<std::uint8_t>(kPreviousConfigurationSchemaVersion >> 8U);
  const std::size_t checksum_offset = blob.size - kConfigurationChecksumEncodedSize;
  const std::uint32_t checksum = crc32_ieee({blob.bytes.data(), checksum_offset});
  for (std::size_t index = 0U; index < kConfigurationChecksumEncodedSize; ++index) {
    blob.bytes[checksum_offset + index] =
        static_cast<std::uint8_t>(checksum >> static_cast<unsigned>(index * 8U));
  }
}

}  // namespace

TEST_CASE("configuration registry owns exact bounded descriptor validation") {
  ConfigurationRegistry settings;
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::ok);
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::duplicate_id);

  ConfigurationSnapshot defaults;
  CHECK_EQ(settings.defaults(defaults), ConfigurationValidationStatus::ok);
  CHECK_EQ(defaults.entries.size(), 1U);
  const std::span<const std::uint8_t> default_value = defaults.value(defaults.entries[0]);
  CHECK_EQ(default_value.size(), 1U);
  CHECK_EQ(default_value.front(), kBright.front());
  CHECK_EQ(settings.validate(defaults), ConfigurationValidationStatus::ok);

  ConfigurationSnapshot invalid;
  CHECK(invalid.append(SettingId::indicator_brightness_level, SettingValueType::enumerated_u8,
                       kInvalidBrightness));
  CHECK_EQ(settings.validate(invalid), ConfigurationValidationStatus::invalid_value);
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
  const std::span<const std::uint8_t> decoded_value = decoded.value(decoded.entries[0]);
  CHECK_EQ(decoded_value.size(), 1U);
  CHECK_EQ(decoded_value.front(), kBright.front());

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

  const SettingUpdate update{.id = SettingId::indicator_brightness_level, .value = kDim};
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

TEST_CASE("previous additive schema is upgraded once without losing known values") {
  ConfigurationRegistry old_settings = registry();
  CHECK_EQ(old_settings.register_setting(kTimeZone), ConfigurationRegistryStatus::ok);
  ConfigurationSnapshot old_snapshot;
  CHECK_EQ(old_settings.defaults(old_snapshot), ConfigurationValidationStatus::ok);
  old_snapshot.generation = 7U;
  ConfigurationBlob old_blob;
  CHECK_EQ(encode_configuration(old_snapshot, old_blob), ConfigurationCodecStatus::ok);
  rewrite_as_previous_schema(old_blob);

  ConfigurationRegistry current_settings = registry();
  CHECK_EQ(current_settings.register_setting(kTimeZone), ConfigurationRegistryStatus::ok);
  CHECK_EQ(enenra::weather::register_weather_configuration(current_settings),
           ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  CHECK_EQ(storage.write({old_blob.bytes.data(), old_blob.size}).status,
           ConfigurationStorageStatus::ok);
  storage.write_count = 0U;

  ConfigurationRepository repository(current_settings, storage);
  FakeApplier applier;
  ConfigurationService service(current_settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_migrated);
  const ConfigurationSnapshot* const migrated = service.current();
  CHECK(migrated != nullptr);
  if (migrated == nullptr) {
    return;
  }
  CHECK_EQ(migrated->generation, 8U);
  CHECK_EQ(applier.value, kBright.front());
  const ConfigurationEntry* const zone =
      find_configuration_entry(*migrated, SettingId::system_time_zone);
  CHECK(zone != nullptr);
  if (zone == nullptr) {
    return;
  }
  CHECK(std::equal(migrated->value(*zone).begin(), migrated->value(*zone).end(), kUtc.begin(),
                   kUtc.end()));
  CHECK_EQ(storage.write_count, 1U);

  ConfigurationRepository reloaded_repository(current_settings, storage);
  FakeApplier reloaded_applier;
  ConfigurationService reloaded(current_settings, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("additive migration accepts only explicitly new missing settings") {
  ConfigurationRegistry current_settings = registry();
  CHECK_EQ(current_settings.register_setting(kTimeZone), ConfigurationRegistryStatus::ok);
  constexpr std::array<SettingId, 1> additions{SettingId::system_time_zone};

  ConfigurationSnapshot missing_old;
  CHECK(missing_old.append(SettingId::system_time_zone, SettingValueType::utf8_text, kUtc));
  ConfigurationSnapshot migrated;
  CHECK_EQ(current_settings.migrate_additive(missing_old, additions, migrated),
           ConfigurationValidationStatus::unknown_setting);

  ConfigurationSnapshot empty;
  CHECK_EQ(current_settings.migrate_additive(empty, additions, migrated),
           ConfigurationValidationStatus::missing_setting);
}

TEST_CASE("configuration transaction rejects invalid input before apply or persistence") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  const SettingUpdate invalid{.id = SettingId::indicator_brightness_level,
                              .value = kInvalidBrightness};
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
  const SettingUpdate update{.id = SettingId::indicator_brightness_level, .value = kNormal};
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
