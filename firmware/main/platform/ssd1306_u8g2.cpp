#include "platform/ssd1306_u8g2.h"

#include <algorithm>
#include <cinttypes>
#include <cstring>
#include <span>

#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace enenra::station {
namespace {

constexpr char kLogTag[] = "ssd1306";
constexpr std::uint8_t kAddress7Bit = 0x3C;
constexpr std::uint8_t kAddress8BitWrite = kAddress7Bit << 1U;
constexpr std::uint8_t kDisplayWidthPixels = 128U;
constexpr std::uint8_t kExpectedFontAdvancePixels = 5U;

}  // namespace

Ssd1306U8g2Output* Ssd1306U8g2Output::callback_output_ = nullptr;

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Ssd1306U8g2Output::initialize(EspI2cMasterBus& bus, const I2cEndpointProfile& endpoint,
                                   const core::MonotonicTimeMs now_ms) noexcept {
  if (initialized_ || endpoint.address != kAddress7Bit || !bus.initialized()) {
    return false;
  }
  const core::IoResult probe = bus.probe(endpoint.address, endpoint.transaction_timeout_ms);
  if (probe.status != core::IoStatus::ok) {
    ESP_LOGE(kLogTag,
             "event=display.probe_failed controller=1 address=0x%02X status=%u detail=0x%08" PRIX32,
             endpoint.address, static_cast<unsigned>(probe.status), probe.detail);
    return false;
  }
  ESP_LOGI(kLogTag, "event=display.probed controller=1 address=0x%02X wire_address=0x%02X",
           endpoint.address, kAddress8BitWrite);

  if (!bus.add_endpoint(endpoint, endpoint_)) {
    return false;
  }
  bus_ = &bus;
  u8g2_Setup_ssd1306_i2c_128x64_noname_1(&u8g2_, U8G2_R0, byte_callback, delay_callback);
  if (callback_output_ != nullptr && callback_output_ != this) {
    EspI2cMasterBus::remove_endpoint(endpoint_);
    bus_ = nullptr;
    return false;
  }
  callback_output_ = this;
  u8g2_SetI2CAddress(&u8g2_, kAddress8BitWrite);
  transfer_failed_ = false;
  u8g2_InitDisplay(&u8g2_);
  u8g2_SetPowerSave(&u8g2_, 0U);
  u8g2_SetContrast(&u8g2_, CONFIG_ENENRA_SSD1306_CONTRAST);
  u8g2_SetFont(&u8g2_, u8g2_font_5x7_tr);
  u8g2_SetFontPosTop(&u8g2_);
  const std::uint8_t font_advance_pixels = u8g2_GetMaxCharWidth(&u8g2_);
  const std::size_t row_width_pixels =
      presentation::Ssd1306TextFrame::kMaximumCharactersPerRow * font_advance_pixels;
  if (font_advance_pixels != kExpectedFontAdvancePixels || row_width_pixels > kDisplayWidthPixels) {
    ESP_LOGE(kLogTag,
             "event=display.font_geometry_invalid columns=%zu advance_pixels=%u row_pixels=%zu"
             " display_pixels=%u",
             presentation::Ssd1306TextFrame::kMaximumCharactersPerRow, font_advance_pixels,
             row_width_pixels, kDisplayWidthPixels);
    shutdown();
    return false;
  }
  initialized_ = !transfer_failed_;
  if (!initialized_ || !render({})) {
    ESP_LOGE(kLogTag,
             "event=display.initialization_failed address=0x%02X status=%u detail=0x%08" PRIX32,
             endpoint.address, static_cast<unsigned>(last_io_.status), last_io_.detail);
    shutdown();
    return false;
  }
  rendered_frame_ = {};
  has_rendered_frame_ = true;
  last_frame_ms_ = now_ms;
  animation_started_ms_ = now_ms;
  ESP_LOGI(
      kLogTag,
      "event=display.initialized controller=1 address=0x%02X width=128 height=64 clock=%" PRIu32
      "Hz contrast=%d page_buffer_bytes=128 columns=%zu font_advance_pixels=%u row_pixels=%zu",
      endpoint.address, endpoint.scl_speed_hz, CONFIG_ENENRA_SSD1306_CONTRAST,
      presentation::Ssd1306TextFrame::kMaximumCharactersPerRow, font_advance_pixels,
      row_width_pixels);
  return true;
}

void Ssd1306U8g2Output::publish(const core::StationSnapshot* const snapshot,
                                const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_) {
    return;
  }
  presentation::Ssd1306SummaryContent next_content{};
  const bool has_next_content =
      presentation::Ssd1306SummaryProjector::project(snapshot, next_content);
  if (has_next_content == has_content_ && next_content == content_) {
    return;
  }
  const bool animation_changed =
      has_next_content != has_content_ ||
      !presentation::Ssd1306SummaryProjector::same_animation_identity(content_, next_content);
  content_ = next_content;
  has_content_ = has_next_content;
  if (animation_changed) {
    animation_started_ms_ = now_ms;
  }
  const core::MonotonicTimeMs content_deadline =
      std::max(now_ms, core::monotonic_deadline_after(last_frame_ms_, kMinimumFrameIntervalMs));
  scheduled_frame_ms_ = std::min(scheduled_frame_ms_, content_deadline);
}

#if CONFIG_ENENRA_SERVICE_NETWORK
void Ssd1306U8g2Output::publish_bootstrap(
    const network::NetworkBootstrapPresentationSnapshot* const snapshot,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_) {
    return;
  }
  presentation::Ssd1306TextFrame next_frame{};
  const bool has_next_bootstrap =
      presentation::Ssd1306BootstrapProjector::project(snapshot, next_frame);
  if (has_next_bootstrap == has_bootstrap_ && next_frame == bootstrap_frame_) {
    return;
  }
  bootstrap_frame_ = has_next_bootstrap ? next_frame : presentation::Ssd1306TextFrame{};
  has_bootstrap_ = has_next_bootstrap;
  // Bootstrap changes are infrequent and may add or withdraw a displayed secret, so do not defer
  // them behind the ordinary summary's animation-rate limit.
  scheduled_frame_ms_ = std::min(scheduled_frame_ms_, now_ms);
}
#endif

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Ssd1306U8g2Output::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_ || now_ms < scheduled_frame_ms_) {
    return;
  }
  presentation::Ssd1306TextFrame frame{};
#if CONFIG_ENENRA_SERVICE_NETWORK
  if (has_bootstrap_) {
    frame = bootstrap_frame_;
  } else
#endif
      if (has_content_) {
    core::MonotonicTimeMs elapsed_ms = core::monotonic_elapsed(now_ms, animation_started_ms_);
    if (elapsed_ms == std::numeric_limits<core::MonotonicTimeMs>::max()) {
      animation_started_ms_ = now_ms;
      elapsed_ms = 0U;
    }
    presentation::Ssd1306SummaryProjector::compose(content_, elapsed_ms, frame);
  }
  if ((!has_rendered_frame_ || frame != rendered_frame_) && !render(frame)) {
    ESP_LOGE(kLogTag, "event=display.render_failed address=0x%02X status=%u detail=0x%08" PRIX32,
             kAddress7Bit, static_cast<unsigned>(last_io_.status), last_io_.detail);
    shutdown();
    return;
  }
  if (!has_rendered_frame_ || frame != rendered_frame_) {
    rendered_frame_ = frame;
    has_rendered_frame_ = true;
    last_frame_ms_ = now_ms;
  }
  scheduled_frame_ms_ =
#if CONFIG_ENENRA_SERVICE_NETWORK
      !has_bootstrap_ &&
#endif
              has_content_ && presentation::Ssd1306SummaryProjector::animates(content_)
          ? core::monotonic_deadline_after(now_ms,
                                           presentation::Ssd1306SummaryProjector::kMarqueeStepMs)
          : std::numeric_limits<core::MonotonicTimeMs>::max();
}

void Ssd1306U8g2Output::shutdown() noexcept {
  initialized_ = false;
  has_content_ = false;
#if CONFIG_ENENRA_SERVICE_NETWORK
  has_bootstrap_ = false;
  bootstrap_frame_ = {};
#endif
  scheduled_frame_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  if (bus_ != nullptr) {
    EspI2cMasterBus::remove_endpoint(endpoint_);
  }
  if (callback_output_ == this) {
    callback_output_ = nullptr;
  }
  bus_ = nullptr;
}

core::MonotonicTimeMs Ssd1306U8g2Output::next_action_ms() const noexcept {
  return initialized_ ? scheduled_frame_ms_ : std::numeric_limits<core::MonotonicTimeMs>::max();
}

// U8g2 fixes this C callback signature; the two adjacent byte parameters cannot be wrapped.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::uint8_t Ssd1306U8g2Output::byte_callback(u8x8_t* const u8x8, const std::uint8_t message,
                                              const std::uint8_t argument,
                                              void* const data) noexcept {
  auto* const output = callback_output_;
  if (output == nullptr) {
    return 0U;
  }
  switch (message) {
    case U8X8_MSG_BYTE_INIT:
    case U8X8_MSG_BYTE_SET_DC:
      return 1U;
    case U8X8_MSG_BYTE_START_TRANSFER:
      output->transfer_size_ = 0U;
      return 1U;
    case U8X8_MSG_BYTE_SEND:
      if (data == nullptr || output->transfer_size_ + argument > output->transfer_.size()) {
        output->transfer_failed_ = true;
        return 0U;
      }
      std::memcpy(output->transfer_.data() + output->transfer_size_, data, argument);
      output->transfer_size_ += argument;
      return 1U;
    case U8X8_MSG_BYTE_END_TRANSFER:
      output->last_io_ = output->endpoint_.write(
          std::span<const std::uint8_t>{output->transfer_}.first(output->transfer_size_));
      output->transfer_size_ = 0U;
      if (output->last_io_.status != core::IoStatus::ok) {
        output->transfer_failed_ = true;
        return 0U;
      }
      return 1U;
    default:
      return 1U;
  }
}

// U8g2 fixes this C callback signature; the two adjacent byte parameters cannot be wrapped.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::uint8_t Ssd1306U8g2Output::delay_callback(u8x8_t* const unused_u8x8,
                                               const std::uint8_t message,  // NOLINT
                                               const std::uint8_t argument,
                                               void* const unused_data) noexcept {
  static_cast<void>(unused_u8x8);
  static_cast<void>(unused_data);
  switch (message) {
    case U8X8_MSG_DELAY_MILLI: {
      const TickType_t ticks = pdMS_TO_TICKS(argument);
      vTaskDelay(argument == 0U ? 0U : std::max<TickType_t>(ticks, 1U));
      return 1U;
    }
    case U8X8_MSG_DELAY_10MICRO:
      esp_rom_delay_us(10U * argument);
      return 1U;
    case U8X8_MSG_DELAY_NANO:
    case U8X8_MSG_DELAY_100NANO:
    case U8X8_MSG_GPIO_AND_DELAY_INIT:
    case U8X8_MSG_GPIO_RESET:
      return 1U;
    default:
      return 1U;
  }
}

bool Ssd1306U8g2Output::render(const presentation::Ssd1306TextFrame& frame) noexcept {
  transfer_failed_ = false;
  u8g2_FirstPage(&u8g2_);
  do {
    for (std::size_t row = 0; row < frame.rows.size(); ++row) {
      static_cast<void>(
          u8g2_DrawStr(&u8g2_, 0U, static_cast<u8g2_uint_t>(row * 8U), frame.rows[row].data()));
    }
  } while (u8g2_NextPage(&u8g2_) != 0U);
  return !transfer_failed_;
}

}  // namespace enenra::station
