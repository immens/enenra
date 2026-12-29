#include "enenra/core/configuration.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/attention_profile.h"
#include "enenra/core/crc32.h"

namespace {

using namespace enenra::core;

constexpr std::array<SettingOption, 4> kBrightnessOptions{{
    {.value = 0U, .token = "night"},
    {.value = 1U, .token = "low"},
    {.value = 2U, .token = "medium"},
    {.value = 3U, .token = "high"},
}};
constexpr std::array<std::uint8_t, 1> kLow{1U};
constexpr std::array<std::uint8_t, 1> kMedium{2U};
constexpr std::array<std::uint8_t, 1> kHigh{3U};
constexpr std::array<std::uint8_t, 1> kInvalidBrightness{4U};

constexpr SettingDescriptor kBrightness{
    .id = SettingId::brightness_level,
    .key = "brightness.level",
    .type = SettingValueType::enumerated_u8,
    .default_value = kHigh,
    .minimum_size = 1,
    .maximum_size = 1,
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
    return {.status = write_uncertain ? ConfigurationStorageStatus::write_uncertain
                                      : ConfigurationStorageStatus::ok};
  }

  std::array<std::uint8_t, kConfigurationBlobCapacity> bytes{};
  std::size_t size{};
  std::size_t write_count{};
  bool present{};
  bool fail_reads{};
  bool fail_writes{};
  bool write_uncertain{};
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
    if (!read_configuration_u8(snapshot, SettingId::brightness_level, decoded)) {
      return false;
    }
    value = decoded;
    return true;
  }

  void finish(const ConfigurationSnapshot* active) noexcept override {
    if (active != nullptr) {
      ++activation_count;
      activated_generation = active->generation;
    }
  }

  std::size_t activation_count{};
  std::uint64_t activated_generation{};
  std::size_t apply_count{};
  std::uint32_t value{};
  bool fail_next{};
};

class AttentionProfileApplier final : public IConfigurationApplier {
 public:
  [[nodiscard]] bool apply(const ConfigurationSnapshot& snapshot) noexcept override {
    ++apply_count;
    generation = snapshot.generation;
    return read_attention_profile(snapshot, profile);
  }

  AttentionProfile profile{};
  std::uint64_t generation{};
  std::size_t apply_count{};
};

[[nodiscard]] ConfigurationRegistry registry() {
  ConfigurationRegistry result;
  CHECK_EQ(result.register_setting(kBrightness), ConfigurationRegistryStatus::ok);
  return result;
}

void rewrite_schema(ConfigurationBlob& blob, const std::uint16_t schema) noexcept {
  blob.bytes[4] = static_cast<std::uint8_t>(schema);
  blob.bytes[5] = static_cast<std::uint8_t>(schema >> 8U);
  const std::size_t checksum_offset = blob.size - kConfigurationChecksumEncodedSize;
  const std::uint32_t checksum = crc32_ieee({blob.bytes.data(), checksum_offset});
  for (std::size_t index = 0U; index < kConfigurationChecksumEncodedSize; ++index) {
    blob.bytes[checksum_offset + index] =
        static_cast<std::uint8_t>(checksum >> static_cast<unsigned>(index * 8U));
  }
}

}  // namespace

TEST_CASE("factory attention profile has one stable round-trip encoding") {
  CHECK_EQ(validate_attention_profile(kFactoryAttentionProfile), AttentionProfileStatus::ok);
  CHECK(attention_profile_is_factory(kFactoryAttentionProfile));
  std::array<std::uint8_t, kEncodedAttentionProfileSize> encoded{};
  CHECK_EQ(encode_attention_profile(kFactoryAttentionProfile, encoded), AttentionProfileStatus::ok);
  AttentionProfile decoded{};
  CHECK_EQ(decode_attention_profile(encoded, decoded), AttentionProfileStatus::ok);
  CHECK_EQ(decoded, kFactoryAttentionProfile);
  CHECK_EQ(encoded.size(), 197U);

  CHECK_EQ(decode_attention_profile(
               std::span<const std::uint8_t>{encoded}.first(encoded.size() - 1U), decoded),
           AttentionProfileStatus::invalid_size);
  encoded.front() = static_cast<std::uint8_t>(kAttentionFactoryProfileVersion + 1U);
  CHECK_EQ(decode_attention_profile(encoded, decoded), AttentionProfileStatus::unsupported_version);
}

TEST_CASE("attention profile accepts one coherent override of every configurable group") {
  AttentionProfile candidate{
      .carbon_dioxide = {.good_upper = 700.0F, .fair_upper = 900.0F, .poor_upper = 1'400.0F},
      .tvoc = {.good_upper = 150U, .fair_upper = 500U, .poor_upper = 1'800U},
      .voc_index = {.good_upper = 140U, .fair_upper = 240U, .poor_upper = 390U},
      .nox_index = {.good_upper = 15U, .fair_upper = 140U, .poor_upper = 290U},
      .pm2_5 = {.good_upper = 10.0F, .fair_upper = 30.0F, .poor_upper = 45.0F},
      .pm10 = {.good_upper = 35.0F, .fair_upper = 65.0F, .poor_upper = 90.0F},
      .formaldehyde = {.good_upper = 30.0F, .fair_upper = 70.0F, .poor_upper = 95.0F},
      .temperature = {.low_very_poor_upper = 10.0F,
                      .low_poor_upper = 15.0F,
                      .low_fair_upper = 17.0F,
                      .good_upper = 23.0F,
                      .high_fair_upper = 26.0F,
                      .high_poor_upper = 29.0F},
      .relative_humidity = {.low_very_poor_upper = 15.0F,
                            .low_poor_upper = 22.0F,
                            .low_fair_upper = 28.0F,
                            .good_upper = 48.0F,
                            .high_fair_upper = 58.0F,
                            .high_poor_upper = 68.0F},
      .recovery_margin = {.carbon_dioxide = 25.0F,
                          .pm2_5 = 1.0F,
                          .pm10 = 2.0F,
                          .formaldehyde = 5.0F,
                          .tvoc = 25.0F,
                          .temperature = 0.25F,
                          .relative_humidity = 2.0F,
                          .voc_index = 5.0F,
                          .nox_index = 2.0F},
      .particulate_window_seconds = 60U,
      .worsening_dwell_seconds = 0U,
      .recovery_dwell_seconds = kMaximumAttentionDwellSeconds,
      .factor_order = {FactorId::temperature_low, FactorId::temperature_high,
                       FactorId::humidity_low, FactorId::humidity_high, FactorId::tvoc,
                       FactorId::voc_index, FactorId::nox_index, FactorId::carbon_dioxide,
                       FactorId::formaldehyde, FactorId::pm10, FactorId::pm2_5},
      .factor_actions = {},
  };
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::ok);
  std::array<std::uint8_t, kEncodedAttentionProfileSize> encoded{};
  CHECK_EQ(encode_attention_profile(candidate, encoded), AttentionProfileStatus::ok);
  AttentionProfile decoded{};
  CHECK_EQ(decode_attention_profile(encoded, decoded), AttentionProfileStatus::ok);
  CHECK_EQ(decoded, candidate);
}

TEST_CASE("attention profile rejects every incoherent cross-field family") {
  AttentionProfile candidate = kFactoryAttentionProfile;
  candidate.carbon_dioxide.fair_upper = candidate.carbon_dioxide.good_upper;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_thresholds);

  candidate = kFactoryAttentionProfile;
  candidate.particulate_window_seconds = 120U;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_window);

  candidate = kFactoryAttentionProfile;
  candidate.recovery_dwell_seconds = kMaximumAttentionDwellSeconds + 1U;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_dwell);

  candidate = kFactoryAttentionProfile;
  candidate.recovery_margin.pm2_5 = 15.0F;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_recovery_margin);

  candidate = kFactoryAttentionProfile;
  candidate.formaldehyde.poor_upper = 2'000.1F;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_thresholds);

  candidate = kFactoryAttentionProfile;
  candidate.factor_order[1] = candidate.factor_order[0];
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_factor_order);

  candidate = kFactoryAttentionProfile;
  candidate.factor_actions[attention_factor_index(FactorId::carbon_dioxide)] = ActionId::warm_room;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_action_mapping);

  candidate.factor_actions[attention_factor_index(FactorId::carbon_dioxide)] = ActionId::none;
  CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::ok);
}

TEST_CASE("DEC-173 index profiles reject unreachable bands and incompatible recovery margins") {
  for (const bool nox : {false, true}) {
    AttentionProfile candidate = kFactoryAttentionProfile;
    auto& bands = nox ? candidate.nox_index : candidate.voc_index;
    auto& margin = nox ? candidate.recovery_margin.nox_index : candidate.recovery_margin.voc_index;
    bands.good_upper = 0U;
    CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_thresholds);
    bands.good_upper = 1U;
    CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::ok);
    margin = 0.5F;
    CHECK_EQ(validate_attention_profile(candidate),
             AttentionProfileStatus::invalid_recovery_margin);
    margin = 0.0F;
    bands.poor_upper = 500U;
    CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::invalid_thresholds);
    bands.poor_upper = 499U;
    CHECK_EQ(validate_attention_profile(candidate), AttentionProfileStatus::ok);
  }
}

TEST_CASE("attention profile is one expert structured configuration setting") {
  ConfigurationRegistry settings;
  CHECK_EQ(register_attention_configuration(settings), ConfigurationRegistryStatus::ok);
  CHECK_EQ(settings.descriptors().size(), 1U);
  const SettingDescriptor& descriptor = settings.descriptors().front();
  CHECK_EQ(descriptor.id, SettingId::evaluator_attention_profile);
  CHECK_EQ(descriptor.type, SettingValueType::structured);
  CHECK_EQ(descriptor.disclosure, SettingDisclosure::expert);
  CHECK_EQ(descriptor.mutability, SettingMutability::live);
  CHECK_EQ(descriptor.default_value.size(), kEncodedAttentionProfileSize);

  ConfigurationSnapshot defaults{};
  CHECK_EQ(settings.defaults(defaults), ConfigurationValidationStatus::ok);
  AttentionProfile profile{};
  CHECK(read_attention_profile(defaults, profile));
  CHECK_EQ(profile, kFactoryAttentionProfile);
}

TEST_CASE("attention profile persists reloads and restores exact factory bytes") {
  ConfigurationRegistry settings;
  CHECK_EQ(register_attention_configuration(settings), ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  AttentionProfileApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);
  CHECK_EQ(applier.profile, kFactoryAttentionProfile);
  CHECK_EQ(applier.generation, 1U);

  AttentionProfile custom = kFactoryAttentionProfile;
  custom.carbon_dioxide = {.good_upper = 900.0F, .fair_upper = 1'100.0F, .poor_upper = 1'600.0F};
  custom.recovery_margin.carbon_dioxide = 25.0F;
  std::array<std::uint8_t, kEncodedAttentionProfileSize> custom_bytes{};
  CHECK_EQ(encode_attention_profile(custom, custom_bytes), AttentionProfileStatus::ok);
  const SettingUpdate custom_update{.id = SettingId::evaluator_attention_profile,
                                    .value = custom_bytes};
  CHECK_EQ(service.update({&custom_update, 1U}), ConfigurationTransactionStatus::applied);
  CHECK_EQ(applier.profile, custom);
  CHECK_EQ(applier.generation, 2U);

  ConfigurationRepository reloaded_repository(settings, storage);
  AttentionProfileApplier reloaded_applier;
  ConfigurationService reloaded(settings, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(reloaded_applier.profile, custom);
  CHECK_EQ(reloaded_applier.generation, 2U);

  std::array<std::uint8_t, kEncodedAttentionProfileSize> factory_bytes{};
  CHECK_EQ(encode_attention_profile(kFactoryAttentionProfile, factory_bytes),
           AttentionProfileStatus::ok);
  const SettingUpdate restore{.id = SettingId::evaluator_attention_profile, .value = factory_bytes};
  const auto writes = storage.write_count;
  const auto saved = storage.bytes;
  const auto reject = [&](std::span<const std::uint8_t> bytes) {
    const SettingUpdate update{.id = restore.id, .value = bytes};
    CHECK_EQ(reloaded.update({&update, 1}), ConfigurationTransactionStatus::invalid_update);
    CHECK_EQ(reloaded_applier.apply_count, 1U);
    CHECK_EQ(storage.write_count, writes);
  };
  reject(std::span{factory_bytes}.first(factory_bytes.size() - 1));
  std::array<std::uint8_t, kEncodedAttentionProfileSize + 1> oversized{};
  std::ranges::copy(factory_bytes, oversized.begin());
  reject(oversized);
  // The encoded version byte is followed by three CO2 thresholds. Make good > fair.
  auto crossing = factory_bytes;
  std::copy_n(factory_bytes.begin() + 9, 4, crossing.begin() + 1);
  AttentionProfile decoded{};
  CHECK_EQ(decode_attention_profile(crossing, decoded), AttentionProfileStatus::invalid_thresholds);
  reject(crossing);

  storage.fail_writes = true;
  CHECK_EQ(reloaded.update({&restore, 1}),
           ConfigurationTransactionStatus::persistence_failed_rolled_back);
  CHECK_EQ(storage.bytes, saved);
  CHECK_EQ(reloaded_applier.profile, custom);
  CHECK_EQ(reloaded_applier.generation, 2U);
  storage.fail_writes = false;
  CHECK_EQ(reloaded.update({&restore, 1U}), ConfigurationTransactionStatus::applied);
  CHECK_EQ(reloaded_applier.profile, kFactoryAttentionProfile);
  CHECK_EQ(reloaded_applier.generation, 3U);
  ConfigurationRepository restored_repository(settings, storage);
  AttentionProfileApplier restored_applier;
  ConfigurationService restored(settings, restored_repository, restored_applier);
  CHECK_EQ(restored.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(restored_applier.profile, kFactoryAttentionProfile);
  CHECK_EQ(restored_applier.generation, 3U);
}

TEST_CASE("configuration registry owns exact bounded descriptor validation") {
  ConfigurationRegistry settings;
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::ok);
  CHECK_EQ(settings.register_setting(kBrightness), ConfigurationRegistryStatus::duplicate_id);

  ConfigurationSnapshot defaults;
  CHECK_EQ(settings.defaults(defaults), ConfigurationValidationStatus::ok);
  CHECK_EQ(defaults.entries.size(), 1U);
  const std::span<const std::uint8_t> default_value = defaults.value(defaults.entries[0]);
  CHECK_EQ(default_value.size(), 1U);
  CHECK_EQ(default_value.front(), kHigh.front());
  CHECK_EQ(settings.validate(defaults), ConfigurationValidationStatus::ok);

  ConfigurationSnapshot invalid;
  CHECK(invalid.append(SettingId::brightness_level, SettingValueType::enumerated_u8,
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
  CHECK_EQ(decoded_value.front(), kHigh.front());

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

  const SettingUpdate update{.id = SettingId::brightness_level, .value = kLow};
  CHECK_EQ(service.update({&update, 1U}), ConfigurationTransactionStatus::applied);
  CHECK_EQ(applier.value, 1U);
  CHECK_EQ(storage.write_count, 2U);
  CHECK_EQ(service.current()->generation, 2U);
  CHECK_EQ(applier.activated_generation, 2U);
  CHECK_EQ(applier.activation_count, 2U);

  ConfigurationRepository reloaded_repository(settings, storage);
  FakeApplier reloaded_applier;
  ConfigurationService reloaded(settings, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(reloaded_applier.value, 1U);
  CHECK_EQ(storage.write_count, 2U);
}

TEST_CASE("an unsupported schema is incompatible and is not rewritten") {
  ConfigurationRegistry settings = registry();
  ConfigurationSnapshot unsupported_snapshot;
  CHECK_EQ(settings.defaults(unsupported_snapshot), ConfigurationValidationStatus::ok);
  unsupported_snapshot.generation = 7U;
  ConfigurationBlob unsupported_blob;
  CHECK_EQ(encode_configuration(unsupported_snapshot, unsupported_blob),
           ConfigurationCodecStatus::ok);
  rewrite_schema(unsupported_blob, kConfigurationSchemaVersion + 1U);

  FakeConfigurationStorage storage;
  CHECK_EQ(storage.write({unsupported_blob.bytes.data(), unsupported_blob.size}).status,
           ConfigurationStorageStatus::ok);
  storage.write_count = 0U;

  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_safe_defaults);
  CHECK_EQ(repository.load_status(), ConfigurationLoadStatus::incompatible);
  CHECK_FALSE(service.writable());
  const SettingUpdate update{.id = SettingId::brightness_level, .value = kMedium};
  CHECK_EQ(service.update({&update, 1U}),
           ConfigurationTransactionStatus::persistence_outcome_unknown);
  CHECK_EQ(repository.commit(unsupported_snapshot), ConfigurationCommitStatus::storage_error);
  CHECK_EQ(applier.apply_count, 1U);
  CHECK_EQ(applier.value, kHigh.front());
  CHECK_EQ(storage.write_count, 0U);
}

TEST_CASE("configuration transaction rejects invalid input before apply or persistence") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  const SettingUpdate invalid{.id = SettingId::brightness_level, .value = kInvalidBrightness};
  CHECK_EQ(service.update({&invalid, 1U}), ConfigurationTransactionStatus::invalid_update);
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(applier.apply_count, 1U);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("TEST-022: failed settings updates reopen one complete generation") {
  ConfigurationRegistry settings = registry();
  auto night = kBrightness;
  night.id = SettingId::brightness_night_level;
  night.key = "brightness.night";
  night.default_value = kLow;
  CHECK_EQ(settings.register_setting(night), ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  const std::array updates{SettingUpdate{.id = kBrightness.id, .value = kMedium},
                           SettingUpdate{.id = night.id, .value = kHigh}};
  bool persisted = false;
  SUBCASE("write rejected before programming") {
    storage.fail_writes = true;
    CHECK_EQ(service.update(updates),
             ConfigurationTransactionStatus::persistence_failed_rolled_back);
  }
  SUBCASE("late error after programming blocks another write until reload") {
    persisted = true;
    storage.write_uncertain = true;
    CHECK_EQ(service.update(updates), ConfigurationTransactionStatus::persistence_outcome_unknown);
    const auto apply_count = applier.apply_count;
    CHECK_EQ(service.update(updates), ConfigurationTransactionStatus::persistence_outcome_unknown);
    CHECK_EQ(applier.apply_count, apply_count);
  }
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(applier.activation_count, 1U);
  std::uint8_t night_level{};
  CHECK(service.current() != nullptr);
  if (service.current() == nullptr) {
    return;
  }
  CHECK_EQ(service.current()->generation, 1U);
  CHECK(read_configuration_u8(*service.current(), night.id, night_level));
  CHECK_EQ(night_level, kLow[0]);

  storage.fail_writes = false;
  storage.write_uncertain = false;
  ConfigurationRepository reloaded_repository(settings, storage);
  FakeApplier reloaded_applier;
  ConfigurationService reloaded(settings, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(storage.write_count, 2U);
  CHECK(reloaded.current() != nullptr);
  if (reloaded.current() != nullptr) {
    CHECK_EQ(reloaded.current()->generation, persisted ? 2U : 1U);
    CHECK_EQ(reloaded_applier.value, persisted ? kMedium[0] : kHigh[0]);
    CHECK(read_configuration_u8(*reloaded.current(), night.id, night_level));
    CHECK_EQ(night_level, persisted ? kHigh[0] : kLow[0]);
  }
}

TEST_CASE("unreadable configuration uses validated safe defaults without claiming persistence") {
  ConfigurationRegistry settings = registry();
  FakeConfigurationStorage storage;
  ConfigurationRepository first(settings, storage);
  FakeApplier initial;
  ConfigurationService original(settings, first, initial);
  CHECK_EQ(original.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);
  const SettingUpdate update{.id = SettingId::brightness_level, .value = kMedium};
  CHECK_EQ(original.update({&update, 1U}), ConfigurationTransactionStatus::applied);
  storage.write_count = 0U;
  storage.fail_reads = true;
  ConfigurationRepository repository(settings, storage);
  FakeApplier applier;
  ConfigurationService service(settings, repository, applier);

  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_safe_defaults);
  CHECK_EQ(applier.value, 3U);
  CHECK_EQ(storage.write_count, 0U);
  CHECK(service.current() != nullptr);
  CHECK_EQ(service.current()->generation, 0U);
  storage.fail_reads = false;
  CHECK_EQ(service.update({&update, 1U}),
           ConfigurationTransactionStatus::persistence_outcome_unknown);
  CHECK_EQ(storage.write_count, 0U);
  ConfigurationRepository after(settings, storage);
  CHECK_EQ(after.load(), ConfigurationLoadStatus::valid);
  if (after.current() != nullptr) {
    CHECK_EQ(after.current()->generation, 2U);
  }
}
