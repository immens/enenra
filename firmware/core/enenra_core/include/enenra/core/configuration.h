#pragma once

/// @file
/// @brief Fixed-capacity runtime-configuration registry and transaction contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"
#include "enenra/core/profile_capacity.h"

namespace enenra::core {

inline constexpr std::uint16_t kConfigurationSchemaVersion = 12;
inline constexpr std::size_t kConfigurationHeaderEncodedSize = 20;
inline constexpr std::size_t kConfigurationEntryEncodedSize = 8;
inline constexpr std::size_t kConfigurationChecksumEncodedSize = 4;
inline constexpr std::size_t kConfigurationBlobCapacity =
    kConfigurationHeaderEncodedSize +
    (kConfigurationSettingCapacity * kConfigurationEntryEncodedSize) + kConfigurationValueCapacity +
    kConfigurationChecksumEncodedSize;

static_assert(kConfigurationValueCapacity <= 0xFFFFU);

// Persisted setting IDs reserve a stable 16-bit namespace independent of the current small
// registry. NOLINTNEXTLINE(performance-enum-size)
enum class SettingId : std::uint16_t {
  brightness_level = 1,
  brightness_mode = 2,
  brightness_day_level = 3,
  brightness_night_level = 4,
  brightness_night_start = 5,
  brightness_night_end = 6,
  network_station_ssid = 100,
  network_station_passphrase = 101,
  network_station_hidden = 102,
  network_station_profile = 103,
  system_time_zone = 200,
  system_location_latitude = 210,
  system_location_longitude = 211,
  // 212 was the retired system location label.
  weather_enabled = 300,
  weather_refresh_interval = 301,
  weather_provider = 302,
  weather_weatherapi_api_key = 303,
  weather_yandex_api_key = 304,
  mqtt_enabled = 400,
  mqtt_broker_host = 401,
  mqtt_broker_port = 402,
  mqtt_username = 403,
  mqtt_password = 404,
  mqtt_publish_interval = 405,
  evaluator_attention_profile = 500,
};

enum class SettingValueType : std::uint8_t {
  enumerated_u8,
  boolean,
  utf8_text,
  structured,
};

enum class SettingMutability : std::uint8_t {
  live,
  restart_required,
};

enum class SettingSensitivity : std::uint8_t {
  non_secret,
  secret,
};

enum class SettingDisclosure : std::uint8_t {
  ordinary,
  expert,
};

struct SettingOption {
  std::uint8_t value{};
  std::string_view token;
};

using SettingValueValidator = bool (*)(std::span<const std::uint8_t>) noexcept;

/// Static component-owned metadata. `key` and `allowed_values` storage shall outlive the registry.
struct SettingDescriptor {
  SettingId id{};
  std::string_view key;
  SettingValueType type{SettingValueType::enumerated_u8};
  std::span<const std::uint8_t> default_value;
  std::uint16_t minimum_size{};
  std::uint16_t maximum_size{};
  std::span<const SettingOption> allowed_values;
  SettingValueValidator value_validator{};
  SettingMutability mutability{SettingMutability::live};
  SettingSensitivity sensitivity{SettingSensitivity::non_secret};
  SettingDisclosure disclosure{SettingDisclosure::ordinary};
};

struct ConfigurationEntry {
  SettingId id{};
  SettingValueType type{SettingValueType::enumerated_u8};
  std::uint16_t value_offset{};
  std::uint16_t value_size{};
  friend constexpr bool operator==(const ConfigurationEntry&, const ConfigurationEntry&) = default;
};

struct ConfigurationSnapshot {
  std::uint64_t generation{};
  BoundedVector<ConfigurationEntry, kConfigurationSettingCapacity> entries{};
  std::array<std::uint8_t, kConfigurationValueCapacity> values{};
  std::uint16_t value_size{};

  void clear() noexcept;
  [[nodiscard]] bool append(SettingId id, SettingValueType type,
                            std::span<const std::uint8_t> value) noexcept;
  [[nodiscard]] std::span<const std::uint8_t> value(const ConfigurationEntry& entry) const noexcept;
};

using ConfigurationCrossValidator = bool (*)(const ConfigurationSnapshot&) noexcept;

enum class ConfigurationRegistryStatus : std::uint8_t {
  ok,
  invalid_descriptor,
  duplicate_id,
  duplicate_key,
  invalid_validator,
  duplicate_validator,
  capacity_exceeded,
};

enum class ConfigurationValidationStatus : std::uint8_t {
  ok,
  invalid_value,
  missing_setting,
  unknown_setting,
  duplicate_setting,
  capacity_exceeded,
};

/// Owns only copied descriptors; descriptor string storage remains component-owned static data.
class ConfigurationRegistry final {
 public:
  [[nodiscard]] ConfigurationRegistryStatus register_setting(
      const SettingDescriptor& descriptor) noexcept;
  [[nodiscard]] ConfigurationRegistryStatus register_cross_validator(
      ConfigurationCrossValidator validator) noexcept;
  [[nodiscard]] const SettingDescriptor* find(SettingId id) const noexcept;
  [[nodiscard]] std::span<const SettingDescriptor> descriptors() const noexcept {
    return descriptors_.values();
  }
  [[nodiscard]] ConfigurationValidationStatus defaults(
      ConfigurationSnapshot& output) const noexcept;
  [[nodiscard]] ConfigurationValidationStatus validate(
      const ConfigurationSnapshot& snapshot) const noexcept;

 private:
  BoundedVector<SettingDescriptor, kConfigurationSettingCapacity> descriptors_{};
  BoundedVector<ConfigurationCrossValidator, kConfigurationSettingCapacity> cross_validators_{};
};

[[nodiscard]] const ConfigurationEntry* find_configuration_entry(
    const ConfigurationSnapshot& snapshot, SettingId id) noexcept;
[[nodiscard]] bool read_configuration_u8(const ConfigurationSnapshot& snapshot, SettingId id,
                                         std::uint8_t& output) noexcept;

enum class ConfigurationClientReadStatus : std::uint8_t {
  value,
  secret_configured,
  secret_unconfigured,
  not_found,
  invalid_snapshot,
};

struct ConfigurationClientReadResult {
  ConfigurationClientReadStatus status{ConfigurationClientReadStatus::not_found};
  SettingValueType type{SettingValueType::enumerated_u8};
  std::span<const std::uint8_t> value;
};

/// Returns a borrowed non-secret value or only configured/unconfigured state for a secret.
[[nodiscard]] ConfigurationClientReadResult read_configuration_for_client(
    const ConfigurationRegistry& registry, const ConfigurationSnapshot& snapshot,
    SettingId id) noexcept;

enum class ConfigurationCodecStatus : std::uint8_t {
  ok,
  invalid_record,
  capacity_exceeded,
  corrupt,
  incompatible,
};

struct ConfigurationBlob {
  std::array<std::uint8_t, kConfigurationBlobCapacity> bytes{};
  std::size_t size{};
};

[[nodiscard]] ConfigurationCodecStatus encode_configuration(const ConfigurationSnapshot& snapshot,
                                                            ConfigurationBlob& output) noexcept;
[[nodiscard]] ConfigurationCodecStatus decode_configuration(std::span<const std::uint8_t> bytes,
                                                            ConfigurationSnapshot& output) noexcept;

enum class ConfigurationStorageStatus : std::uint8_t {
  ok,
  not_found,
  capacity_exceeded,
  io_error,
  write_uncertain,
};

struct ConfigurationStorageReadResult {
  ConfigurationStorageStatus status{ConfigurationStorageStatus::io_error};
  std::size_t size{};
  std::uint32_t detail{};
};

struct ConfigurationStorageResult {
  ConfigurationStorageStatus status{ConfigurationStorageStatus::io_error};
  std::uint32_t detail{};
};

class IConfigurationStorage {
 public:
  virtual ~IConfigurationStorage() = default;
  [[nodiscard]] virtual ConfigurationStorageReadResult read(
      std::span<std::uint8_t> output) noexcept = 0;
  [[nodiscard]] virtual ConfigurationStorageResult write(
      std::span<const std::uint8_t> bytes) noexcept = 0;
};

enum class ConfigurationLoadStatus : std::uint8_t {
  not_loaded,
  valid,
  absent,
  invalid,
  corrupt,
  incompatible,
  storage_error,
};

enum class ConfigurationCommitStatus : std::uint8_t {
  committed,
  invalid_candidate,
  generation_exhausted,
  storage_error,
  write_uncertain,
};

class ConfigurationRepository final {
 public:
  ConfigurationRepository(const ConfigurationRegistry& registry,
                          IConfigurationStorage& storage) noexcept
      : registry_(&registry), storage_(&storage) {}

  [[nodiscard]] ConfigurationLoadStatus load() noexcept;
  [[nodiscard]] ConfigurationCommitStatus commit(const ConfigurationSnapshot& candidate) noexcept;
  [[nodiscard]] const ConfigurationSnapshot* current() const noexcept;
  [[nodiscard]] ConfigurationLoadStatus load_status() const noexcept { return load_status_; }
  [[nodiscard]] std::uint32_t last_storage_detail() const noexcept { return last_storage_detail_; }
  [[nodiscard]] bool writable() const noexcept {
    return !write_uncertain_ && (load_status_ == ConfigurationLoadStatus::valid ||
                                 load_status_ == ConfigurationLoadStatus::absent);
  }

 private:
  const ConfigurationRegistry* registry_{};
  IConfigurationStorage* storage_{};
  ConfigurationSnapshot current_{};
  ConfigurationSnapshot candidate_{};
  ConfigurationBlob scratch_{};
  ConfigurationLoadStatus load_status_{ConfigurationLoadStatus::not_loaded};
  std::uint32_t last_storage_detail_{};
  bool write_uncertain_{};
};

class IConfigurationApplier {
 public:
  virtual ~IConfigurationApplier() = default;
  /// Publish irreversible effects only for the selected generation. Null discards staged data.
  virtual void finish(const ConfigurationSnapshot* /*selected*/) noexcept {}
  /// Validate and apply reversible changes. A failed commit calls apply with the old snapshot.
  [[nodiscard]] virtual bool apply(const ConfigurationSnapshot& snapshot) noexcept = 0;
};

struct SettingUpdate {
  SettingId id{};
  std::span<const std::uint8_t> value;
};

enum class ConfigurationInitializeStatus : std::uint8_t {
  ready_stored,
  ready_defaults_persisted,
  ready_safe_defaults,
  apply_failed,
};

enum class ConfigurationTransactionStatus : std::uint8_t {
  applied,
  invalid_update,
  apply_failed,
  persistence_failed_rolled_back,
  persistence_outcome_unknown,
  rollback_failed,
};

[[nodiscard]] std::string_view to_string(ConfigurationLoadStatus status) noexcept;
[[nodiscard]] std::string_view to_string(ConfigurationInitializeStatus status) noexcept;

/// Stages reversible changes before persistence and activates the authoritative generation.
class ConfigurationService final {
 public:
  ConfigurationService(const ConfigurationRegistry& registry, ConfigurationRepository& repository,
                       IConfigurationApplier& applier) noexcept
      : registry_(&registry), repository_(&repository), applier_(&applier) {}

  [[nodiscard]] bool writable() const noexcept { return initialized_ && repository_->writable(); }
  [[nodiscard]] ConfigurationInitializeStatus initialize() noexcept;
  [[nodiscard]] ConfigurationTransactionStatus update(
      std::span<const SettingUpdate> updates) noexcept;
  [[nodiscard]] const ConfigurationSnapshot* current() const noexcept {
    return initialized_ ? &active_ : nullptr;
  }

 private:
  const ConfigurationRegistry* registry_{};
  ConfigurationRepository* repository_{};
  IConfigurationApplier* applier_{};
  ConfigurationSnapshot active_{};
  ConfigurationSnapshot candidate_{};
  bool initialized_{};
};

}  // namespace enenra::core
