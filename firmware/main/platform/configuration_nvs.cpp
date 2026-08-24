#include "platform/configuration_nvs.h"

#include "esp_err.h"

namespace enenra::station {
namespace {

constexpr char kApplicationPartition[] = "enenra_data";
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
  const esp_err_t status = nvs_open_from_partition(kApplicationPartition, kConfigurationNamespace,
                                                   NVS_READWRITE, &handle_);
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
  if (handle_ == 0U) {
    return {.status = core::ConfigurationStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  std::size_t required_size{};
  esp_err_t status = nvs_get_blob(handle_, kActiveKey, nullptr, &required_size);
  if (status == ESP_ERR_NVS_NOT_FOUND) {
    return {.status = core::ConfigurationStorageStatus::not_found};
  }
  if (status != ESP_OK) {
    return {.status = core::ConfigurationStorageStatus::io_error, .detail = detail(status)};
  }
  if (required_size > output.size()) {
    return {.status = core::ConfigurationStorageStatus::capacity_exceeded, .size = required_size};
  }
  std::size_t read_size = output.size();
  status = nvs_get_blob(handle_, kActiveKey, output.data(), &read_size);
  return {.status = status == ESP_OK ? core::ConfigurationStorageStatus::ok
                                     : core::ConfigurationStorageStatus::io_error,
          .size = status == ESP_OK ? read_size : 0U,
          .detail = detail(status)};
}

core::ConfigurationStorageResult NvsConfigurationStorage::write(
    const std::span<const std::uint8_t> bytes) noexcept {
  if (handle_ == 0U || bytes.empty()) {
    return {.status = core::ConfigurationStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_set_blob(handle_, kActiveKey, bytes.data(), bytes.size());
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::ConfigurationStorageStatus::ok
                                     : core::ConfigurationStorageStatus::io_error,
          .detail = detail(status)};
}

core::ConfigurationStorageResult NvsConfigurationStorage::erase_domain() noexcept {
  if (handle_ == 0U) {
    return {.status = core::ConfigurationStorageStatus::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  esp_err_t status = nvs_erase_all(handle_);
  if (status == ESP_OK) {
    status = nvs_commit(handle_);
  }
  return {.status = status == ESP_OK ? core::ConfigurationStorageStatus::ok
                                     : core::ConfigurationStorageStatus::io_error,
          .detail = detail(status)};
}

}  // namespace enenra::station
