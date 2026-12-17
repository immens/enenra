#include "platform/esp_i2c_bus.h"

#include <cstddef>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"

namespace enenra::station {
namespace {

constexpr char kLogTag[] = "station";

[[nodiscard]] constexpr core::IoResult map_esp_result(
    const esp_err_t status, const core::IoOperation operation = core::IoOperation::none) noexcept {
  const std::uint32_t detail = status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
  if (status == ESP_OK) {
    return {core::IoStatus::ok, detail, operation};
  }
  if (status == ESP_ERR_TIMEOUT) {
    return {core::IoStatus::timeout, detail, operation};
  }
  // IDF 6.1.1 folds hardware timeouts and NACKs into the same synchronous result.
  if (status == ESP_ERR_INVALID_RESPONSE) {
    return {core::IoStatus::invalid_response, detail, operation};
  }
  return {core::IoStatus::bus_error, detail, operation};
}

static_assert(map_esp_result(ESP_ERR_TIMEOUT).status == core::IoStatus::timeout);
static_assert(map_esp_result(ESP_ERR_NOT_FOUND).status == core::IoStatus::bus_error);
static_assert(map_esp_result(ESP_ERR_INVALID_RESPONSE).status == core::IoStatus::invalid_response);
static_assert(map_esp_result(ESP_FAIL).detail == static_cast<std::uint32_t>(ESP_FAIL));

}  // namespace

core::IoResult EspI2cEndpoint::write(const std::span<const std::uint8_t> bytes) const noexcept {
  if (handle_ == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::write};
  }
  return map_esp_result(
      i2c_master_transmit(handle_, bytes.data(), bytes.size(), transaction_timeout_ms_),
      core::IoOperation::write);
}

core::IoResult EspI2cEndpoint::write(const std::uint8_t address,
                                     const std::span<const std::uint8_t> bytes) noexcept {
  return address == address_ ? write(bytes)
                             : map_esp_result(ESP_ERR_INVALID_ARG, core::IoOperation::write);
}

core::IoResult EspI2cEndpoint::read(const std::uint8_t address,
                                    const std::span<std::uint8_t> bytes) noexcept {
  return address == address_ ? read(bytes)
                             : map_esp_result(ESP_ERR_INVALID_ARG, core::IoOperation::read);
}

core::IoResult EspI2cEndpoint::write_read(const std::uint8_t address,
                                          const std::span<const std::uint8_t> write_bytes,
                                          const std::span<std::uint8_t> read_bytes) noexcept {
  return address == address_ ? write_read(write_bytes, read_bytes)
                             : map_esp_result(ESP_ERR_INVALID_ARG, core::IoOperation::write_read);
}

core::IoResult EspI2cEndpoint::read(const std::span<std::uint8_t> bytes) const noexcept {
  if (handle_ == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::read};
  }
  return map_esp_result(
      i2c_master_receive(handle_, bytes.data(), bytes.size(), transaction_timeout_ms_),
      core::IoOperation::read);
}

core::IoResult EspI2cEndpoint::write_read(const std::span<const std::uint8_t> write_bytes,
                                          const std::span<std::uint8_t> read_bytes) const noexcept {
  if (handle_ == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::write_read};
  }
  return map_esp_result(
      i2c_master_transmit_receive(handle_, write_bytes.data(), write_bytes.size(),
                                  read_bytes.data(), read_bytes.size(), transaction_timeout_ms_),
      core::IoOperation::write_read);
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool EspI2cMasterBus::initialize() noexcept {
  if (bus_ != nullptr) {
    return true;
  }
  i2c_master_bus_config_t bus_config{};
  bus_config.i2c_port = hardware_.controller;
  bus_config.sda_io_num = static_cast<gpio_num_t>(hardware_.sda_gpio);
  bus_config.scl_io_num = static_cast<gpio_num_t>(hardware_.scl_gpio);
  bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
  bus_config.glitch_ignore_cnt = 7;
  bus_config.flags.enable_internal_pullup = hardware_.enable_internal_pullups;

  const esp_err_t status = i2c_new_master_bus(&bus_config, &bus_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "I2C controller %u initialization failed: %s", hardware_.controller,
             esp_err_to_name(status));
    return false;
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool EspI2cMasterBus::add_endpoint(const I2cEndpointProfile& profile,
                                   EspI2cEndpoint& endpoint) noexcept {
  if (bus_ == nullptr || endpoint.handle_ != nullptr) {
    return false;
  }
  i2c_device_config_t device_config{};
  device_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  device_config.device_address = profile.address;
  device_config.scl_speed_hz = profile.scl_speed_hz;
  device_config.scl_wait_us = profile.scl_wait_us;
  const esp_err_t status = i2c_master_bus_add_device(bus_, &device_config, &endpoint.handle_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "I2C endpoint 0x%02X initialization failed: %s", profile.address,
             esp_err_to_name(status));
    return false;
  }
  endpoint.transaction_timeout_ms_ = profile.transaction_timeout_ms;
  endpoint.address_ = profile.address;
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void EspI2cMasterBus::remove_endpoint(EspI2cEndpoint& endpoint) noexcept {
  if (endpoint.handle_ == nullptr) {
    return;
  }
  const esp_err_t status = i2c_master_bus_rm_device(endpoint.handle_);
  if (status != ESP_OK) {
    ESP_LOGW(kLogTag, "I2C endpoint cleanup failed: %s", esp_err_to_name(status));
  }
  endpoint.handle_ = nullptr;
  endpoint.transaction_timeout_ms_ = 0;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void EspI2cMasterBus::shutdown() noexcept {
  if (bus_ == nullptr) {
    return;
  }
  const esp_err_t status = i2c_del_master_bus(bus_);
  if (status != ESP_OK) {
    ESP_LOGW(kLogTag, "I2C controller %u cleanup failed: %s", hardware_.controller,
             esp_err_to_name(status));
  }
  bus_ = nullptr;
}

core::MonotonicTimeMs EspI2cBus::completed_ms(
    const core::MonotonicTimeMs dispatch_ms) const noexcept {
  const auto us = static_cast<std::uint64_t>(esp_timer_get_time());
  const auto completed = (us + 999U) / 1'000U;
  return completed > dispatch_ms ? completed : dispatch_ms;
}

EspI2cBus::EspI2cBus(const I2cBusHardwareProfile hardware,
                     const std::span<const I2cEndpointProfile> profiles) noexcept
    : hardware_(hardware), master_(hardware), device_count_(profiles.size()) {
  for (std::size_t index = 0; index < device_count_ && index < devices_.size(); ++index) {
    const I2cEndpointProfile& profile = profiles[index];
    devices_[index] = {
        .address = profile.address,
        .scl_speed_hz = profile.scl_speed_hz,
        .scl_wait_us = profile.scl_wait_us,
        .transaction_timeout_ms = profile.transaction_timeout_ms,
    };
  }
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool EspI2cBus::initialize() noexcept {
  if (device_count_ > devices_.size() || !master_.initialize()) {
    return false;
  }

  for (DeviceSlot& slot : std::span{devices_}.first(device_count_)) {
    if (!master_.add_endpoint({.address = slot.address,
                               .scl_speed_hz = slot.scl_speed_hz,
                               .scl_wait_us = slot.scl_wait_us,
                               .transaction_timeout_ms = slot.transaction_timeout_ms},
                              slot.endpoint)) {
      shutdown();
      return false;
    }
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void EspI2cBus::shutdown() noexcept {
  for (DeviceSlot& slot : devices_) {
    EspI2cMasterBus::remove_endpoint(slot.endpoint);
  }
  master_.shutdown();
}

core::IoResult EspI2cBus::write(const std::uint8_t address,
                                const std::span<const std::uint8_t> bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::write};
  }
  return device->endpoint.write(bytes);
}

core::IoResult EspI2cBus::read(const std::uint8_t address,
                               const std::span<std::uint8_t> bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::read};
  }
  return device->endpoint.read(bytes);
}

core::IoResult EspI2cBus::write_read(const std::uint8_t address,
                                     const std::span<const std::uint8_t> write_bytes,
                                     const std::span<std::uint8_t> read_bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr) {
    return {core::IoStatus::bus_error, 0, core::IoOperation::write_read};
  }
  return device->endpoint.write_read(write_bytes, read_bytes);
}

const EspI2cBus::DeviceSlot* EspI2cBus::find_device(const std::uint8_t address) const noexcept {
  if (device_count_ > devices_.size()) {
    return nullptr;
  }
  for (const DeviceSlot& slot : std::span{devices_}.first(device_count_)) {
    if (slot.address == address) {
      return &slot;
    }
  }
  return nullptr;
}

}  // namespace enenra::station
