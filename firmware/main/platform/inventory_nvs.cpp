#include "platform/inventory_nvs.h"

#include "esp_err.h"
#include "nvs_flash.h"

namespace enenra::station {
namespace {

constexpr char kInventoryNamespace[] = "enenra_inv";
constexpr char kApplicationPartition[] = "enenra_data";
constexpr char kPrimarySlotKey[] = "slot0";
constexpr char kSecondarySlotKey[] = "slot1";

static_assert(sizeof(kInventoryNamespace) <= NVS_NS_NAME_MAX_SIZE);
static_assert(sizeof(kPrimarySlotKey) <= NVS_KEY_NAME_MAX_SIZE);
static_assert(sizeof(kSecondarySlotKey) <= NVS_KEY_NAME_MAX_SIZE);

[[nodiscard]] constexpr std::uint32_t detail(const esp_err_t status) noexcept {
  return status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
}

}  // namespace

NvsInventoryStorage::~NvsInventoryStorage() {
  if (handle_ != 0U) {
    nvs_close(handle_);
  }
}

bool NvsInventoryStorage::initialize() noexcept {
  esp_err_t status = nvs_flash_init_partition(kApplicationPartition);
  if (status == ESP_OK) {
    status = nvs_open_from_partition(kApplicationPartition, kInventoryNamespace, NVS_READWRITE,
                                     &handle_);
  }
  initialization_detail_ = detail(status);
  return status == ESP_OK;
}

core::InventoryStorageReadResult NvsInventoryStorage::read_slot(
    const std::size_t slot, const std::span<std::uint8_t> output) noexcept {
  const char* const key = slot_key(slot);
  if (handle_ == 0U || key == nullptr) {
    return {.status = core::InventoryStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }

  std::size_t required_size{};
  esp_err_t status = nvs_get_blob(handle_, key, nullptr, &required_size);
  if (status == ESP_ERR_NVS_NOT_FOUND) {
    return {.status = core::InventoryStorageStatus::not_found};
  }
  if (status != ESP_OK) {
    return {.status = core::InventoryStorageStatus::io_error, .detail = detail(status)};
  }
  if (required_size > output.size()) {
    return {.status = core::InventoryStorageStatus::capacity_exceeded, .size = required_size};
  }

  std::size_t read_size = output.size();
  status = nvs_get_blob(handle_, key, output.data(), &read_size);
  if (status != ESP_OK) {
    return {.status = core::InventoryStorageStatus::io_error, .detail = detail(status)};
  }
  return {.status = core::InventoryStorageStatus::ok, .size = read_size};
}

core::InventoryStorageResult NvsInventoryStorage::write_slot(
    const std::size_t slot, const std::span<const std::uint8_t> bytes) noexcept {
  const char* const key = slot_key(slot);
  if (handle_ == 0U || key == nullptr || bytes.empty()) {
    return {.status = core::InventoryStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_ARG)};
  }
  esp_err_t status = nvs_set_blob(handle_, key, bytes.data(), bytes.size());
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::InventoryStorageStatus::ok
                                     : core::InventoryStorageStatus::io_error,
          .detail = detail(status)};
}

core::InventoryStorageResult NvsInventoryStorage::erase_domain() noexcept {
  if (handle_ == 0U) {
    return {.status = core::InventoryStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_erase_all(handle_);
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::InventoryStorageStatus::ok
                                     : core::InventoryStorageStatus::io_error,
          .detail = detail(status)};
}

core::InventoryStorageResult NvsInventoryStorage::erase_application_partition() noexcept {
  if (handle_ != 0U) {
    nvs_close(handle_);
    handle_ = 0U;
  }
  esp_err_t status = nvs_flash_deinit_partition(kApplicationPartition);
  if (status == ESP_OK) {
    status = nvs_flash_erase_partition(kApplicationPartition);
  }
  return {.status = status == ESP_OK ? core::InventoryStorageStatus::ok
                                     : core::InventoryStorageStatus::io_error,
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
