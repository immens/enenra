#include "enenra/core/inventory.h"

#include <algorithm>
#include <limits>

#include "enenra/core/crc32.h"

namespace enenra::core {
namespace {

constexpr std::array<std::uint8_t, 4> kInventoryMagic{'A', 'Q', 'I', 'I'};

[[nodiscard]] constexpr CapabilityMask known_capability_mask() noexcept {
  constexpr auto count = static_cast<std::uint8_t>(CapabilityId::count);
  if constexpr (count >= 64U) {
    return std::numeric_limits<CapabilityMask>::max();
  }
  return (CapabilityMask{1} << count) - 1U;
}

[[nodiscard]] bool valid_serial(const ManufacturerSerial& serial) noexcept {
  switch (serial.format) {
    case ManufacturerSerialFormat::none:
      return serial.text_length == 0U && serial.numeric_value == 0U;
    case ManufacturerSerialFormat::numeric:
      return serial.text_length == 0U && serial.numeric_value != 0U;
    case ManufacturerSerialFormat::text:
      return serial.text_length > 0U &&
             serial.text_length <= ManufacturerSerial::kMaximumTextLength &&
             serial.numeric_value == 0U;
  }
  return false;
}

[[nodiscard]] bool valid_device(const InventoryDevice& device) noexcept {
  return !device.driver_type.view().empty() && !device.manufacturer.view().empty() &&
         !device.model.view().empty() && valid_serial(device.manufacturer_serial) &&
         device.instance_id != 0U && (device.capabilities & ~known_capability_mask()) == 0U;
}

[[nodiscard]] bool same_driver_endpoint(const InventoryDevice& left,
                                        const InventoryDevice& right) noexcept {
  return left.driver_type == right.driver_type && left.bus_id == right.bus_id &&
         left.address == right.address;
}

class BlobWriter final {
 public:
  explicit BlobWriter(InventoryBlob& blob) noexcept : blob_(&blob) { blob_->size = 0U; }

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
  InventoryBlob* blob_{};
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

[[nodiscard]] bool write_text(BlobWriter& writer, const InventoryIdentityText& text) noexcept {
  const auto storage = text.storage();
  return writer.write_u8(text.size()) &&
         writer.write_bytes({reinterpret_cast<const std::uint8_t*>(storage.data()),
                             kInventoryIdentityTextCapacity});
}

[[nodiscard]] bool read_text(BlobReader& reader, InventoryIdentityText& text) noexcept {
  std::uint8_t length{};
  std::array<std::uint8_t, kInventoryIdentityTextCapacity> storage{};
  if (!reader.read_u8(length) || length > storage.size() || !reader.read_bytes(storage)) {
    return false;
  }
  for (std::size_t index = length; index < storage.size(); ++index) {
    if (storage[index] != 0U) {
      return false;
    }
  }
  return text.assign({reinterpret_cast<const char*>(storage.data()), length});
}

[[nodiscard]] bool write_serial(BlobWriter& writer, const ManufacturerSerial& serial) noexcept {
  return writer.write_u8(static_cast<std::uint8_t>(serial.format)) &&
         writer.write_u8(serial.text_length) && writer.write_u64(serial.numeric_value) &&
         writer.write_bytes({reinterpret_cast<const std::uint8_t*>(serial.text_value.data()),
                             serial.text_value.size()});
}

[[nodiscard]] bool read_serial(BlobReader& reader, ManufacturerSerial& serial) noexcept {
  std::uint8_t format{};
  std::uint8_t text_length{};
  std::uint64_t numeric_value{};
  std::array<std::uint8_t, ManufacturerSerial::kMaximumTextLength> text{};
  if (!reader.read_u8(format) || !reader.read_u8(text_length) || !reader.read_u64(numeric_value) ||
      !reader.read_bytes(text) ||
      format > static_cast<std::uint8_t>(ManufacturerSerialFormat::text) ||
      text_length > text.size()) {
    return false;
  }

  serial = {};
  serial.format = static_cast<ManufacturerSerialFormat>(format);
  serial.text_length = text_length;
  serial.numeric_value = numeric_value;
  for (std::size_t index = 0; index < text.size(); ++index) {
    serial.text_value[index] = static_cast<char>(text[index]);
    if (index >= text_length && text[index] != 0U) {
      return false;
    }
  }
  return valid_serial(serial);
}

[[nodiscard]] bool write_device(BlobWriter& writer, const InventoryDevice& device) noexcept {
  return write_text(writer, device.driver_type) && write_text(writer, device.manufacturer) &&
         write_text(writer, device.model) && write_serial(writer, device.manufacturer_serial) &&
         writer.write_u8(device.firmware_version.major) &&
         writer.write_u8(device.firmware_version.minor) &&
         writer.write_u8(device.firmware_version.available ? 1U : 0U) &&
         writer.write_u64(device.capabilities) && writer.write_u64(device.instance_id) &&
         writer.write_u8(device.bus_id) && writer.write_u8(device.address);
}

[[nodiscard]] bool read_device(BlobReader& reader, InventoryDevice& device) noexcept {
  std::uint8_t firmware_available{};
  if (!read_text(reader, device.driver_type) || !read_text(reader, device.manufacturer) ||
      !read_text(reader, device.model) || !read_serial(reader, device.manufacturer_serial) ||
      !reader.read_u8(device.firmware_version.major) ||
      !reader.read_u8(device.firmware_version.minor) || !reader.read_u8(firmware_available) ||
      firmware_available > 1U || !reader.read_u64(device.capabilities) ||
      !reader.read_u64(device.instance_id) || !reader.read_u8(device.bus_id) ||
      !reader.read_u8(device.address)) {
    return false;
  }
  device.firmware_version.available = firmware_available != 0U;
  return valid_device(device);
}

[[nodiscard]] std::uint32_t stored_crc(const std::span<const std::uint8_t> bytes) noexcept {
  const std::size_t offset = bytes.size() - kInventoryChecksumEncodedSize;
  return static_cast<std::uint32_t>(bytes[offset]) |
         static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U |
         static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U |
         static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U;
}

}  // namespace

DriverIdentity InventoryDevice::identity_view() const noexcept {
  return {
      .driver_type = driver_type.c_str(),
      .manufacturer = manufacturer.view(),
      .model = model.view(),
      .manufacturer_serial = manufacturer_serial,
      .firmware_version = firmware_version,
      .bus_id = bus_id,
      .address = address,
      .instance_id = instance_id,
  };
}

CapabilityMask AcceptedInventory::expected_capabilities() const noexcept {
  CapabilityMask result{};
  for (const InventoryDevice& device : devices.values()) {
    result |= device.capabilities;
  }
  return result;
}

InventoryBuildStatus append_inventory_device(
    AcceptedInventory& inventory, const DriverIdentity& identity,
    const std::span<const SourceCapabilityDescriptor> capabilities) noexcept {
  InventoryDevice device{};
  if (identity.driver_type == nullptr || identity.instance_id == 0U ||
      !device.driver_type.assign(identity.driver_type) ||
      !device.manufacturer.assign(identity.manufacturer) || !device.model.assign(identity.model) ||
      !valid_serial(identity.manufacturer_serial)) {
    return InventoryBuildStatus::invalid_identity;
  }
  device.manufacturer_serial = identity.manufacturer_serial;
  device.firmware_version = identity.firmware_version;
  device.instance_id = identity.instance_id;
  device.bus_id = identity.bus_id;
  device.address = identity.address;
  for (const SourceCapabilityDescriptor& capability : capabilities) {
    if (!is_known_capability(capability.capability)) {
      return InventoryBuildStatus::invalid_capability;
    }
    device.capabilities |= capability_bit(capability.capability);
  }
  if (!valid_device(device)) {
    return InventoryBuildStatus::invalid_identity;
  }
  for (const InventoryDevice& existing : inventory.devices.values()) {
    if (existing.driver_type == device.driver_type || existing.instance_id == device.instance_id ||
        same_inventory_association(existing, device)) {
      return InventoryBuildStatus::duplicate_device;
    }
  }
  if (!inventory.devices.push_back(device)) {
    return InventoryBuildStatus::capacity_exceeded;
  }
  return InventoryBuildStatus::ok;
}

InventoryBuildStatus validate_inventory(const AcceptedInventory& inventory) noexcept {
  if (inventory.devices.size() > kAcceptedInventoryCapacity) {
    return InventoryBuildStatus::capacity_exceeded;
  }
  for (std::size_t index = 0; index < inventory.devices.size(); ++index) {
    const InventoryDevice& device = inventory.devices[index];
    if (!valid_device(device)) {
      return InventoryBuildStatus::invalid_identity;
    }
    for (std::size_t other = 0; other < index; ++other) {
      const InventoryDevice& existing = inventory.devices[other];
      if (existing.driver_type == device.driver_type ||
          existing.instance_id == device.instance_id ||
          same_inventory_association(existing, device)) {
        return InventoryBuildStatus::duplicate_device;
      }
    }
  }
  return InventoryBuildStatus::ok;
}

bool equivalent_inventory(const AcceptedInventory& left, const AcceptedInventory& right,
                          const bool compare_generation) noexcept {
  if ((compare_generation && left.generation != right.generation) ||
      left.devices.size() != right.devices.size()) {
    return false;
  }
  for (std::size_t index = 0; index < left.devices.size(); ++index) {
    if (!(left.devices[index] == right.devices[index])) {
      return false;
    }
  }
  return true;
}

bool same_inventory_association(const InventoryDevice& accepted,
                                const InventoryDevice& found) noexcept {
  if (!same_driver_endpoint(accepted, found) ||
      accepted.manufacturer_serial.format != found.manufacturer_serial.format) {
    return false;
  }
  if (accepted.manufacturer_serial.has_value()) {
    return accepted.manufacturer_serial == found.manufacturer_serial;
  }
  return accepted.manufacturer == found.manufacturer && accepted.model == found.model &&
         accepted.instance_id == found.instance_id;
}

InventoryCodecStatus encode_inventory(const AcceptedInventory& inventory,
                                      InventoryBlob& output) noexcept {
  output = {};
  if (inventory.generation == 0U || validate_inventory(inventory) != InventoryBuildStatus::ok) {
    return InventoryCodecStatus::invalid_record;
  }
  BlobWriter writer(output);
  if (!writer.write_bytes(kInventoryMagic) || !writer.write_u16(kAcceptedInventorySchemaVersion) ||
      !writer.write_u16(kInventoryEntryEncodedSize) ||
      !writer.write_u16(static_cast<std::uint16_t>(inventory.devices.size())) ||
      !writer.write_u16(0U) || !writer.write_u64(inventory.generation)) {
    return InventoryCodecStatus::capacity_exceeded;
  }
  for (const InventoryDevice& device : inventory.devices.values()) {
    if (!write_device(writer, device)) {
      output = {};
      return InventoryCodecStatus::capacity_exceeded;
    }
  }
  const std::uint32_t checksum = crc32_ieee({output.bytes.data(), output.size});
  if (!writer.write_u32(checksum)) {
    output = {};
    return InventoryCodecStatus::capacity_exceeded;
  }
  return InventoryCodecStatus::ok;
}

InventoryCodecStatus decode_inventory(const std::span<const std::uint8_t> bytes,
                                      AcceptedInventory& output) noexcept {
  output = {};
  if (bytes.size() < kInventoryHeaderEncodedSize + kInventoryChecksumEncodedSize) {
    return InventoryCodecStatus::corrupt;
  }
  if (!std::equal(kInventoryMagic.begin(), kInventoryMagic.end(), bytes.begin())) {
    return InventoryCodecStatus::corrupt;
  }
  if (crc32_ieee(bytes.first(bytes.size() - kInventoryChecksumEncodedSize)) != stored_crc(bytes)) {
    return InventoryCodecStatus::corrupt;
  }

  BlobReader reader(bytes.first(bytes.size() - kInventoryChecksumEncodedSize));
  std::array<std::uint8_t, kInventoryMagic.size()> magic{};
  std::uint16_t schema{};
  std::uint16_t entry_size{};
  std::uint16_t device_count{};
  std::uint16_t reserved{};
  if (!reader.read_bytes(magic) || !reader.read_u16(schema) || !reader.read_u16(entry_size) ||
      !reader.read_u16(device_count) || !reader.read_u16(reserved) ||
      !reader.read_u64(output.generation)) {
    output = {};
    return InventoryCodecStatus::corrupt;
  }
  const std::size_t expected_size = kInventoryHeaderEncodedSize +
                                    (static_cast<std::size_t>(device_count) * entry_size) +
                                    kInventoryChecksumEncodedSize;
  if (expected_size != bytes.size()) {
    output = {};
    return InventoryCodecStatus::corrupt;
  }
  if (schema != kAcceptedInventorySchemaVersion || entry_size != kInventoryEntryEncodedSize ||
      device_count > kAcceptedInventoryCapacity) {
    output = {};
    return InventoryCodecStatus::incompatible;
  }
  if (reserved != 0U || output.generation == 0U) {
    output = {};
    return InventoryCodecStatus::corrupt;
  }

  for (std::size_t index = 0; index < device_count; ++index) {
    InventoryDevice device{};
    if (!read_device(reader, device) || !output.devices.push_back(device)) {
      output = {};
      return InventoryCodecStatus::corrupt;
    }
  }
  if (reader.position() != bytes.size() - kInventoryChecksumEncodedSize ||
      validate_inventory(output) != InventoryBuildStatus::ok) {
    output = {};
    return InventoryCodecStatus::corrupt;
  }
  return InventoryCodecStatus::ok;
}

InventoryLoadStatus InventoryRepository::load() noexcept {
  last_storage_detail_ = 0U;
  encoded_size_ = 0U;
  current_slot_ = kNoInventoryIndex;
  current_ = {};
  candidate_ = {};

  std::array<InventoryStorageStatus, kInventorySlotCount> read_statuses{};
  std::array<InventoryCodecStatus, kInventorySlotCount> codecs{InventoryCodecStatus::corrupt,
                                                               InventoryCodecStatus::corrupt};
  std::array<std::size_t, kInventorySlotCount> slot_sizes{};
  for (std::size_t slot = 0; slot < kInventorySlotCount; ++slot) {
    scratch_ = {};
    const InventoryStorageReadResult read = storage_->read_slot(slot, scratch_.bytes);
    read_statuses[slot] = read.status;
    slot_sizes[slot] = read.size;
    if (read.status == InventoryStorageStatus::io_error) {
      last_storage_detail_ = read.detail;
      return load_status_ = InventoryLoadStatus::storage_error;
    }
    if (read.status == InventoryStorageStatus::capacity_exceeded) {
      last_storage_detail_ = read.detail;
      return load_status_ = InventoryLoadStatus::incompatible;
    }
    if (read.status == InventoryStorageStatus::ok) {
      scratch_.size = read.size;
      AcceptedInventory& decoded = slot == 0U ? current_ : candidate_;
      codecs[slot] = decode_inventory({scratch_.bytes.data(), scratch_.size}, decoded);
    }
  }
  if (read_statuses[0] == InventoryStorageStatus::not_found &&
      read_statuses[1] == InventoryStorageStatus::not_found) {
    return load_status_ = InventoryLoadStatus::absent;
  }

  if (codecs[0] == InventoryCodecStatus::incompatible ||
      codecs[1] == InventoryCodecStatus::incompatible) {
    current_ = {};
    candidate_ = {};
    return load_status_ = InventoryLoadStatus::incompatible;
  }

  const bool first_valid = codecs[0] == InventoryCodecStatus::ok;
  const bool second_valid = codecs[1] == InventoryCodecStatus::ok;
  if (!first_valid && !second_valid) {
    current_ = {};
    candidate_ = {};
    return load_status_ = InventoryLoadStatus::corrupt;
  }
  if (first_valid && second_valid && current_.generation == candidate_.generation &&
      !equivalent_inventory(current_, candidate_)) {
    current_ = {};
    candidate_ = {};
    return load_status_ = InventoryLoadStatus::corrupt;
  }

  if (!first_valid || (second_valid && candidate_.generation > current_.generation)) {
    current_ = candidate_;
    current_slot_ = 1U;
  } else {
    current_slot_ = 0U;
  }
  encoded_size_ = slot_sizes[current_slot_];
  candidate_ = {};
  scratch_ = {};
  return load_status_ = InventoryLoadStatus::valid;
}

InventoryCommitStatus InventoryRepository::commit(const AcceptedInventory& candidate) noexcept {
  if (validate_inventory(candidate) != InventoryBuildStatus::ok) {
    return InventoryCommitStatus::invalid_record;
  }
  if (load_status_ != InventoryLoadStatus::absent && load_status_ != InventoryLoadStatus::valid) {
    return InventoryCommitStatus::no_authoritative_base;
  }
  if (load_status_ == InventoryLoadStatus::valid &&
      current_.generation == std::numeric_limits<std::uint64_t>::max()) {
    return InventoryCommitStatus::generation_exhausted;
  }

  candidate_ = candidate;
  candidate_.generation =
      load_status_ == InventoryLoadStatus::valid ? current_.generation + 1U : 1U;
  const std::uint64_t expected_generation = candidate_.generation;
  const std::size_t target_slot = current_slot_ == 0U ? 1U : 0U;
  scratch_ = {};
  if (encode_inventory(candidate_, scratch_) != InventoryCodecStatus::ok) {
    candidate_ = {};
    return InventoryCommitStatus::invalid_record;
  }
  const InventoryStorageResult write =
      storage_->write_slot(target_slot, {scratch_.bytes.data(), scratch_.size});
  const std::uint32_t write_detail = write.detail;
  const InventoryLoadStatus verified = load();
  if (verified == InventoryLoadStatus::valid && current_.generation == expected_generation &&
      equivalent_inventory(current_, candidate, false)) {
    return InventoryCommitStatus::committed;
  }
  last_storage_detail_ = write_detail;
  return InventoryCommitStatus::storage_error;
}

InventoryEraseStatus InventoryRepository::erase() noexcept {
  const InventoryStorageResult erased = storage_->erase_domain();
  const std::uint32_t erase_detail = erased.detail;
  if (load() == InventoryLoadStatus::absent) {
    return InventoryEraseStatus::erased;
  }
  last_storage_detail_ = erase_detail;
  return InventoryEraseStatus::storage_error;
}

const AcceptedInventory* InventoryRepository::current() const noexcept {
  return load_status_ == InventoryLoadStatus::valid ? &current_ : nullptr;
}

DriverDiagnosticSnapshot unavailable_inventory_device_health(
    const InventoryDeviceMatch match, const bool provider_available) noexcept {
  DriverDiagnosticSnapshot health{};
  health.state = DriverState::unavailable;
  OperationStatus status = OperationStatus::no_match;
  if (!provider_available) {
    status = OperationStatus::unsupported;
  } else if (match == InventoryDeviceMatch::replaced) {
    status = OperationStatus::configuration_mismatch;
  }
  health.last_error = operation_error(status, OperationContext::identity);
  return health;
}

namespace {

[[nodiscard]] InventoryReconciliationStatus validate_found_inventory(
    const std::span<const InventoryDevice> found) noexcept {
  if (found.size() > kAcceptedInventoryCapacity) {
    return InventoryReconciliationStatus::capacity_exceeded;
  }
  for (std::size_t index = 0; index < found.size(); ++index) {
    if (!valid_device(found[index])) {
      return InventoryReconciliationStatus::invalid_found;
    }
    for (std::size_t other = 0; other < index; ++other) {
      if (found[index].driver_type == found[other].driver_type ||
          found[index].instance_id == found[other].instance_id ||
          same_inventory_association(found[index], found[other])) {
        return InventoryReconciliationStatus::invalid_found;
      }
    }
  }
  return InventoryReconciliationStatus::ok;
}

[[nodiscard]] std::size_t find_unconsumed_device(
    const InventoryDevice& expected, const std::span<const InventoryDevice> found,
    const std::array<bool, kAcceptedInventoryCapacity>& consumed,
    const bool require_exact_identity) noexcept {
  for (std::size_t index = 0; index < found.size(); ++index) {
    const bool matches = require_exact_identity ? same_inventory_association(expected, found[index])
                                                : same_driver_endpoint(expected, found[index]);
    if (!consumed[index] && matches) {
      return index;
    }
  }
  return kNoInventoryIndex;
}

}  // namespace

bool InventoryReconciliation::unchanged() const noexcept {
  return status == InventoryReconciliationStatus::ok && missing_count == 0U &&
         replaced_count == 0U && new_found_indices.empty() && accepted_count == found_count;
}

InventoryReconciliation reconcile_inventory(const AcceptedInventory& accepted,
                                            const std::span<const InventoryDevice> found) noexcept {
  InventoryReconciliation result{};
  result.found_indices.fill(kNoInventoryIndex);
  result.accepted_count = accepted.devices.size();
  result.found_count = found.size();
  if (validate_inventory(accepted) != InventoryBuildStatus::ok) {
    result.status = InventoryReconciliationStatus::invalid_accepted;
    return result;
  }
  result.status = validate_found_inventory(found);
  if (result.status != InventoryReconciliationStatus::ok) {
    return result;
  }

  std::array<bool, kAcceptedInventoryCapacity> consumed{};
  for (std::size_t accepted_index = 0; accepted_index < accepted.devices.size(); ++accepted_index) {
    const InventoryDevice& expected = accepted.devices[accepted_index];
    std::size_t found_index = find_unconsumed_device(expected, found, consumed, true);
    if (found_index != kNoInventoryIndex) {
      consumed[found_index] = true;
      result.accepted_states[accepted_index] = InventoryDeviceMatch::matched;
      result.found_indices[accepted_index] = found_index;
      ++result.matched_count;
      continue;
    }

    found_index = find_unconsumed_device(expected, found, consumed, false);
    if (found_index != kNoInventoryIndex) {
      consumed[found_index] = true;
      result.accepted_states[accepted_index] = InventoryDeviceMatch::replaced;
      result.found_indices[accepted_index] = found_index;
      ++result.replaced_count;
    } else {
      result.accepted_states[accepted_index] = InventoryDeviceMatch::missing;
      ++result.missing_count;
    }
  }

  for (std::size_t index = 0; index < found.size(); ++index) {
    if (!consumed[index] && !result.new_found_indices.push_back(index)) {
      result.status = InventoryReconciliationStatus::capacity_exceeded;
      return result;
    }
  }
  result.status = InventoryReconciliationStatus::ok;
  return result;
}

std::string_view to_string(const InventoryLoadStatus status) noexcept {
  switch (status) {
    case InventoryLoadStatus::not_loaded:
      return "not_loaded";
    case InventoryLoadStatus::valid:
      return "valid";
    case InventoryLoadStatus::absent:
      return "absent";
    case InventoryLoadStatus::corrupt:
      return "corrupt";
    case InventoryLoadStatus::incompatible:
      return "incompatible";
    case InventoryLoadStatus::storage_error:
      return "storage_error";
  }
  return "unknown";
}

std::string_view to_string(const InventoryCommitStatus status) noexcept {
  switch (status) {
    case InventoryCommitStatus::committed:
      return "committed";
    case InventoryCommitStatus::invalid_record:
      return "invalid_record";
    case InventoryCommitStatus::no_authoritative_base:
      return "no_authoritative_base";
    case InventoryCommitStatus::generation_exhausted:
      return "generation_exhausted";
    case InventoryCommitStatus::storage_error:
      return "storage_error";
  }
  return "unknown";
}

std::string_view to_string(const InventoryReconciliationStatus status) noexcept {
  switch (status) {
    case InventoryReconciliationStatus::ok:
      return "ok";
    case InventoryReconciliationStatus::invalid_accepted:
      return "invalid_accepted";
    case InventoryReconciliationStatus::invalid_found:
      return "invalid_found";
    case InventoryReconciliationStatus::capacity_exceeded:
      return "capacity_exceeded";
  }
  return "unknown";
}

std::string_view to_string(const InventoryDeviceMatch match) noexcept {
  switch (match) {
    case InventoryDeviceMatch::matched:
      return "matched";
    case InventoryDeviceMatch::missing:
      return "missing";
    case InventoryDeviceMatch::replaced:
      return "replaced";
  }
  return "unknown";
}

}  // namespace enenra::core
