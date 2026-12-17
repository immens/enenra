#include "platform/owner_credential_nvs.h"

#include <cstddef>

#include "esp_err.h"
#include "platform/nvs_blob.h"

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
  return read_nvs_blob<auth::OwnerCredentialStorageReadResult>(handle_, kOwnerCredentialKey,
                                                               output);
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
                                     : auth::OwnerCredentialStorageStatus::write_uncertain,
          .detail = detail(status)};
}

}  // namespace enenra::station
