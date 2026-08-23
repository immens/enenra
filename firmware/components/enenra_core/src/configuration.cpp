#include "enenra/core/configuration.h"

#include <algorithm>
#include <array>
#include <limits>

namespace enenra::core {
namespace {

constexpr std::array<std::uint8_t, 4> kConfigurationMagic{'E', 'N', 'C', 'F'};

class BlobWriter final {
 public:
  explicit BlobWriter(ConfigurationBlob& blob) noexcept : blob_(&blob) { blob_->size = 0U; }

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
  [[nodiscard]] std::size_t position() const noexcept { return position_; }

 private:
  std::span<const std::uint8_t> bytes_;
  std::size_t position_{};
};

[[nodiscard]] std::uint32_t record_crc32(const std::span<const std::uint8_t> bytes) noexcept {
  std::uint32_t crc = 0xFFFF'FFFFU;
  for (const std::uint8_t byte : bytes) {
    crc ^= byte;
    for (std::uint8_t bit = 0U; bit < 8U; ++bit) {
      const std::uint32_t mask = 0U - (crc & 1U);
      crc = (crc >> 1U) ^ (0xEDB8'8320U & mask);
    }
  }
  return ~crc;
}

[[nodiscard]] std::uint32_t stored_crc(const std::span<const std::uint8_t> bytes) noexcept {
  const std::size_t offset = bytes.size() - kConfigurationChecksumEncodedSize;
  return static_cast<std::uint32_t>(bytes[offset]) |
         static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U |
         static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U |
         static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U;
}

[[nodiscard]] bool valid_descriptor(const SettingDescriptor& descriptor) noexcept {
  if (static_cast<std::uint16_t>(descriptor.id) == 0U || descriptor.key.empty() ||
      descriptor.minimum.scalar > descriptor.default_value.scalar ||
      descriptor.default_value.scalar > descriptor.maximum.scalar ||
      descriptor.maximum.scalar > std::numeric_limits<std::uint8_t>::max() ||
      descriptor.allowed_values.empty()) {
    return false;
  }
  bool contains_default = false;
  for (std::size_t index = 0U; index < descriptor.allowed_values.size(); ++index) {
    const SettingOption& option = descriptor.allowed_values[index];
    if (option.token.empty() || option.value.scalar < descriptor.minimum.scalar ||
        option.value.scalar > descriptor.maximum.scalar) {
      return false;
    }
    contains_default = contains_default || option.value == descriptor.default_value;
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (descriptor.allowed_values[prior].value == option.value ||
          descriptor.allowed_values[prior].token == option.token) {
        return false;
      }
    }
  }
  return contains_default;
}

[[nodiscard]] bool valid_value(const SettingDescriptor& descriptor,
                               const ConfigurationEntry& entry) noexcept {
  if (entry.type != descriptor.type) {
    return false;
  }
  return std::any_of(descriptor.allowed_values.begin(), descriptor.allowed_values.end(),
                     [&entry](const SettingOption& option) { return option.value == entry.value; });
}

}  // namespace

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
  output = {};
  for (const SettingDescriptor& descriptor : descriptors_.values()) {
    if (!output.entries.push_back(
            {.id = descriptor.id, .type = descriptor.type, .value = descriptor.default_value})) {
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
    if (!valid_value(*descriptor, entry)) {
      return ConfigurationValidationStatus::invalid_value;
    }
  }
  return ConfigurationValidationStatus::ok;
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

ConfigurationCodecStatus encode_configuration(const ConfigurationSnapshot& snapshot,
                                              ConfigurationBlob& output) noexcept {
  if (snapshot.entries.size() > kConfigurationSettingCapacity) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  BlobWriter writer(output);
  if (!writer.write_bytes(kConfigurationMagic) || !writer.write_u16(kConfigurationSchemaVersion) ||
      !writer.write_u16(0U) || !writer.write_u64(snapshot.generation) ||
      !writer.write_u16(static_cast<std::uint16_t>(snapshot.entries.size())) ||
      !writer.write_u16(0U)) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  for (const ConfigurationEntry& entry : snapshot.entries.values()) {
    if (!writer.write_u16(static_cast<std::uint16_t>(entry.id)) ||
        !writer.write_u8(static_cast<std::uint8_t>(entry.type)) || !writer.write_u8(0U) ||
        !writer.write_u32(entry.value.scalar)) {
      return ConfigurationCodecStatus::capacity_exceeded;
    }
  }
  const std::uint32_t checksum = record_crc32({output.bytes.data(), output.size});
  return writer.write_u32(checksum) ? ConfigurationCodecStatus::ok
                                    : ConfigurationCodecStatus::capacity_exceeded;
}

ConfigurationCodecStatus decode_configuration(const std::span<const std::uint8_t> bytes,
                                              ConfigurationSnapshot& output) noexcept {
  if (bytes.size() < kConfigurationHeaderEncodedSize + kConfigurationChecksumEncodedSize ||
      !std::equal(kConfigurationMagic.begin(), kConfigurationMagic.end(), bytes.begin())) {
    return ConfigurationCodecStatus::corrupt;
  }
  if (record_crc32(bytes.first(bytes.size() - kConfigurationChecksumEncodedSize)) !=
      stored_crc(bytes)) {
    return ConfigurationCodecStatus::corrupt;
  }
  BlobReader reader(bytes.first(bytes.size() - kConfigurationChecksumEncodedSize));
  std::array<std::uint8_t, 4> magic{};
  std::uint16_t schema{};
  std::uint16_t reserved{};
  std::uint16_t count{};
  std::uint16_t trailing_reserved{};
  ConfigurationSnapshot decoded{};
  if (!reader.read_bytes(magic) || !reader.read_u16(schema) || !reader.read_u16(reserved) ||
      !reader.read_u64(decoded.generation) || !reader.read_u16(count) ||
      !reader.read_u16(trailing_reserved) || reserved != 0U || trailing_reserved != 0U) {
    return ConfigurationCodecStatus::corrupt;
  }
  if (schema != kConfigurationSchemaVersion) {
    return ConfigurationCodecStatus::incompatible;
  }
  if (count > kConfigurationSettingCapacity) {
    return ConfigurationCodecStatus::capacity_exceeded;
  }
  const std::size_t expected_size =
      kConfigurationHeaderEncodedSize +
      (static_cast<std::size_t>(count) * kConfigurationEntryEncodedSize) +
      kConfigurationChecksumEncodedSize;
  if (bytes.size() != expected_size) {
    return ConfigurationCodecStatus::corrupt;
  }
  for (std::uint16_t index = 0U; index < count; ++index) {
    std::uint16_t id{};
    std::uint8_t type{};
    std::uint8_t entry_reserved{};
    ConfigurationEntry entry{};
    if (!reader.read_u16(id) || !reader.read_u8(type) || !reader.read_u8(entry_reserved) ||
        !reader.read_u32(entry.value.scalar) || entry_reserved != 0U ||
        type > static_cast<std::uint8_t>(SettingValueType::enumerated_u8)) {
      return ConfigurationCodecStatus::corrupt;
    }
    entry.id = static_cast<SettingId>(id);
    entry.type = static_cast<SettingValueType>(type);
    if (!decoded.entries.push_back(entry)) {
      return ConfigurationCodecStatus::capacity_exceeded;
    }
  }
  if (reader.position() != bytes.size() - kConfigurationChecksumEncodedSize) {
    return ConfigurationCodecStatus::corrupt;
  }
  output = decoded;
  return ConfigurationCodecStatus::ok;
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
  } else if (codec != ConfigurationCodecStatus::ok) {
    load_status_ = ConfigurationLoadStatus::corrupt;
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
  const std::uint64_t generation =
      load_status_ == ConfigurationLoadStatus::valid ? current_.generation : 0U;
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
  return load_status_ == ConfigurationLoadStatus::valid ? &current_ : nullptr;
}

ConfigurationInitializeStatus ConfigurationService::initialize() noexcept {
  const ConfigurationLoadStatus load = repository_->load();
  if (load == ConfigurationLoadStatus::valid) {
    active_ = *repository_->current();
    initialized_ = applier_->apply(active_);
    return initialized_ ? ConfigurationInitializeStatus::ready_stored
                        : ConfigurationInitializeStatus::apply_failed;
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
  candidate_ = active_;
  for (std::size_t index = 0U; index < updates.size(); ++index) {
    for (std::size_t prior = 0U; prior < index; ++prior) {
      if (updates[prior].id == updates[index].id) {
        return ConfigurationTransactionStatus::invalid_update;
      }
    }
    bool found = false;
    for (ConfigurationEntry& entry : candidate_.entries.values()) {
      if (entry.id == updates[index].id) {
        entry.value = updates[index].value;
        found = true;
        break;
      }
    }
    if (!found) {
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

}  // namespace enenra::core
