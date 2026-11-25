#pragma once

/// @file
/// @brief Immutable device endpoints and capability sets for the maintained station composition.

#include <array>
#include <cstdint>

#include "enenra/core/metric.h"
#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"
#include "platform/esp_i2c_bus.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"

namespace enenra::station::profile {

inline constexpr int kDefaultTransactionTimeoutMs = 100;
inline constexpr int kScd30TransactionTimeoutMs = 250;
inline constexpr std::uint32_t kScd30ClockHz = 50'000;
inline constexpr std::uint32_t kScd30SclWaitUs = 200'000;

inline constexpr std::uint8_t kSensorI2cController = 0;
inline constexpr std::uint8_t kSystemI2cController = 1;
inline constexpr std::uint8_t kSensorLogicalBusId = 0;
static_assert(SOC_HP_I2C_NUM == 2U);
static_assert(kSensorI2cController != kSystemI2cController);

inline constexpr I2cBusHardwareProfile kSensorI2cBusHardware{
    .controller = kSensorI2cController,
    .sda_gpio = static_cast<std::uint8_t>(CONFIG_ENENRA_SENSOR_I2C_SDA_GPIO),
    .scl_gpio = static_cast<std::uint8_t>(CONFIG_ENENRA_SENSOR_I2C_SCL_GPIO),
    .enable_internal_pullups = CONFIG_ENENRA_SENSOR_I2C_INTERNAL_PULLUPS,
};

inline constexpr I2cBusHardwareProfile kSystemI2cBusHardware{
    .controller = kSystemI2cController,
    .sda_gpio = static_cast<std::uint8_t>(CONFIG_ENENRA_SYSTEM_I2C_SDA_GPIO),
    .scl_gpio = static_cast<std::uint8_t>(CONFIG_ENENRA_SYSTEM_I2C_SCL_GPIO),
    .enable_internal_pullups = CONFIG_ENENRA_SYSTEM_I2C_INTERNAL_PULLUPS,
};

#if CONFIG_ENENRA_DRIVER_VEML7700
inline constexpr I2cEndpointProfile kVeml7700Endpoint{
    .address = 0x10,
    .scl_speed_hz = 400'000,
    .transaction_timeout_ms = kDefaultTransactionTimeoutMs,
};
#endif

#if CONFIG_ENENRA_OUTPUT_SSD1306
inline constexpr I2cEndpointProfile kSsd1306Endpoint{
    .address = 0x3C,
    .scl_speed_hz = CONFIG_ENENRA_SYSTEM_I2C_CLOCK_HZ,
    .transaction_timeout_ms = kDefaultTransactionTimeoutMs,
};
#endif

#if CONFIG_ENENRA_DRIVER_SCD4X
inline constexpr auto kScd4xProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x62}});
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
inline constexpr auto kSht4xProbeEndpoints = std::to_array<core::ProbeEndpoint>(
    {{kSensorLogicalBusId, 0x44}, {kSensorLogicalBusId, 0x45}, {kSensorLogicalBusId, 0x46}});
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
inline constexpr auto kScd30ProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x61}});
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
inline constexpr auto kBme280Bmp280ProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x76}, {kSensorLogicalBusId, 0x77}});
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
inline constexpr auto kBmp58xProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x46}, {kSensorLogicalBusId, 0x47}});
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
inline constexpr auto kSgp30ProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x58}});
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
inline constexpr auto kSgp4xProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x59}});
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
inline constexpr auto kSfa4xProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x5D}});
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
inline constexpr auto kSps30ProbeEndpoints =
    std::to_array<core::ProbeEndpoint>({{kSensorLogicalBusId, 0x69}});
#endif

// The provider count includes both claims on 0x46, but the transport owns one physical handle.
#if CONFIG_ENENRA_DRIVER_SHT4X && CONFIG_ENENRA_DRIVER_BMP58X
inline constexpr std::size_t kSharedEndpointCount = 1U;
#else
inline constexpr std::size_t kSharedEndpointCount = 0U;
#endif
inline constexpr std::array<I2cEndpointProfile,
                            core::kSensorEndpointCapacity - kSharedEndpointCount>
    kI2cEndpointProfiles{{
#if CONFIG_ENENRA_DRIVER_SHT4X
        {.address = 0x44,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
        {.address = 0x45,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X || CONFIG_ENENRA_DRIVER_BMP58X
        {.address = 0x46,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
        {.address = 0x47,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
        {.address = 0x58,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
        {.address = 0x59,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
        {.address = 0x5D,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
        {.address = 0x61,
         .scl_speed_hz = kScd30ClockHz,
         .scl_wait_us = kScd30SclWaitUs,
         .transaction_timeout_ms = kScd30TransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
        {.address = 0x62,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
        {.address = 0x69,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
        {.address = 0x76,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
        {.address = 0x77,
         .scl_speed_hz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
         .transaction_timeout_ms = kDefaultTransactionTimeoutMs},
#endif
    }};

inline constexpr auto kParticulateCapabilities = std::to_array<core::CapabilityId>({
    core::CapabilityId::pm_mass_concentration_1_0,
    core::CapabilityId::pm_mass_concentration_2_5,
    core::CapabilityId::pm_mass_concentration_4_0,
    core::CapabilityId::pm_mass_concentration_10,
    core::CapabilityId::pm_number_concentration_0_5,
    core::CapabilityId::pm_number_concentration_1_0,
    core::CapabilityId::pm_number_concentration_2_5,
    core::CapabilityId::pm_number_concentration_4_0,
    core::CapabilityId::pm_number_concentration_10,
    core::CapabilityId::typical_particle_size,
});

}  // namespace enenra::station::profile
