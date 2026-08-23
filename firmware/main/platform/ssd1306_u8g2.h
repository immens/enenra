#pragma once

/// @file
/// @brief Target-only U8g2 transport and renderer for the temporary SSD1306 summary.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "sdkconfig.h"

#if CONFIG_ENENRA_SERVICE_NETWORK
#include "enenra/presentation/ssd1306_bootstrap.h"
#endif
#include "enenra/presentation/ssd1306_summary.h"
#include "platform/esp_i2c_bus.h"
#include "u8g2.h"

namespace enenra::station {

/// Bounded U8g2 renderer using one page buffer and a shared local-system I2C endpoint.
///
/// publish() coalesces the newest complete model; publish_bootstrap() temporarily replaces it with
/// the local-only captive credentials/state and clears that secret-bearing frame when no longer
/// applicable. service() performs bounded transfers for changed content and the two accepted
/// summary effects. The object creates no task, queue, timer, or project-owned dynamic allocation.
/// A missing or failed temporary display disables this output only.
class Ssd1306U8g2Output final {
 public:
  [[nodiscard]] bool initialize(EspI2cMasterBus& bus, const I2cEndpointProfile& endpoint,
                                core::MonotonicTimeMs now_ms) noexcept;
  void publish(const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms) noexcept;
#if CONFIG_ENENRA_SERVICE_NETWORK
  void publish_bootstrap(const network::NetworkBootstrapPresentationSnapshot* snapshot,
                         core::MonotonicTimeMs now_ms) noexcept;
#endif
  void service(core::MonotonicTimeMs now_ms) noexcept;
  void shutdown() noexcept;

  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept;
  [[nodiscard]] bool initialized() const noexcept { return initialized_; }

 private:
  // U8g2's upstream C configuration omits its optional user-pointer field. The target owns exactly
  // one SSD1306 output, so one non-owning callback owner avoids changing the third-party ABI or
  // allocating callback context dynamically.
  static Ssd1306U8g2Output* callback_output_;

  static constexpr std::size_t kMaximumTransferBytes = 132;
  static constexpr core::MonotonicTimeMs kMinimumFrameIntervalMs =
      presentation::Ssd1306SummaryProjector::kMarqueeStepMs;

  [[nodiscard]] static std::uint8_t byte_callback(u8x8_t* u8x8, std::uint8_t message,
                                                  std::uint8_t argument, void* data) noexcept;
  [[nodiscard]] static std::uint8_t delay_callback(u8x8_t* u8x8, std::uint8_t message,
                                                   std::uint8_t argument, void* data) noexcept;
  [[nodiscard]] bool render(const presentation::Ssd1306TextFrame& frame) noexcept;

  presentation::Ssd1306SummaryContent content_{};
#if CONFIG_ENENRA_SERVICE_NETWORK
  presentation::Ssd1306TextFrame bootstrap_frame_{};
#endif
  presentation::Ssd1306TextFrame rendered_frame_{};
  u8g2_t u8g2_{};
  EspI2cMasterBus* bus_{};
  EspI2cEndpoint endpoint_{};
  std::array<std::uint8_t, kMaximumTransferBytes> transfer_{};
  std::size_t transfer_size_{};
  core::MonotonicTimeMs scheduled_frame_ms_{std::numeric_limits<core::MonotonicTimeMs>::max()};
  core::MonotonicTimeMs last_frame_ms_{};
  core::MonotonicTimeMs animation_started_ms_{};
  core::IoResult last_io_;
  bool initialized_{};
  bool has_content_{};
#if CONFIG_ENENRA_SERVICE_NETWORK
  bool has_bootstrap_{};
#endif
  bool has_rendered_frame_{};
  bool transfer_failed_{};
};

}  // namespace enenra::station
