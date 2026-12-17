#include "platform/inventory_nvs.h"

#include "esp_err.h"
#include "platform/nvs_blob.h"

namespace enenra::station {
namespace {

constexpr char kInventoryNamespace[] = "enenra_inv";
constexpr char kPrimarySlotKey[] = "slot0";
constexpr char kSecondarySlotKey[] = "slot1";

static_assert(sizeof(kInventoryNamespace) <= NVS_NS_NAME_MAX_SIZE);
static_assert(sizeof(kPrimarySlotKey) <= NVS_KEY_NAME_MAX_SIZE);
static_assert(sizeof(kSecondarySlotKey) <= NVS_KEY_NAME_MAX_SIZE);

[[nodiscard]] constexpr std::uint32_t detail(const esp_err_t status) noexcept {
  return status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
}

}  // namespace

NvsInventoryStorage::~NvsInventoryStorage() { close(); }

void NvsInventoryStorage::close() noexcept {
  if (handle_ != 0U) {
    nvs_close(handle_);
    handle_ = 0U;
  }
}

bool NvsInventoryStorage::initialize() noexcept {
  if (partition_ == nullptr || !partition_->ready()) {
    initialization_detail_ = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE);
    return false;
  }
  const esp_err_t status = nvs_open_from_partition(kProjectNvsPartitionName, kInventoryNamespace,
                                                   NVS_READWRITE, &handle_);
  initialization_detail_ = detail(status);
  return status == ESP_OK;
}

core::InventoryStorageReadResult NvsInventoryStorage::read_slot(
    const std::size_t slot, const std::span<std::uint8_t> output) noexcept {
  return read_nvs_blob<core::InventoryStorageReadResult>(handle_, slot_key(slot), output);
}

core::InventoryStorageResult NvsInventoryStorage::write_slot(
    const std::size_t slot, const std::span<const std::uint8_t> bytes) noexcept {
  const char* const key = slot_key(slot);
  if (handle_ == 0U || key == nullptr || bytes.empty()) {
    return {.status = core::InventoryWriteStatus::rejected,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_ARG)};
  }
  esp_err_t status = nvs_set_blob(handle_, key, bytes.data(), bytes.size());
  // Capacity errors precede publication of the blob index. A flash error may follow it.
  if (status == ESP_ERR_NVS_NOT_ENOUGH_SPACE || status == ESP_ERR_NVS_VALUE_TOO_LONG) {
    return {.status = core::InventoryWriteStatus::rejected, .detail = detail(status)};
  }
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::InventoryWriteStatus::ok
                                     : core::InventoryWriteStatus::uncertain,
          .detail = detail(status)};
}

const char* NvsInventoryStorage::slot_key(const std::size_t slot) noexcept {
  if (slot == 0U) {
    return kPrimarySlotKey;
  }
  if (slot == 1U) {
    return kSecondarySlotKey;
  }
  return nullptr;
}

}  // namespace enenra::station
