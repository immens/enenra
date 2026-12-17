#pragma once

/// @file
/// @brief ESP-IDF adapter for one fixed board-profile I2C bus and its endpoints.

#include <array>
#include <cstdint>
#include <span>

#include "driver/i2c_master.h"
#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

namespace enenra::station {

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

class EspI2cMasterBus;

/// One fixed ESP-IDF endpoint attached to an externally owned master bus.
///
/// The endpoint owns no bus and remains valid only until remove_endpoint() or master-bus shutdown.
/// It exists so local-system peripherals can share I2C1 without exposing ESP-IDF handles outside
/// the target adapter layer.
class EspI2cEndpoint final : public core::II2cBus {
 public:
  /// Address-checked portable transport view for a local-system driver; not an owning bus.
  [[nodiscard]] core::IoResult write(std::uint8_t address,
                                     std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::IoResult read(std::uint8_t address,
                                    std::span<std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::IoResult write_read(std::uint8_t address,
                                          std::span<const std::uint8_t> write_bytes,
                                          std::span<std::uint8_t> read_bytes) noexcept override;
  [[nodiscard]] core::IoResult write(std::span<const std::uint8_t> bytes) const noexcept;
  [[nodiscard]] core::IoResult read(std::span<std::uint8_t> bytes) const noexcept;
  [[nodiscard]] core::IoResult write_read(std::span<const std::uint8_t> write_bytes,
                                          std::span<std::uint8_t> read_bytes) const noexcept;
  [[nodiscard]] bool attached() const noexcept { return handle_ != nullptr; }

 private:
  friend class EspI2cMasterBus;

  i2c_master_dev_handle_t handle_{};
  int transaction_timeout_ms_{};
  std::uint8_t address_{};
};

/// Owns one ESP-IDF I2C master controller shared by statically composed target endpoints.
class EspI2cMasterBus final {
 public:
  explicit EspI2cMasterBus(I2cBusHardwareProfile hardware) noexcept : hardware_(hardware) {}

  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] bool add_endpoint(const I2cEndpointProfile& profile,
                                  EspI2cEndpoint& endpoint) noexcept;
  static void remove_endpoint(EspI2cEndpoint& endpoint) noexcept;
  void shutdown() noexcept;
  [[nodiscard]] bool initialized() const noexcept { return bus_ != nullptr; }
  /// Native handle for private target adapters which ESP-IDF requires to attach directly.
  /// Never expose this through a core or cross-component contract.
  [[nodiscard]] i2c_master_bus_handle_t native_handle() const noexcept { return bus_; }

 private:
  I2cBusHardwareProfile hardware_{};
  i2c_master_bus_handle_t bus_{};
};

/// Allocation-free ESP-IDF implementation of the public sensor I2C contract.
///
/// The hardware and endpoint profile storage is copied during construction and remains fixed until
/// shutdown. This instance owns exactly one ESP-IDF master-bus handle and never arbitrates another
/// physical bus.
class EspI2cBus final : public core::II2cBus {
 public:
  [[nodiscard]] core::MonotonicTimeMs completed_ms(
      core::MonotonicTimeMs dispatch_ms) const noexcept override;
  EspI2cBus(I2cBusHardwareProfile hardware, std::span<const I2cEndpointProfile> profiles) noexcept;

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
    EspI2cEndpoint endpoint{};
  };

  [[nodiscard]] const DeviceSlot* find_device(std::uint8_t address) const noexcept;

  I2cBusHardwareProfile hardware_{};
  EspI2cMasterBus master_;
  std::array<DeviceSlot, core::kSensorEndpointCapacity> devices_{};
  std::size_t device_count_{};
};

}  // namespace enenra::station
