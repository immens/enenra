#include "platform/configuration_nvs.h"

#include "esp_err.h"
#include "platform/nvs_blob.h"

namespace enenra::station {
namespace {

constexpr char kConfigurationNamespace[] = "enenra_config";
constexpr char kActiveKey[] = "active";

static_assert(sizeof(kConfigurationNamespace) <= NVS_NS_NAME_MAX_SIZE);
static_assert(sizeof(kActiveKey) <= NVS_KEY_NAME_MAX_SIZE);

[[nodiscard]] constexpr std::uint32_t detail(const esp_err_t status) noexcept {
  return status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
}

}  // namespace

NvsConfigurationStorage::~NvsConfigurationStorage() { close(); }

bool NvsConfigurationStorage::initialize() noexcept {
  if (partition_ == nullptr || !partition_->ready()) {
    initialization_detail_ = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE);
    return false;
  }
  const esp_err_t status = nvs_open_from_partition(
      kProjectNvsPartitionName, kConfigurationNamespace, NVS_READWRITE, &handle_);
  initialization_detail_ = detail(status);
  return status == ESP_OK;
}

void NvsConfigurationStorage::close() noexcept {
  if (handle_ != 0U) {
    nvs_close(handle_);
    handle_ = 0U;
  }
}

core::ConfigurationStorageReadResult NvsConfigurationStorage::read(
    const std::span<std::uint8_t> output) noexcept {
  return read_nvs_blob<core::ConfigurationStorageReadResult>(handle_, kActiveKey, output);
}

core::ConfigurationStorageResult NvsConfigurationStorage::write(
    const std::span<const std::uint8_t> bytes) noexcept {
  if (handle_ == 0U || bytes.empty()) {
    return {.status = core::ConfigurationStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_set_blob(handle_, kActiveKey, bytes.data(), bytes.size());
  if (status == ESP_ERR_NVS_REMOVE_FAILED) {
    return {.status = core::ConfigurationStorageStatus::write_uncertain, .detail = detail(status)};
  }
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::ConfigurationStorageStatus::ok
                                     : core::ConfigurationStorageStatus::io_error,
          .detail = detail(status)};
}

}  // namespace enenra::station
