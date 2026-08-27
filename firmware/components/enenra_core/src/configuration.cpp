#include "enenra/core/configuration.h"

#include <algorithm>
#include <array>
#include <limits>

#include "enenra/core/crc32.h"

namespace enenra::core {
namespace {

constexpr std::array<std::uint8_t, 4> kConfigurationMagic{'E', 'N', 'C', 'F'};
constexpr std::array<SettingId, 5> kSchema4Additions{
    SettingId::weather_enabled, SettingId::weather_latitude, SettingId::weather_longitude,
    SettingId::weather_location_label, SettingId::weather_refresh_interval};

void secure_zero(const std::span<std::uint8_t> bytes) noexcept {
  volatile std::uint8_t* current = bytes.data();
  for (std::size_t index = 0U; index < bytes.size(); ++index) {
    current[index] = 0U;
  }
}

class BlobWriter final {
 public:
  explicit BlobWriter(ConfigurationBlob& blob) noexcept : blob_(&blob) {
    secure_zero(blob_->bytes);
    blob_->size = 0U;
  }

  [[nodiscard]] bool write_u8(const std::uint8_t value) noexcept {
    return write_bytes({&value, 1U});
  }
  [[nodiscard]] bool write_u16(const std::uint16_t value) noexcept {
    const std::array<std::uint8_t, 2> bytes{static_cast<std::uint8_t>(value),
                                            static_cast<std::uint8_t>(value >> 8U)};
    return write_bytes(bytes);
  }
  [[nodiscard]] bool write_u32(const std::uint32_t value) noexcept {
    const std::array<std::uint8_t, 4> bytes{
        static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8U),
        static_cast<std::uint8_t>(value >> 16U), static_cast<std::uint8_t>(value >> 24U)};
    return write_bytes(bytes);
  }
  [[nodiscard]] bool write_u64(const std::uint64_t value) noexcept {
    for (std::uint8_t shift = 0U; shift < 64U; shift += 8U) {
      if (!write_u8(static_cast<std::uint8_t>(value >> shift))) {
        return false;
      }
    }
    return true;
  }
  [[nodiscard]] bool write_bytes(const std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() > blob_->bytes.size() - blob_->size) {
      return false;
    }
    std::copy(bytes.begin(), bytes.end(), blob_->bytes.begin() + blob_->size);
    blob_->size += bytes.size();
    return true;
  }

 private:
  ConfigurationBlob* blob_{};
};

class BlobReader final {
 public:
  explicit BlobReader(const std::span<const std::uint8_t> bytes) noexcept : bytes_(bytes) {}

  [[nodiscard]] bool read_u8(std::uint8_t& value) noexcept {
    if (position_ >= bytes_.size()) {
      return false;
    }
    value = bytes_[position_++];
    return true;
  }
  [[nodiscard]] bool read_u16(std::uint16_t& value) noexcept {
    std::uint8_t low{};
    std::uint8_t high{};
    if (!read_u8(low) || !read_u8(high)) {
      return false;
    }
    value = static_cast<std::uint16_t>(low) | static_cast<std::uint16_t>(high) << 8U;
    return true;
  }
  [[nodiscard]] bool read_u32(std::uint32_t& value) noexcept {
    value = 0U;
    for (std::uint8_t shift = 0U; shift < 32U; shift += 8U) {
      std::uint8_t byte{};
      if (!read_u8(byte)) {
        return false;
      }
      value |= static_cast<std::uint32_t>(byte) << shift;
    }
    return true;
  }
  [[nodiscard]] bool read_u64(std::uint64_t& value) noexcept {
    value = 0U;
    for (std::uint8_t shift = 0U; shift < 64U; shift += 8U) {
      std::uint8_t byte{};
      if (!read_u8(byte)) {
        return false;
      }
      value |= static_cast<std::uint64_t>(byte) << shift;
    }
    return true;
  }
  [[nodiscard]] bool read_bytes(const std::span<std::uint8_t> output) noexcept {
    if (output.size() > bytes_.size() - position_) {
      return false;
    }
    const std::span<const std::uint8_t> source = bytes_.subspan(position_, output.size());
    std::copy(source.begin(), source.end(), output.begin());
    position_ += output.size();
    return true;
  }
  [[nodiscard]] std::span<const std::uint8_t> read_view(const std::size_t size) noexcept {
    if (size > bytes_.size() - position_) {
      return {};
    }
    const std::span<const std::uint8_t> result = bytes_.subspan(position_, size);
    position_ += size;
    return result;
  }
  [[nodiscard]] std::size_t position() const noexcept { return position_; }

 private:
  std::span<const std::uint8_t> bytes_;
  std::size_t position_{};
};

[[nodiscard]] std::uint32_t stored_crc(const std::span<const std::uint8_t> bytes) noexcept {
  const std::size_t offset = bytes.size() - kConfigurationChecksumEncodedSize;
  return static_cast<std::uint32_t>(bytes[offset]) |
         static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U |
         static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U |
         static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U;
}

[[nodiscard]] bool valid_enumerated_descriptor(const SettingDescriptor& descriptor) noexcept {
  if (descriptor.minimum_size != 1U || descriptor.maximum_size != 1U ||
      descriptor.default_value.size() != 1U || descriptor.allowed_values.empty()) {
    return false;
  }
  bool contains_default = false;
  for (std::size_t index = 0U; index < descriptor.allowed_values.size(); ++index) {
    const SettingOption& option = descriptor.allowed_values[index];
    if (option.token.empty()) {
      return false;
    }
    contains_default = contains_default || option.value == descriptor.default_value.front();
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (descriptor.allowed_values[prior].value == option.value ||
          descriptor.allowed_values[prior].token == option.token) {
        return false;
      }
    }
  }
  return contains_default;
}

[[nodiscard]] bool valid_descriptor(const SettingDescriptor& descriptor) noexcept {
  if (static_cast<std::uint16_t>(descriptor.id) == 0U || descriptor.key.empty() ||
      descriptor.minimum_size > descriptor.default_value.size() ||
      descriptor.default_value.size() > descriptor.maximum_size ||
      descriptor.maximum_size > kConfigurationValueCapacity) {
    return false;
  }
  if (descriptor.type == SettingValueType::enumerated_u8) {
    if (!valid_enumerated_descriptor(descriptor)) {
      return false;
    }
  } else if (!descriptor.allowed_values.empty()) {
    return false;
  }
  if (descriptor.type == SettingValueType::boolean &&
      (descriptor.minimum_size != 1U || descriptor.maximum_size != 1U ||
       descriptor.default_value.size() != 1U || descriptor.default_value.front() > 1U)) {
    return false;
  }
  return descriptor.value_validator == nullptr ||
         descriptor.value_validator(descriptor.default_value);
}

[[nodiscard]] bool valid_value(const SettingDescriptor& descriptor, const SettingValueType type,
                               const std::span<const std::uint8_t> value) noexcept {
  if (type != descriptor.type || value.size() < descriptor.minimum_size ||
      value.size() > descriptor.maximum_size) {
    return false;
  }
  if (type == SettingValueType::enumerated_u8 &&
      !std::any_of(
          descriptor.allowed_values.begin(), descriptor.allowed_values.end(),
          [value](const SettingOption& option) { return option.value == value.front(); })) {
    return false;
  }
  if (type == SettingValueType::boolean && (value.size() != 1U || value.front() > 1U)) {
    return false;
  }
  return descriptor.value_validator == nullptr || descriptor.value_validator(value);
}

}  // namespace

void ConfigurationSnapshot::clear() noexcept {
  generation = 0U;
  entries.clear();
  secure_zero(values);
  value_size = 0U;
}

bool ConfigurationSnapshot::append(const SettingId id, const SettingValueType type,
                                   const std::span<const std::uint8_t> value) noexcept {
  if (value.size() > values.size() - value_size || value.size() > 0xFFFFU) {
    return false;
  }
  const ConfigurationEntry entry{
      .id = id,
      .type = type,
      .value_offset = value_size,
      .value_size = static_cast<std::uint16_t>(value.size()),
  };
  if (!entries.push_back(entry)) {
    return false;
  }
  std::copy(value.begin(), value.end(), values.begin() + value_size);
  value_size = static_cast<std::uint16_t>(value_size + value.size());
  return true;
}

std::span<const std::uint8_t> ConfigurationSnapshot::value(
    const ConfigurationEntry& entry) const noexcept {
  const std::size_t end = static_cast<std::size_t>(entry.value_offset) + entry.value_size;
  if (end > value_size) {
    return {};
  }
  return {values.data() + entry.value_offset, entry.value_size};
}

ConfigurationRegistryStatus ConfigurationRegistry::register_setting(
    const SettingDescriptor& descriptor) noexcept {
  if (!valid_descriptor(descriptor)) {
    return ConfigurationRegistryStatus::invalid_descriptor;
  }
  for (const SettingDescriptor& current : descriptors_.values()) {
    if (current.id == descriptor.id) {
      return ConfigurationRegistryStatus::duplicate_id;
    }
    if (current.key == descriptor.key) {
      return ConfigurationRegistryStatus::duplicate_key;
    }
  }
  return descriptors_.push_back(descriptor) ? ConfigurationRegistryStatus::ok
                                            : ConfigurationRegistryStatus::capacity_exceeded;
}

ConfigurationRegistryStatus ConfigurationRegistry::register_cross_validator(
    const ConfigurationCrossValidator validator) noexcept {
  if (validator == nullptr) {
    return ConfigurationRegistryStatus::invalid_validator;
  }
  for (const ConfigurationCrossValidator current : cross_validators_.values()) {
    if (current == validator) {
      return ConfigurationRegistryStatus::duplicate_validator;
    }
  }
  return cross_validators_.push_back(validator) ? ConfigurationRegistryStatus::ok
                                                : ConfigurationRegistryStatus::capacity_exceeded;
}

const SettingDescriptor* ConfigurationRegistry::find(const SettingId id) const noexcept {
  for (const SettingDescriptor& descriptor : descriptors_.values()) {
    if (descriptor.id == id) {
      return &descriptor;
    }
  }
  return nullptr;
}

ConfigurationValidationStatus ConfigurationRegistry::defaults(
    ConfigurationSnapshot& output) const noexcept {
  output.clear();
  for (const SettingDescriptor& descriptor : descriptors_.values()) {
    if (!output.append(descriptor.id, descriptor.type, descriptor.default_value)) {
      return ConfigurationValidationStatus::capacity_exceeded;
    }
  }
  return ConfigurationValidationStatus::ok;
}

ConfigurationValidationStatus ConfigurationRegistry::validate(
    const ConfigurationSnapshot& snapshot) const noexcept {
  if (snapshot.entries.size() != descriptors_.size()) {
    return snapshot.entries.size() < descriptors_.size()
               ? ConfigurationValidationStatus::missing_setting
               : ConfigurationValidationStatus::unknown_setting;
  }
  for (std::size_t index = 0U; index < snapshot.entries.size(); ++index) {
    const ConfigurationEntry& entry = snapshot.entries[index];
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (snapshot.entries[prior].id == entry.id) {
        return ConfigurationValidationStatus::duplicate_setting;
      }
    }
    const SettingDescriptor* const descriptor = find(entry.id);
    if (descriptor == nullptr) {
      return ConfigurationValidationStatus::unknown_setting;
    }
    if (!valid_value(*descriptor, entry.type, snapshot.value(entry))) {
      return ConfigurationValidationStatus::invalid_value;
    }
  }
  for (const ConfigurationCrossValidator validator : cross_validators_.values()) {
    if (!validator(snapshot)) {
      return ConfigurationValidationStatus::invalid_value;
    }
  }
  return ConfigurationValidationStatus::ok;
}

ConfigurationValidationStatus ConfigurationRegistry::migrate_additive(
    const ConfigurationSnapshot& source, const std::span<const SettingId> additions,
    ConfigurationSnapshot& output) const noexcept {
  for (std::size_t index = 0U; index < source.entries.size(); ++index) {
    const ConfigurationEntry& source_entry = source.entries[index];
    if (std::find(additions.begin(), additions.end(), source_entry.id) != additions.end()) {
      return ConfigurationValidationStatus::unknown_setting;
    }
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (source.entries[prior].id == source_entry.id) {
        return ConfigurationValidationStatus::duplicate_setting;
      }
    }
    const SettingDescriptor* const descriptor = find(source_entry.id);
    if (descriptor == nullptr) {
      return ConfigurationValidationStatus::unknown_setting;
    }
    if (!valid_value(*descriptor, source_entry.type, source.value(source_entry))) {
      return ConfigurationValidationStatus::invalid_value;
    }
  }
  output.clear();
  output.generation = source.generation;
  for (const SettingDescriptor& descriptor : descriptors_.values()) {
    const ConfigurationEntry* const source_entry = find_configuration_entry(source, descriptor.id);
    if (source_entry == nullptr &&
        std::find(additions.begin(), additions.end(), descriptor.id) == additions.end()) {
      return ConfigurationValidationStatus::missing_setting;
    }
    const std::span<const std::uint8_t> value =
        source_entry == nullptr ? descriptor.default_value : source.value(*source_entry);
    if (!output.append(descriptor.id, descriptor.type, value)) {
      return ConfigurationValidationStatus::capacity_exceeded;
    }
  }
  return validate(output);
}

const ConfigurationEntry* find_configuration_entry(const ConfigurationSnapshot& snapshot,
                                                   const SettingId id) noexcept {
  for (const ConfigurationEntry& entry : snapshot.entries.values()) {
    if (entry.id == id) {
      return &entry;
    }
  }
  return nullptr;
}

bool read_configuration_u8(const ConfigurationSnapshot& snapshot, const SettingId id,
                           std::uint8_t& output) noexcept {
  const ConfigurationEntry* const entry = find_configuration_entry(snapshot, id);
  if (entry == nullptr) {
    return false;
  }
  const std::span<const std::uint8_t> value = snapshot.value(*entry);
  if (value.size() != 1U) {
    return false;
  }
  output = value.front();
  return true;
}

ConfigurationClientReadResult read_configuration_for_client(const ConfigurationRegistry& registry,
                                                            const ConfigurationSnapshot& snapshot,
                                                            const SettingId id) noexcept {
  const SettingDescriptor* const descriptor = registry.find(id);
  const ConfigurationEntry* const entry = find_configuration_entry(snapshot, id);
  if (descriptor == nullptr || entry == nullptr) {
    return {};
  }
  const std::span<const std::uint8_t> value = snapshot.value(*entry);
  if (entry->type != descriptor->type || entry->value_offset > snapshot.value_size ||
      value.size() != entry->value_size) {
    return {.status = ConfigurationClientReadStatus::invalid_snapshot,
            .type = entry->type,
            .value = {}};
  }
  if (descriptor->sensitivity == SettingSensitivity::secret) {
    return {.status = value.empty() ? ConfigurationClientReadStatus::secret_unconfigured
                                    : ConfigurationClientReadStatus::secret_configured,
            .type = entry->type,
            .value = {}};
  }
  return {.status = ConfigurationClientReadStatus::value, .type = entry->type, .value = value};
}

ConfigurationCodecStatus encode_configuration(const ConfigurationSnapshot& snapshot,
                                              ConfigurationBlob& output) noexcept {
  if (snapshot.entries.size() > kConfigurationSettingCapacity ||
      snapshot.value_size > kConfigurationValueCapacity) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  BlobWriter writer(output);
  if (!writer.write_bytes(kConfigurationMagic) || !writer.write_u16(kConfigurationSchemaVersion) ||
      !writer.write_u16(0U) || !writer.write_u64(snapshot.generation) ||
      !writer.write_u16(static_cast<std::uint16_t>(snapshot.entries.size())) ||
      !writer.write_u16(snapshot.value_size)) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  for (const ConfigurationEntry& entry : snapshot.entries.values()) {
    const std::span<const std::uint8_t> value = snapshot.value(entry);
    if (value.size() != entry.value_size) {
      return ConfigurationCodecStatus::invalid_record;
    }
    if (!writer.write_u16(static_cast<std::uint16_t>(entry.id)) ||
        !writer.write_u8(static_cast<std::uint8_t>(entry.type)) || !writer.write_u8(0U) ||
        !writer.write_u16(entry.value_size) || !writer.write_u16(0U) ||
        !writer.write_bytes(value)) {
      return ConfigurationCodecStatus::capacity_exceeded;
    }
  }
  const std::uint32_t checksum = crc32_ieee({output.bytes.data(), output.size});
  return writer.write_u32(checksum) ? ConfigurationCodecStatus::ok
                                    : ConfigurationCodecStatus::capacity_exceeded;
}

ConfigurationCodecStatus decode_configuration(const std::span<const std::uint8_t> bytes,
                                              ConfigurationSnapshot& output) noexcept {
  if (bytes.size() < kConfigurationHeaderEncodedSize + kConfigurationChecksumEncodedSize ||
      !std::equal(kConfigurationMagic.begin(), kConfigurationMagic.end(), bytes.begin())) {
    return ConfigurationCodecStatus::corrupt;
  }
  if (crc32_ieee(bytes.first(bytes.size() - kConfigurationChecksumEncodedSize)) !=
      stored_crc(bytes)) {
    return ConfigurationCodecStatus::corrupt;
  }
  BlobReader reader(bytes.first(bytes.size() - kConfigurationChecksumEncodedSize));
  std::array<std::uint8_t, 4> magic{};
  std::uint16_t schema{};
  std::uint16_t reserved{};
  std::uint16_t count{};
  std::uint16_t encoded_value_size{};
  output.clear();
  if (!reader.read_bytes(magic) || !reader.read_u16(schema) || !reader.read_u16(reserved) ||
      !reader.read_u64(output.generation) || !reader.read_u16(count) ||
      !reader.read_u16(encoded_value_size) || reserved != 0U) {
    return ConfigurationCodecStatus::corrupt;
  }
  if (schema != kConfigurationSchemaVersion && schema != kPreviousConfigurationSchemaVersion) {
    return ConfigurationCodecStatus::incompatible;
  }
  if (count > kConfigurationSettingCapacity || encoded_value_size > kConfigurationValueCapacity) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  const std::size_t expected_size =
      kConfigurationHeaderEncodedSize +
      (static_cast<std::size_t>(count) * kConfigurationEntryEncodedSize) + encoded_value_size +
      kConfigurationChecksumEncodedSize;
  if (bytes.size() != expected_size) {
    return ConfigurationCodecStatus::corrupt;
  }
  for (std::uint16_t index = 0U; index < count; ++index) {
    std::uint16_t id{};
    std::uint8_t type{};
    std::uint8_t entry_reserved{};
    std::uint16_t value_size{};
    std::uint16_t trailing_reserved{};
    if (!reader.read_u16(id) || !reader.read_u8(type) || !reader.read_u8(entry_reserved) ||
        !reader.read_u16(value_size) || !reader.read_u16(trailing_reserved) ||
        entry_reserved != 0U || trailing_reserved != 0U ||
        type > static_cast<std::uint8_t>(SettingValueType::structured)) {
      return ConfigurationCodecStatus::corrupt;
    }
    const std::span<const std::uint8_t> value = reader.read_view(value_size);
    if (value.size() != value_size) {
      return ConfigurationCodecStatus::corrupt;
    }
    if (!output.append(static_cast<SettingId>(id), static_cast<SettingValueType>(type), value)) {
      return ConfigurationCodecStatus::capacity_exceeded;
    }
  }
  if (output.value_size != encoded_value_size ||
      reader.position() != bytes.size() - kConfigurationChecksumEncodedSize) {
    return ConfigurationCodecStatus::corrupt;
  }
  return schema == kConfigurationSchemaVersion ? ConfigurationCodecStatus::ok
                                               : ConfigurationCodecStatus::migration_required;
}

ConfigurationLoadStatus ConfigurationRepository::load() noexcept {
  scratch_ = {};
  const ConfigurationStorageReadResult read = storage_->read(scratch_.bytes);
  last_storage_detail_ = read.detail;
  if (read.status == ConfigurationStorageStatus::not_found) {
    load_status_ = ConfigurationLoadStatus::absent;
    return load_status_;
  }
  if (read.status != ConfigurationStorageStatus::ok) {
    load_status_ = ConfigurationLoadStatus::storage_error;
    return load_status_;
  }
  if (read.size > scratch_.bytes.size()) {
    load_status_ = ConfigurationLoadStatus::storage_error;
    return load_status_;
  }
  const ConfigurationCodecStatus codec =
      decode_configuration({scratch_.bytes.data(), read.size}, candidate_);
  if (codec == ConfigurationCodecStatus::incompatible) {
    load_status_ = ConfigurationLoadStatus::incompatible;
  } else if (codec != ConfigurationCodecStatus::ok &&
             codec != ConfigurationCodecStatus::migration_required) {
    load_status_ = ConfigurationLoadStatus::corrupt;
  } else if (codec == ConfigurationCodecStatus::migration_required) {
    if (candidate_.generation == std::numeric_limits<std::uint64_t>::max() ||
        registry_->migrate_additive(candidate_, kSchema4Additions, current_) !=
            ConfigurationValidationStatus::ok) {
      load_status_ = ConfigurationLoadStatus::incompatible;
      return load_status_;
    }
    ++current_.generation;
    if (encode_configuration(current_, scratch_) != ConfigurationCodecStatus::ok) {
      load_status_ = ConfigurationLoadStatus::incompatible;
      return load_status_;
    }
    const ConfigurationStorageResult write =
        storage_->write({scratch_.bytes.data(), scratch_.size});
    last_storage_detail_ = write.detail;
    load_status_ = write.status == ConfigurationStorageStatus::ok
                       ? ConfigurationLoadStatus::migrated
                       : ConfigurationLoadStatus::storage_error;
  } else if (registry_->validate(candidate_) != ConfigurationValidationStatus::ok) {
    load_status_ = ConfigurationLoadStatus::invalid;
  } else {
    current_ = candidate_;
    load_status_ = ConfigurationLoadStatus::valid;
  }
  return load_status_;
}

ConfigurationCommitStatus ConfigurationRepository::commit(
    const ConfigurationSnapshot& candidate) noexcept {
  if (registry_->validate(candidate) != ConfigurationValidationStatus::ok) {
    return ConfigurationCommitStatus::invalid_candidate;
  }
  const std::uint64_t generation = load_status_ == ConfigurationLoadStatus::valid ||
                                           load_status_ == ConfigurationLoadStatus::migrated
                                       ? current_.generation
                                       : 0U;
  if (generation == std::numeric_limits<std::uint64_t>::max()) {
    return ConfigurationCommitStatus::generation_exhausted;
  }
  candidate_ = candidate;
  candidate_.generation = generation + 1U;
  if (encode_configuration(candidate_, scratch_) != ConfigurationCodecStatus::ok) {
    return ConfigurationCommitStatus::invalid_candidate;
  }
  const ConfigurationStorageResult write = storage_->write({scratch_.bytes.data(), scratch_.size});
  last_storage_detail_ = write.detail;
  if (write.status != ConfigurationStorageStatus::ok) {
    return ConfigurationCommitStatus::storage_error;
  }
  current_ = candidate_;
  load_status_ = ConfigurationLoadStatus::valid;
  return ConfigurationCommitStatus::committed;
}

const ConfigurationSnapshot* ConfigurationRepository::current() const noexcept {
  return load_status_ == ConfigurationLoadStatus::valid ||
                 load_status_ == ConfigurationLoadStatus::migrated
             ? &current_
             : nullptr;
}

ConfigurationInitializeStatus ConfigurationService::initialize() noexcept {
  const ConfigurationLoadStatus load = repository_->load();
  if (load == ConfigurationLoadStatus::valid || load == ConfigurationLoadStatus::migrated) {
    active_ = *repository_->current();
    initialized_ = applier_->apply(active_);
    if (!initialized_) {
      return ConfigurationInitializeStatus::apply_failed;
    }
    return load == ConfigurationLoadStatus::migrated ? ConfigurationInitializeStatus::ready_migrated
                                                     : ConfigurationInitializeStatus::ready_stored;
  }
  if (registry_->defaults(active_) != ConfigurationValidationStatus::ok ||
      !applier_->apply(active_)) {
    return ConfigurationInitializeStatus::apply_failed;
  }
  initialized_ = true;
  if (load != ConfigurationLoadStatus::absent) {
    return ConfigurationInitializeStatus::ready_safe_defaults;
  }
  if (repository_->commit(active_) != ConfigurationCommitStatus::committed) {
    return ConfigurationInitializeStatus::ready_safe_defaults;
  }
  active_ = *repository_->current();
  return ConfigurationInitializeStatus::ready_defaults_persisted;
}

ConfigurationTransactionStatus ConfigurationService::update(
    const std::span<const SettingUpdate> updates) noexcept {
  if (!initialized_ || updates.empty()) {
    return ConfigurationTransactionStatus::invalid_update;
  }
  candidate_.clear();
  candidate_.generation = active_.generation;
  for (std::size_t index = 0U; index < updates.size(); ++index) {
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (updates[prior].id == updates[index].id) {
        return ConfigurationTransactionStatus::invalid_update;
      }
    }
    if (find_configuration_entry(active_, updates[index].id) == nullptr) {
      return ConfigurationTransactionStatus::invalid_update;
    }
  }
  for (const ConfigurationEntry& entry : active_.entries.values()) {
    std::span<const std::uint8_t> value = active_.value(entry);
    for (const SettingUpdate& update : updates) {
      if (update.id == entry.id) {
        value = update.value;
        break;
      }
    }
    if (!candidate_.append(entry.id, entry.type, value)) {
      return ConfigurationTransactionStatus::invalid_update;
    }
  }
  if (registry_->validate(candidate_) != ConfigurationValidationStatus::ok) {
    return ConfigurationTransactionStatus::invalid_update;
  }
  if (!applier_->apply(candidate_)) {
    return ConfigurationTransactionStatus::apply_failed;
  }
  if (repository_->commit(candidate_) != ConfigurationCommitStatus::committed) {
    return applier_->apply(active_) ? ConfigurationTransactionStatus::persistence_failed_rolled_back
                                    : ConfigurationTransactionStatus::rollback_failed;
  }
  active_ = *repository_->current();
  return ConfigurationTransactionStatus::applied;
}

std::string_view to_string(const ConfigurationLoadStatus status) noexcept {
  switch (status) {
    case ConfigurationLoadStatus::not_loaded:
      return "not_loaded";
    case ConfigurationLoadStatus::valid:
      return "valid";
    case ConfigurationLoadStatus::migrated:
      return "migrated";
    case ConfigurationLoadStatus::absent:
      return "absent";
    case ConfigurationLoadStatus::invalid:
      return "invalid";
    case ConfigurationLoadStatus::corrupt:
      return "corrupt";
    case ConfigurationLoadStatus::incompatible:
      return "incompatible";
    case ConfigurationLoadStatus::storage_error:
      return "storage_error";
  }
  return "unknown";
}

std::string_view to_string(const ConfigurationInitializeStatus status) noexcept {
  switch (status) {
    case ConfigurationInitializeStatus::ready_stored:
      return "ready_stored";
    case ConfigurationInitializeStatus::ready_migrated:
      return "ready_migrated";
    case ConfigurationInitializeStatus::ready_defaults_persisted:
      return "ready_defaults_persisted";
    case ConfigurationInitializeStatus::ready_safe_defaults:
      return "ready_safe_defaults";
    case ConfigurationInitializeStatus::apply_failed:
      return "apply_failed";
  }
  return "unknown";
}

}  // namespace enenra::core
