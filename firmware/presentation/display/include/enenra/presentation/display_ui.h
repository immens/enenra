#pragma once

/// @file
/// @brief Platform-neutral LVGL composition for the final 480x320 display.

#include "lvgl.h"

namespace enenra::presentation {

/// Minimal shared target/simulator screen used to prove the display and touch paths.
class DisplayUi final {
 public:
  using ActivationCallback = void (*)(void* context) noexcept;

  [[nodiscard]] bool create(lv_display_t* display, ActivationCallback activation_callback = nullptr,
                            void* activation_context = nullptr) noexcept;
  [[nodiscard]] bool activated() const noexcept { return activated_; }

 private:
  static void handle_button_event(lv_event_t* event) noexcept;

  lv_obj_t* button_{};
  lv_obj_t* button_label_{};
  ActivationCallback activation_callback_{};
  void* activation_context_{};
  bool activated_{};
};

}  // namespace enenra::presentation
