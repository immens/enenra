#include "platform/esp_i2c_bus.h"

#include <cstddef>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"

namespace aqi::station {
namespace {

constexpr char kLogTag[] = "station";

[[nodiscard]] constexpr core::IoResult map_esp_result(const esp_err_t status) noexcept {
  const std::uint32_t detail = status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
  if (status == ESP_OK) {
    return {core::IoStatus::ok, detail};
  }
  if (status == ESP_ERR_TIMEOUT) {
    return {core::IoStatus::timeout, detail};
  }
  if (status == ESP_ERR_NOT_FOUND || status == ESP_ERR_INVALID_RESPONSE) {
    return {core::IoStatus::nack, detail};
  }
  return {core::IoStatus::bus_error, detail};
}

static_assert(map_esp_result(ESP_ERR_TIMEOUT).status == core::IoStatus::timeout);
static_assert(map_esp_result(ESP_ERR_NOT_FOUND).status == core::IoStatus::nack);
static_assert(map_esp_result(ESP_ERR_INVALID_RESPONSE).status == core::IoStatus::nack);
static_assert(map_esp_result(ESP_FAIL).detail == static_cast<std::uint32_t>(ESP_FAIL));

}  // namespace

EspI2cBus::EspI2cBus(
    const I2cBusHardwareProfile hardware,
    const std::span<const I2cEndpointProfile, core::kSensorEndpointCapacity> profiles) noexcept {
  hardware_ = hardware;
  for (std::size_t index = 0; index < profiles.size(); ++index) {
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
  i2c_master_bus_config_t bus_config{};
  bus_config.i2c_port = hardware_.controller;
  bus_config.sda_io_num = static_cast<gpio_num_t>(hardware_.sda_gpio);
  bus_config.scl_io_num = static_cast<gpio_num_t>(hardware_.scl_gpio);
  bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
  bus_config.glitch_ignore_cnt = 7;
  bus_config.flags.enable_internal_pullup = hardware_.enable_internal_pullups;

  esp_err_t status = i2c_new_master_bus(&bus_config, &bus_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "I2C bus initialization failed: %s", esp_err_to_name(status));
    return false;
  }

  for (DeviceSlot& slot : devices_) {
    i2c_device_config_t device_config{};
    device_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device_config.device_address = slot.address;
    device_config.scl_speed_hz = slot.scl_speed_hz;
    device_config.scl_wait_us = slot.scl_wait_us;
    status = i2c_master_bus_add_device(bus_, &device_config, &slot.handle);
    if (status != ESP_OK) {
      ESP_LOGE(kLogTag, "I2C endpoint 0x%02X initialization failed: %s", slot.address,
               esp_err_to_name(status));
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
    if (slot.handle != nullptr) {
      const esp_err_t status = i2c_master_bus_rm_device(slot.handle);
      if (status != ESP_OK) {
        ESP_LOGW(kLogTag, "I2C endpoint 0x%02X cleanup failed: %s", slot.address,
                 esp_err_to_name(status));
      }
      slot.handle = nullptr;
    }
  }
  if (bus_ != nullptr) {
    const esp_err_t status = i2c_del_master_bus(bus_);
    if (status != ESP_OK) {
      ESP_LOGW(kLogTag, "I2C bus cleanup failed: %s", esp_err_to_name(status));
    }
    bus_ = nullptr;
  }
}

core::IoResult EspI2cBus::write(const std::uint8_t address,
                                const std::span<const std::uint8_t> bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr || device->handle == nullptr) {
    return core::IoStatus::bus_error;
  }
  return map_esp_result(i2c_master_transmit(device->handle, bytes.data(), bytes.size(),
                                            device->transaction_timeout_ms));
}

core::IoResult EspI2cBus::read(const std::uint8_t address,
                               const std::span<std::uint8_t> bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr || device->handle == nullptr) {
    return core::IoStatus::bus_error;
  }
  return map_esp_result(i2c_master_receive(device->handle, bytes.data(), bytes.size(),
                                           device->transaction_timeout_ms));
}

core::IoResult EspI2cBus::write_read(const std::uint8_t address,
                                     const std::span<const std::uint8_t> write_bytes,
                                     const std::span<std::uint8_t> read_bytes) noexcept {
  const DeviceSlot* const device = find_device(address);
  if (device == nullptr || device->handle == nullptr) {
    return core::IoStatus::bus_error;
  }
  return map_esp_result(i2c_master_transmit_receive(
      device->handle, write_bytes.data(), write_bytes.size(), read_bytes.data(), read_bytes.size(),
      device->transaction_timeout_ms));
}

const EspI2cBus::DeviceSlot* EspI2cBus::find_device(const std::uint8_t address) const noexcept {
  for (const DeviceSlot& slot : devices_) {
    if (slot.address == address) {
      return &slot;
    }
  }
  return nullptr;
}

}  // namespace aqi::station
