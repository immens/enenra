#include "enenra/presentation/display_ui.h"

#include <cstdint>

#include "enenra/ui/design_tokens.h"

namespace enenra::presentation {
namespace {

[[nodiscard]] constexpr lv_color_t color(const std::uint32_t rgb888) noexcept {
  const auto red = static_cast<std::uint8_t>((rgb888 >> 16U) & 0xFFU);
  const auto green = static_cast<std::uint8_t>((rgb888 >> 8U) & 0xFFU);
  const auto blue = static_cast<std::uint8_t>(rgb888 & 0xFFU);
  return LV_COLOR_MAKE(red, green, blue);
}

void make_plain(lv_obj_t* const object) noexcept {
  lv_obj_remove_style_all(object);
  lv_obj_set_style_border_width(object, 0, LV_PART_MAIN);
  lv_obj_set_style_outline_width(object, 0, LV_PART_MAIN);
  lv_obj_set_style_shadow_width(object, 0, LV_PART_MAIN);
}

}  // namespace

bool DisplayUi::create(lv_display_t* const display, const ActivationCallback activation_callback,
                       void* const activation_context) noexcept {
  if (display == nullptr || button_ != nullptr) {
    return false;
  }

  activation_callback_ = activation_callback;
  activation_context_ = activation_context;
  lv_display_set_default(display);

  lv_obj_t* const screen = lv_obj_create(nullptr);
  if (screen == nullptr) {
    return false;
  }
  make_plain(screen);
  lv_obj_set_style_bg_color(screen, color(ui::tokens::kCanvas), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* const brand = lv_label_create(screen);
  lv_label_set_text_static(brand, "ENENRA / DISPLAY WORKBENCH");
  lv_obj_set_style_text_color(brand, color(ui::tokens::kMuted), LV_PART_MAIN);
  lv_obj_align(brand, LV_ALIGN_TOP_LEFT, 20, 18);

  lv_obj_t* const title = lv_label_create(screen);
  lv_label_set_text_static(title, "LVGL RENDER PATH");
  lv_obj_set_style_text_color(title, color(ui::tokens::kText), LV_PART_MAIN);
  lv_obj_align(title, LV_ALIGN_TOP_LEFT, 20, 54);

  lv_obj_t* const detail = lv_label_create(screen);
  lv_label_set_text_static(detail, "480 x 320 | RGB565 | PSRAM BUFFERS");
  lv_obj_set_style_text_color(detail, color(ui::tokens::kTextSecondary), LV_PART_MAIN);
  lv_obj_align(detail, LV_ALIGN_TOP_LEFT, 20, 82);

  button_ = lv_button_create(screen);
  if (button_ == nullptr) {
    lv_obj_delete(screen);
    return false;
  }
  make_plain(button_);
  lv_obj_set_size(button_, 300, 92);
  lv_obj_align(button_, LV_ALIGN_CENTER, 0, 34);
  lv_obj_set_style_radius(button_, 14, LV_PART_MAIN);
  lv_obj_set_style_bg_color(button_, color(ui::tokens::kPanel), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(button_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(button_, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(button_, color(ui::tokens::kAccent), LV_PART_MAIN);
  lv_obj_set_style_border_opa(button_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_add_event_cb(button_, handle_button_event, LV_EVENT_CLICKED, this);

  button_label_ = lv_label_create(button_);
  if (button_label_ == nullptr) {
    lv_obj_delete(screen);
    button_ = nullptr;
    return false;
  }
  lv_label_set_text_static(button_label_, "DISPLAY PATH READY");
  lv_obj_set_style_text_color(button_label_, color(ui::tokens::kAccent), LV_PART_MAIN);
  lv_obj_center(button_label_);

  lv_obj_t* const hint = lv_label_create(screen);
  lv_label_set_text_static(hint, "Tap the panel to validate the touch path");
  lv_obj_set_style_text_color(hint, color(ui::tokens::kMuted), LV_PART_MAIN);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -20);

  lv_screen_load(screen);
  return true;
}

void DisplayUi::handle_button_event(lv_event_t* const event) noexcept {
  if (event == nullptr || lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }
  auto* const self = static_cast<DisplayUi*>(lv_event_get_user_data(event));
  if (self == nullptr || self->button_ == nullptr || self->button_label_ == nullptr) {
    return;
  }

  self->activated_ = true;
  lv_label_set_text_static(self->button_label_, "TOUCH PATH READY");
  lv_obj_set_style_bg_color(self->button_, color(ui::tokens::kAccent), LV_PART_MAIN);
  lv_obj_set_style_text_color(self->button_label_, color(ui::tokens::kCanvas), LV_PART_MAIN);
  if (self->activation_callback_ != nullptr) {
    self->activation_callback_(self->activation_context_);
  }
}

}  // namespace enenra::presentation
