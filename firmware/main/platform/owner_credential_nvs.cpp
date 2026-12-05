#include "platform/owner_credential_nvs.h"

#include <cstddef>

#include "esp_err.h"

namespace enenra::station {
namespace {

constexpr char kOwnerCredentialNamespace[] = "enenra_auth";
constexpr char kOwnerCredentialKey[] = "owner";

static_assert(sizeof(kOwnerCredentialNamespace) <= NVS_NS_NAME_MAX_SIZE);
static_assert(sizeof(kOwnerCredentialKey) <= NVS_KEY_NAME_MAX_SIZE);

[[nodiscard]] constexpr std::uint32_t detail(const esp_err_t status) noexcept {
  return status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
}

}  // namespace

NvsOwnerCredentialStorage::~NvsOwnerCredentialStorage() { close(); }

bool NvsOwnerCredentialStorage::initialize() noexcept {
  if (partition_ == nullptr || !partition_->ready()) {
    initialization_detail_ = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE);
    return false;
  }
  const esp_err_t status = nvs_open_from_partition(
      kProjectNvsPartitionName, kOwnerCredentialNamespace, NVS_READWRITE, &handle_);
  initialization_detail_ = detail(status);
  return status == ESP_OK;
}

void NvsOwnerCredentialStorage::close() noexcept {
  if (handle_ != 0U) {
    nvs_close(handle_);
    handle_ = 0U;
  }
}

auth::OwnerCredentialStorageReadResult NvsOwnerCredentialStorage::read(
    const std::span<std::uint8_t> output) noexcept {
  if (handle_ == 0U) {
    return {.status = auth::OwnerCredentialStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  std::size_t required_size{};
  esp_err_t status = nvs_get_blob(handle_, kOwnerCredentialKey, nullptr, &required_size);
  if (status == ESP_ERR_NVS_NOT_FOUND) {
    return {.status = auth::OwnerCredentialStorageStatus::not_found};
  }
  if (status != ESP_OK) {
    return {.status = auth::OwnerCredentialStorageStatus::io_error, .detail = detail(status)};
  }
  if (required_size > output.size()) {
    return {.status = auth::OwnerCredentialStorageStatus::capacity_exceeded, .size = required_size};
  }
  std::size_t read_size = output.size();
  status = nvs_get_blob(handle_, kOwnerCredentialKey, output.data(), &read_size);
  return {.status = status == ESP_OK ? auth::OwnerCredentialStorageStatus::ok
                                     : auth::OwnerCredentialStorageStatus::io_error,
          .size = status == ESP_OK ? read_size : 0U,
          .detail = detail(status)};
}

auth::OwnerCredentialStorageResult NvsOwnerCredentialStorage::write(
    const std::span<const std::uint8_t> bytes) noexcept {
  if (handle_ == 0U || bytes.size() != auth::kOwnerCredentialRecordBytes) {
    return {.status = auth::OwnerCredentialStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_set_blob(handle_, kOwnerCredentialKey, bytes.data(), bytes.size());
  if (status == ESP_ERR_NVS_REMOVE_FAILED) {
    return {.status = auth::OwnerCredentialStorageStatus::write_uncertain,
            .detail = detail(status)};
  }
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? auth::OwnerCredentialStorageStatus::ok
                                     : auth::OwnerCredentialStorageStatus::io_error,
          .detail = detail(status)};
}

auth::OwnerCredentialStorageResult NvsOwnerCredentialStorage::erase() noexcept {
  if (handle_ == 0U) {
    return {.status = auth::OwnerCredentialStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_erase_key(handle_, kOwnerCredentialKey);
  if (status == ESP_ERR_NVS_NOT_FOUND) {
    return {.status = auth::OwnerCredentialStorageStatus::ok};
  }
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? auth::OwnerCredentialStorageStatus::ok
                                     : auth::OwnerCredentialStorageStatus::io_error,
          .detail = detail(status)};
}

}  // namespace enenra::station
