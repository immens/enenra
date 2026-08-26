#include "enenra/presentation/rgb_led.h"

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"

namespace enenra::presentation {
namespace {

constexpr char kLogTag[] = "rgb";
constexpr std::uint32_t kResolutionHz = 10'000'000U;
constexpr core::MonotonicTimeMs kBusyRetryMs = 1;

constexpr rmt_symbol_word_t kZero{
    .duration0 = 3,
    .level0 = 1,
    .duration1 = 9,
    .level1 = 0,
};
constexpr rmt_symbol_word_t kOne{
    .duration0 = 9,
    .level0 = 1,
    .duration1 = 3,
    .level1 = 0,
};
constexpr rmt_symbol_word_t kReset{
    .duration0 = 400,
    .level0 = 0,
    .duration1 = 400,
    .level1 = 0,
};

// Parameter order is fixed by rmt_encode_simple_cb_t.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
[[nodiscard]] std::size_t encode_pixel(const void* const data, const std::size_t data_size,
                                       const std::size_t symbols_written,
                                       const std::size_t symbols_free,
                                       rmt_symbol_word_t* const symbols, bool* const done,
                                       void* const callback_context) noexcept {
  static_cast<void>(callback_context);
  if (symbols_free < 8U) {
    return 0U;
  }
  const std::size_t byte_index = symbols_written / 8U;
  if (byte_index >= data_size) {
    symbols[0] = kReset;
    *done = true;
    return 1U;
  }

  const auto* const bytes = static_cast<const std::uint8_t*>(data);
  std::size_t output_index = 0U;
  for (std::uint8_t mask = 0x80U; mask != 0U; mask >>= 1U) {
    symbols[output_index++] = (bytes[byte_index] & mask) != 0U ? kOne : kZero;
  }
  return output_index;
}

}  // namespace

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool RgbStatusOutput::initialize(const core::MonotonicTimeMs now_ms) noexcept {
  if (initialized()) {
    return true;
  }
  // Kconfig constrains this board GPIO to the ESP32-S3 range [0, 48]. Clang's generic enum
  // model does not see the target-specific upper enumerators while analysing this cast.
  const rmt_tx_channel_config_t channel_config{
      // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
      .gpio_num = static_cast<gpio_num_t>(CONFIG_ENENRA_RGB_DATA_GPIO),
      .clk_src = RMT_CLK_SRC_DEFAULT,
      .resolution_hz = kResolutionHz,
      .mem_block_symbols = 64,
      .trans_queue_depth = 1,
      .intr_priority = 0,
      .flags = {},
  };
  esp_err_t status = rmt_new_tx_channel(&channel_config, &channel_);
  if (status == ESP_OK) {
    const rmt_simple_encoder_config_t encoder_config{
        .callback = encode_pixel,
        .arg = nullptr,
        .min_chunk_size = 8,
    };
    status = rmt_new_simple_encoder(&encoder_config, &encoder_);
  }
  if (status == ESP_OK) {
    const rmt_tx_event_callbacks_t callbacks{.on_trans_done = transmission_done};
    status = rmt_tx_register_event_callbacks(channel_, &callbacks, this);
  }
  if (status == ESP_OK) {
    status = rmt_enable(channel_);
  }
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=rgb.initialization_failed gpio=%d detail=0x%08" PRIX32,
             CONFIG_ENENRA_RGB_DATA_GPIO, static_cast<std::uint32_t>(status));
    shutdown();
    return false;
  }

  projector_.update(nullptr, {}, now_ms);
  next_action_ms_ = now_ms;
  service(now_ms);
  ESP_LOGI(kLogTag, "event=rgb.initialized gpio=%d pixels=%d brightness_level=%d",
           CONFIG_ENENRA_RGB_DATA_GPIO, CONFIG_ENENRA_RGB_PIXEL_COUNT,
           CONFIG_ENENRA_RGB_BRIGHTNESS_LEVEL);
  return true;
}

void RgbStatusOutput::set_brightness_level(const IndicatorBrightnessLevel level,
                                           const core::MonotonicTimeMs now_ms) noexcept {
  projector_.set_brightness_level(level, now_ms);
  service(now_ms);
}

void RgbStatusOutput::publish(const core::StationSnapshot* const snapshot,
                              const core::MonotonicTimeMs now_ms) noexcept {
  projector_.update(snapshot, system_faults_, now_ms);
  service(now_ms);
}

void RgbStatusOutput::set_system_faults(const RgbSystemFaults faults,
                                        const core::MonotonicTimeMs now_ms) noexcept {
  system_faults_ = faults;
  projector_.update(nullptr, system_faults_, now_ms);
  service(now_ms);
}

void RgbStatusOutput::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized()) {
    next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
    return;
  }

  const RgbStatusFrame current = projector_.frame(now_ms);
  next_action_ms_ = current.next_transition_ms;
  const RgbChannels physical = current.channels;
  if (has_submitted_frame_ && physical == submitted_channels_) {
    return;
  }

  if (transmission_pending_.test(std::memory_order_acquire)) {
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kBusyRetryMs);
    return;
  }
  if (!submit(physical)) {
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kBusyRetryMs);
    return;
  }
}

void RgbStatusOutput::shutdown() noexcept {
  if (channel_ != nullptr) {
    static_cast<void>(rmt_disable(channel_));
  }
  if (encoder_ != nullptr) {
    static_cast<void>(rmt_del_encoder(encoder_));
    encoder_ = nullptr;
  }
  if (channel_ != nullptr) {
    static_cast<void>(rmt_del_channel(channel_));
    channel_ = nullptr;
  }
  transmission_pending_.clear(std::memory_order_release);
  has_submitted_frame_ = false;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
}

core::MonotonicTimeMs RgbStatusOutput::next_action_ms() const noexcept { return next_action_ms_; }

bool RgbStatusOutput::transmission_done(rmt_channel_handle_t const channel,
                                        const rmt_tx_done_event_data_t* const event,
                                        void* const context) noexcept {
  static_cast<void>(channel);
  static_cast<void>(event);
  auto* const output = static_cast<RgbStatusOutput*>(context);
  output->transmission_pending_.clear(std::memory_order_release);
  return false;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool RgbStatusOutput::submit(const RgbChannels channels) noexcept {
  const std::array<std::uint8_t, 3> pixel{channels.green, channels.red, channels.blue};
  for (std::size_t offset = 0; offset < payload_.size(); offset += pixel.size()) {
    payload_[offset] = pixel[0];
    payload_[offset + 1U] = pixel[1];
    payload_[offset + 2U] = pixel[2];
  }
  const rmt_transmit_config_t transmit_config{
      .loop_count = 0,
      .flags = {.eot_level = 0, .queue_nonblocking = 1},
  };
  static_cast<void>(transmission_pending_.test_and_set(std::memory_order_release));
  const esp_err_t status =
      rmt_transmit(channel_, encoder_, payload_.data(), payload_.size(), &transmit_config);
  if (status != ESP_OK) {
    transmission_pending_.clear(std::memory_order_release);
    ESP_LOGE(kLogTag, "event=rgb.transmit_failed detail=0x%08" PRIX32,
             static_cast<std::uint32_t>(status));
    return false;
  }
  submitted_channels_ = channels;
  has_submitted_frame_ = true;
  return true;
}

}  // namespace enenra::presentation
