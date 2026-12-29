#pragma once

/// @file
/// @brief AI-S3 N16R8 carrier wiring and controller assignments for the station.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "hal/gpio_types.h"
#include "hal/ledc_types.h"
#include "hal/spi_types.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"

namespace enenra::station {

/// Physical controller and wiring shared by all endpoints on one bus.
struct I2cBusHardwareProfile {
  std::uint8_t controller{};
  std::uint8_t sda_gpio{};
  std::uint8_t scl_gpio{};
  bool enable_internal_pullups{};
};

namespace board {

inline constexpr char kName[] = "ai-s3-devkitc1-n16r8";
// Project wiring revision. The carrier manufacturer's PCB revision is unknown.
inline constexpr char kHardwareRevision[] = "PoC";
inline constexpr std::string_view kFlashSize = "16MB";
inline constexpr std::size_t kPsramBytes = 8U * 1024U * 1024U;
// esp_psram_get_size() reports usable capacity. The S3 reserves 1/16 for ECC.
#if CONFIG_SPIRAM_ECC_ENABLE
inline constexpr std::size_t kUsablePsramBytes = kPsramBytes * 15U / 16U;
#else
inline constexpr std::size_t kUsablePsramBytes = kPsramBytes;
#endif

static_assert(CONFIG_IDF_TARGET_ESP32S3);
static_assert(kFlashSize == CONFIG_ESPTOOLPY_FLASHSIZE, "N16R8 requires 16 MiB flash");
static_assert(CONFIG_SPIRAM_MODE_OCT && CONFIG_SPIRAM_SPEED == 80,
              "N16R8 requires octal PSRAM at 80 MHz");

inline constexpr I2cBusHardwareProfile kSensorI2cBus{
    .controller = 0,
    .sda_gpio = 5,
    .scl_gpio = 6,
#ifdef CONFIG_ENENRA_SENSOR_I2C_INTERNAL_PULLUPS
    .enable_internal_pullups = true,
#endif
};
inline constexpr I2cBusHardwareProfile kSystemI2cBus{
    .controller = 1,
    .sda_gpio = 15,
    .scl_gpio = 7,
#ifdef CONFIG_ENENRA_SYSTEM_I2C_INTERNAL_PULLUPS
    .enable_internal_pullups = true,
#endif
};
static_assert(kSensorI2cBus.controller < SOC_HP_I2C_NUM &&
              kSystemI2cBus.controller < SOC_HP_I2C_NUM &&
              kSensorI2cBus.controller != kSystemI2cBus.controller);
inline constexpr int kSensorI2cClockHz = CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ;
inline constexpr std::uint32_t kSystemI2cClockHz = 400'000;
inline constexpr int kI2cTimeoutMs = 100;

// Waveshare 29318: ST7796 and microSD share SPI2. FT6336U uses the system I2C bus.
inline constexpr spi_host_device_t kSpiHost = SPI2_HOST;
inline constexpr gpio_num_t kMiso = GPIO_NUM_42;
inline constexpr gpio_num_t kMosi = GPIO_NUM_2;
inline constexpr gpio_num_t kSclk = GPIO_NUM_1;
inline constexpr gpio_num_t kSdCs = GPIO_NUM_38;
inline constexpr gpio_num_t kLcdCs = GPIO_NUM_39;
inline constexpr gpio_num_t kLcdDc = GPIO_NUM_41;
inline constexpr gpio_num_t kLcdReset = GPIO_NUM_40;
inline constexpr std::uint32_t kPixelClockHz = 40'000'000;
inline constexpr gpio_num_t kTouchInterrupt = GPIO_NUM_17;
inline constexpr gpio_num_t kTouchReset = GPIO_NUM_16;
inline constexpr gpio_num_t kLcdBacklight = GPIO_NUM_18;
inline constexpr ledc_mode_t kPwmMode = LEDC_LOW_SPEED_MODE;
inline constexpr ledc_channel_t kPwmChannel = LEDC_CHANNEL_0;
inline constexpr ledc_timer_t kPwmTimer = LEDC_TIMER_0;

// RMT allocates its TX channel dynamically. The bootloader owns the reset input.
inline constexpr gpio_num_t kRgbData = GPIO_NUM_48;
inline constexpr gpio_num_t kFactoryReset = GPIO_NUM_8;
static_assert(CONFIG_BOOTLOADER_NUM_PIN_FACTORY_RESET == kFactoryReset &&
                  CONFIG_BOOTLOADER_FACTORY_RESET_PIN_LOW && CONFIG_BOOTLOADER_HOLD_TIME_GPIO == 3,
              "Reset wiring must match the panel instructions");
static_assert(CONFIG_ESP_CONSOLE_UART_NUM == 0 && CONFIG_ESP_CONSOLE_UART_TX_GPIO == 43 &&
              CONFIG_ESP_CONSOLE_UART_RX_GPIO == 44);

// Only exposed, non-strapping pins outside USB, UART0 and module memory are usable.
[[nodiscard]] consteval bool valid_wiring() {
  std::array<bool, 49> used{};
  for (const int pin : std::to_array<int>(
           {kSensorI2cBus.sda_gpio, kSensorI2cBus.scl_gpio, kSystemI2cBus.sda_gpio,
            kSystemI2cBus.scl_gpio, kMiso, kMosi, kSclk, kSdCs, kLcdCs, kLcdDc, kLcdReset,
            kTouchInterrupt, kTouchReset, kLcdBacklight, kFactoryReset, kRgbData})) {
    const bool available = pin == 1 || pin == 2 || (pin >= 4 && pin <= 18) || pin == 21 ||
                           (pin >= 38 && pin <= 42) || pin == 47 || pin == 48;
    if (!available || used[pin]) {
      return false;
    }
    used[pin] = true;
  }
  return true;
}
static_assert(valid_wiring(), "AI-S3 GPIO conflict or reserved pin in the board profile");

}  // namespace board
}  // namespace enenra::station
