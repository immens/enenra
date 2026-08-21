#pragma once

/// @file
/// @brief ESP-IDF adapter for one fixed board-profile I2C bus and its endpoints.

#include <array>
#include <cstdint>
#include <span>

#include "aqi/core/profile_capacity.h"
#include "aqi/core/sensor_driver.h"
#include "driver/i2c_master.h"

namespace aqi::station {

/// Target controller and GPIO assignment for one physically independent I2C bus.
struct I2cBusHardwareProfile {
  std::uint8_t controller{};
  std::uint8_t sda_gpio{};
  std::uint8_t scl_gpio{};
  bool enable_internal_pullups{};
};

/// Target bus parameters for one statically configured I2C address.
struct I2cEndpointProfile {
  std::uint8_t address{};
  std::uint32_t scl_speed_hz{};
  std::uint32_t scl_wait_us{};
  int transaction_timeout_ms{};
};

/// Allocation-free ESP-IDF implementation of the public sensor I2C contract.
///
/// The hardware and endpoint profile storage is copied during construction and remains fixed until
/// shutdown. This instance owns exactly one ESP-IDF master-bus handle and never arbitrates another
/// physical bus.
class EspI2cBus final : public core::II2cBus {
 public:
  EspI2cBus(I2cBusHardwareProfile hardware,
            std::span<const I2cEndpointProfile, core::kSensorEndpointCapacity> profiles) noexcept;

  [[nodiscard]] bool initialize() noexcept;
  void shutdown() noexcept;

  [[nodiscard]] core::IoResult write(std::uint8_t address,
                                     std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::IoResult read(std::uint8_t address,
                                    std::span<std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::IoResult write_read(std::uint8_t address,
                                          std::span<const std::uint8_t> write_bytes,
                                          std::span<std::uint8_t> read_bytes) noexcept override;

 private:
  struct DeviceSlot {
    std::uint8_t address{};
    std::uint32_t scl_speed_hz{};
    std::uint32_t scl_wait_us{};
    int transaction_timeout_ms{};
    i2c_master_dev_handle_t handle{};
  };

  [[nodiscard]] const DeviceSlot* find_device(std::uint8_t address) const noexcept;

  I2cBusHardwareProfile hardware_{};
  i2c_master_bus_handle_t bus_{};
  std::array<DeviceSlot, core::kSensorEndpointCapacity> devices_{};
};

}  // namespace aqi::station
