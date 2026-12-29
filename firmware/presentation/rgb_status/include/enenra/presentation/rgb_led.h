#pragma once

/// @file
/// @brief Bounded ESP-IDF RMT adapter for a WS2812-compatible status-light chain.

#include <array>
#include <atomic>
#include <cstdint>

#include "driver/rmt_encoder.h"
#include "driver/rmt_tx.h"
#include "enenra/presentation/rgb_status.h"
#include "hal/gpio_types.h"
#include "sdkconfig.h"

namespace enenra::presentation {

/// Owns one asynchronous RMT channel and one build-profile-sized WS2812 payload. The current
/// semantic color is broadcast across the chain; later physical-layout projection can replace that
/// mapping without changing StationModel or the semantic status projector. ESP-IDF's internal
/// channel/encoder allocation is isolated to initialize()/shutdown().
class RgbStatusOutput final {
 public:
  [[nodiscard]] bool initialize(gpio_num_t data_gpio, core::MonotonicTimeMs now_ms) noexcept;
  void set_brightness_level(BrightnessTarget target, core::MonotonicTimeMs now_ms) noexcept;
  /// Supply the current system flags on each tick and a complete model on publication.
  void service(core::MonotonicTimeMs now_ms, RgbSystemFaults faults,
               const core::StationSnapshot* snapshot = nullptr) noexcept;
  void shutdown() noexcept;

  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept;
  [[nodiscard]] bool room_ready(core::MonotonicTimeMs now_ms) const noexcept {
    return projector_.room_ready(now_ms);
  }
  [[nodiscard]] bool initialized() const noexcept { return channel_ != nullptr; }

 private:
  // Signature and parameter order are fixed by rmt_tx_done_callback_t.
  // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
  [[nodiscard]] static bool transmission_done(rmt_channel_handle_t channel,
                                              const rmt_tx_done_event_data_t* event,
                                              void* context) noexcept;
  [[nodiscard]] bool submit(const RgbStatusFrame& frame) noexcept;

  void render(core::MonotonicTimeMs now_ms) noexcept;

  RgbStatusProjector projector_{};
  rmt_channel_handle_t channel_{};
  rmt_encoder_handle_t encoder_{};
  static constexpr std::size_t kPayloadPixels =
      CONFIG_ENENRA_RGB_PIXEL_COUNT == 1 ? 4U : CONFIG_ENENRA_RGB_PIXEL_COUNT;
  std::array<std::uint8_t, 3U * kPayloadPixels> payload_{};
  core::MonotonicTimeMs next_action_ms_{};
  RgbChannels submitted_channels_{};
  // atomic_flag is the standard lock-free ISR/task synchronization primitive.
  std::atomic_flag transmission_pending_ = ATOMIC_FLAG_INIT;
  bool has_submitted_frame_{};
};

}  // namespace enenra::presentation
