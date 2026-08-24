#include "platform/project_nvs_partition.h"

#include <cstddef>
#include <cstdint>

#include "esp_err.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#if CONFIG_ENENRA_STORAGE_HMAC_PROTECTION
#include "esp_efuse.h"
#include "esp_efuse_chip.h"
#include "nvs_sec_provider.h"
#endif

namespace enenra::station {
namespace {

constexpr char kApplicationPartition[] = "enenra_data";

[[nodiscard]] constexpr std::uint32_t detail(const esp_err_t status) noexcept {
  return status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
}

#if CONFIG_ENENRA_STORAGE_HMAC_PROTECTION
static_assert(CONFIG_ENENRA_STORAGE_HMAC_KEY_ID >= 0);
static_assert(CONFIG_ENENRA_STORAGE_HMAC_KEY_ID <= 5);

void secure_zero(nvs_sec_cfg_t& configuration) noexcept {
  volatile std::uint8_t* bytes = reinterpret_cast<volatile std::uint8_t*>(&configuration);
  for (std::size_t index = 0U; index < sizeof(configuration); ++index) {
    bytes[index] = 0U;
  }
}

[[nodiscard]] constexpr esp_efuse_block_t configured_key_block() noexcept {
  return static_cast<esp_efuse_block_t>(static_cast<int>(EFUSE_BLK_KEY0) +
                                        CONFIG_ENENRA_STORAGE_HMAC_KEY_ID);
}
#endif

}  // namespace

ProjectNvsPartition::~ProjectNvsPartition() { deinitialize(); }

bool ProjectNvsPartition::initialize() noexcept {
  if (initialized_) {
    return true;
  }

#if CONFIG_ENENRA_STORAGE_HMAC_PROTECTION
  snapshot_ = {.protection = ProjectNvsProtection::hmac_efuse,
               .status = ProjectNvsStatus::not_initialized,
               .hmac_key_id = CONFIG_ENENRA_STORAGE_HMAC_KEY_ID};
  const esp_efuse_block_t key_block = configured_key_block();
  if (esp_efuse_key_block_unused(key_block)) {
    snapshot_.status = ProjectNvsStatus::hmac_key_missing;
    return false;
  }
  const esp_efuse_purpose_t purpose = esp_efuse_get_key_purpose(key_block);
  if (purpose != ESP_EFUSE_KEY_PURPOSE_HMAC_UP) {
    snapshot_.status = ProjectNvsStatus::hmac_key_wrong_purpose;
    snapshot_.detail = static_cast<std::uint32_t>(purpose);
    return false;
  }
  if (!esp_efuse_get_key_dis_read(key_block)) {
    snapshot_.status = ProjectNvsStatus::hmac_key_not_read_protected;
    return false;
  }

  const nvs_sec_config_hmac_t provider_configuration{
      .hmac_key_id = static_cast<hmac_key_id_t>(CONFIG_ENENRA_STORAGE_HMAC_KEY_ID)};
  nvs_sec_scheme_t* provider{};
  esp_err_t status = nvs_sec_provider_register_hmac(&provider_configuration, &provider);
  if (status != ESP_OK) {
    snapshot_.status = ProjectNvsStatus::security_provider_error;
    snapshot_.detail = detail(status);
    return false;
  }

  nvs_sec_cfg_t security_configuration{};
  status = nvs_flash_read_security_cfg_v2(provider, &security_configuration);
  if (status == ESP_OK) {
    status = nvs_flash_secure_init_partition(kApplicationPartition, &security_configuration);
  }
  secure_zero(security_configuration);
  const esp_err_t deregistration = nvs_sec_provider_deregister(provider);
  if (status == ESP_OK && deregistration != ESP_OK) {
    snapshot_.status = ProjectNvsStatus::security_provider_error;
    snapshot_.detail = detail(deregistration);
    static_cast<void>(nvs_flash_deinit_partition(kApplicationPartition));
    return false;
  }
  if (status != ESP_OK) {
    if (status == ESP_ERR_NVS_SEC_HMAC_KEY_NOT_FOUND) {
      snapshot_.status = ProjectNvsStatus::hmac_key_missing;
    } else if (status == ESP_ERR_NVS_SEC_HMAC_XTS_KEYS_DERIV_FAILED) {
      snapshot_.status = ProjectNvsStatus::key_derivation_error;
    } else {
      snapshot_.status = ProjectNvsStatus::partition_error;
    }
    snapshot_.detail = detail(status);
    return false;
  }
#else
  snapshot_ = {.protection = ProjectNvsProtection::plaintext_development,
               .status = ProjectNvsStatus::not_initialized,
               .hmac_key_id = -1};
  const esp_err_t status = nvs_flash_init_partition(kApplicationPartition);
  if (status != ESP_OK) {
    snapshot_.status = ProjectNvsStatus::partition_error;
    snapshot_.detail = detail(status);
    return false;
  }
#endif

  initialized_ = true;
  snapshot_.status = ProjectNvsStatus::ready;
  snapshot_.detail = 0U;
  return true;
}

bool ProjectNvsPartition::erase() noexcept {
  deinitialize();
  const esp_err_t status = nvs_flash_erase_partition(kApplicationPartition);
  if (status != ESP_OK) {
    snapshot_.status = ProjectNvsStatus::erase_error;
    snapshot_.detail = detail(status);
    return false;
  }
  snapshot_.status = ProjectNvsStatus::not_initialized;
  snapshot_.detail = 0U;
  return true;
}

void ProjectNvsPartition::deinitialize() noexcept {
  if (!initialized_) {
    return;
  }
  static_cast<void>(nvs_flash_deinit_partition(kApplicationPartition));
  initialized_ = false;
  snapshot_.status = ProjectNvsStatus::not_initialized;
}

}  // namespace enenra::station
