#include "enenra/presentation/display_diagnostics_ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <tuple>
#include <utility>

#include "enenra/ui/design_tokens.h"
#include "enenra/ui/icons.h"

LV_FONT_DECLARE(enenra_wifi_passphrase_font);

namespace enenra::presentation {
namespace {

namespace tokens = ui::tokens;

constexpr std::int32_t kInset = 10;
constexpr std::int32_t kBackInset = 18;
constexpr std::int32_t kControlHeight = 62;
constexpr std::int32_t kGap = 6;
constexpr std::int32_t kDetailTop = kBackInset + kControlHeight + kGap;
constexpr std::int32_t kTitleLeft = kBackInset + kControlHeight + 12;

void set_label_text(lv_obj_t* label, const char* text) noexcept {
  if (std::strcmp(lv_label_get_text(label), text) != 0) {
    lv_label_set_text(label, text);
  }
}

void set_pair(lv_obj_t* label, const char* title, const char* value) noexcept {
  DisplayText<96> caption{};
  static_cast<void>(std::snprintf(caption.data(), caption.size(), "%s\n%s", title, value));
  set_label_text(label, caption.data());
}

[[nodiscard]] lv_color_t color(const std::uint32_t value) noexcept { return lv_color_hex(value); }
[[nodiscard]] std::uint32_t tone(const DisplayTone value) noexcept {
  switch (value) {
    case DisplayTone::good:
      return tokens::kAccent;
    case DisplayTone::progress:
      return tokens::kSecondary;
    case DisplayTone::neutral:
      return tokens::kMuted;
    case DisplayTone::failure:
    case DisplayTone::poor:
    case DisplayTone::very_poor:
      return tokens::kFailure;
    default:
      return tokens::kWarning;
  }
}

void set_tone(lv_obj_t* label, const DisplayTone value) noexcept {
  const auto desired = color(tone(value));
  if (!lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), desired)) {
    lv_obj_set_style_text_color(label, desired, LV_PART_MAIN);
  }
}

void plain(lv_obj_t* object, const std::uint32_t background) noexcept {
  lv_obj_remove_style_all(object);
  lv_obj_set_style_bg_color(object, color(background), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(object, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_text_color(object, color(tokens::kText), LV_PART_MAIN);
  lv_obj_set_style_text_font(object, &lv_font_montserrat_18, LV_PART_MAIN);
}

[[nodiscard]] lv_obj_t* label(lv_obj_t* parent, const char* text,
                              const std::uint32_t tone = tokens::kText,
                              const lv_font_t* font = &lv_font_montserrat_18) noexcept {
  lv_obj_t* result = lv_label_create(parent);
  set_label_text(result, text);
  lv_obj_set_width(result, lv_pct(100));
  lv_obj_set_style_text_color(result, color(tone), LV_PART_MAIN);
  lv_obj_set_style_text_font(result, font, LV_PART_MAIN);
  return result;
}

[[nodiscard]] lv_obj_t* panel(lv_obj_t* parent) noexcept {
  lv_obj_t* result = lv_obj_create(parent);
  plain(result, tokens::kPanel);
  lv_obj_set_size(result, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_radius(result, 12, LV_PART_MAIN);
  lv_obj_set_style_pad_all(result, 14, LV_PART_MAIN);
  lv_obj_set_style_pad_row(result, 8, LV_PART_MAIN);
  lv_obj_set_flex_flow(result, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scrollable(result, false);
  return result;
}

[[nodiscard]] lv_obj_t* row(lv_obj_t* parent, lv_obj_t*& caption) noexcept {
  lv_obj_t* result = lv_button_create(parent);
  plain(result, tokens::kRaised);
  lv_obj_set_size(result, lv_pct(100), kControlHeight);
  lv_obj_set_style_radius(result, 10, LV_PART_MAIN);
  caption = label(result, "");
  lv_obj_set_width(caption, lv_pct(83));
  lv_obj_align(caption, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_t* arrow = label(result, LV_SYMBOL_RIGHT, tokens::kMuted);
  lv_obj_set_width(arrow, 18);
  lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -12, 0);
  return result;
}

[[nodiscard]] lv_obj_t* control_button(lv_obj_t* parent, const std::int32_t width,
                                       lv_event_cb_t event, void* context) noexcept {
  auto* button = lv_button_create(parent);
  plain(button, tokens::kRaised);
  lv_obj_set_size(button, width, kControlHeight);
  lv_obj_set_style_bg_color(button, color(tokens::kCanvasGlow), LV_STATE_PRESSED);
  lv_obj_set_style_radius(button, 10, LV_PART_MAIN);
  lv_obj_set_style_opa(button, LV_OPA_50, LV_STATE_DISABLED);
  lv_obj_add_event_cb(button, event, LV_EVENT_CLICKED, context);
  return button;
}

[[nodiscard]] lv_obj_t* navigation(lv_obj_t* parent, const lv_image_dsc_t& icon,
                                   const std::int32_t width, lv_event_cb_t event,
                                   void* context) noexcept {
  auto* button = control_button(parent, width, event, context);
  auto* image = lv_image_create(button);
  lv_image_set_src(image, &icon);
  lv_obj_set_style_image_recolor(image, color(tokens::kText), LV_PART_MAIN);
  lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_center(image);
  return button;
}

[[nodiscard]] lv_obj_t* control(lv_obj_t* parent, const char* text, const std::int32_t width,
                                lv_event_cb_t event, void* context) noexcept {
  auto* button = control_button(parent, width, event, context);
  lv_obj_set_style_border_color(button, color(tokens::kAccent), LV_STATE_CHECKED);
  lv_obj_set_style_border_width(button, 1, LV_STATE_CHECKED);
  auto* caption = label(button, text);
  lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_center(caption);
  return button;
}

void state(lv_obj_t* object, const lv_state_t flag, const bool add) noexcept {
  if (add) {
    lv_obj_add_state(object, flag);
  } else {
    lv_obj_remove_state(object, flag);
  }
}

void hidden(lv_obj_t* object, const bool hide) noexcept {
  if (lv_obj_is_hidden(object) != hide) {
    lv_obj_set_hidden(object, hide);
  }
}

}  // namespace

void DisplayDiagnosticsUi::create(lv_obj_t* root, const DisplayPage page,
                                  const DisplayDiagnosticsView* view,
                                  const DisplayBootstrapView& bootstrap,
                                  lv_obj_t* position_cue) noexcept {
  position_cue_ = position_cue;
  page_ = page;
  detail_ = Detail::none;
  device_page_ = 0;
  reading_page_ = 0;
  view_ = view;
  bootstrap_ = &bootstrap;
  title_ = label(root, "", tokens::kText, &lv_font_montserrat_24);
  back_ = navigation(root, ui::icons::kNavigationBack32, kControlHeight, back, this);
  lv_obj_set_pos(back_, kBackInset, kBackInset);
  body_ = lv_obj_create(root);
  plain(body_, tokens::kCanvas);
  lv_obj_set_width(body_, 320);
  lv_obj_set_style_pad_hor(body_, kInset, LV_PART_MAIN);
  lv_obj_set_style_pad_row(body_, kGap, LV_PART_MAIN);
  lv_obj_set_flex_flow(body_, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scrollable(body_, false);
  device_state_ = nullptr;
  if (page == DisplayPage::devices) {
    device_state_ = label(root, "", tokens::kMuted);
    lv_obj_set_width(device_state_, 320 - kTitleLeft - kInset);
    lv_obj_set_pos(device_state_, kTitleLeft, 50);
  }
  build();
}

void DisplayDiagnosticsUi::field(lv_obj_t* parent, const char* name) noexcept {
  static_cast<void>(label(parent, name, tokens::kMuted));
  values_[value_count_++] = label(parent, "Not available");
}

void DisplayDiagnosticsUi::build() noexcept {
  lv_obj_clean(body_);
  values_.fill(nullptr);
  value_count_ = 0;
  device_rows_.fill(nullptr);
  device_labels_.fill(nullptr);
  device_status_labels_.fill(nullptr);
  heading_ = nullptr;
  description_ = nullptr;
  setup_button_ = nullptr;
  recovery_button_ = nullptr;
  const bool root = detail_ == Detail::none;
  hidden(back_, root);
  if (position_cue_ != nullptr) {
    hidden(position_cue_, !root);
  }
  const auto top = root ? 54 : kDetailTop;
  lv_obj_set_pos(body_, 0, top);
  lv_obj_set_height(body_, (root ? 464 : 472) - top);
  const auto left = root ? kInset : kTitleLeft;
  lv_obj_align(title_, LV_ALIGN_TOP_LEFT, left, root ? 12 : 34);
  lv_obj_set_width(title_, 320 - left - kInset);
  constexpr std::array<const char*, 4> titles{"Status", "System", "Network", "Devices"};
  set_label_text(title_, titles[static_cast<std::size_t>(page_)]);
  if (page_ == DisplayPage::devices) {
    build_devices();
  } else if (detail_ == Detail::bootstrap) {
    build_bootstrap();
  } else if (detail_ == Detail::wifi_start || detail_ == Detail::wifi_stop) {
    build_wifi_confirmation();
  } else if (detail_ == Detail::storage) {
    build_storage_recovery();
  } else if (detail_ == Detail::password) {
    set_label_text(title_, "Device password");
    auto* box = panel(body_);
    heading_ =
        label(box, "Anyone with Web access will be able to change settings.", tokens::kWarning);
    static_cast<void>(label(box,
                            "Wi-Fi, settings and devices stay saved. Hold for 3 seconds, "
                            "release, then confirm."));
    holding_ = false;
    auto* hold = control(body_, "Hold for 3 seconds", 300, hold_password, this);
    lv_obj_set_press_lock(hold, false);
    lv_obj_add_event_cb(hold, hold_password, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(hold, hold_password, LV_EVENT_PRESS_LOST, this);
    recovery_button_ = control(body_, "Remove password", 300, confirm_password, this);
    state(recovery_button_, LV_STATE_DISABLED, true);
  } else if (root) {
    build_root();
  } else {
    lv_obj_t* box = panel(body_);
    lv_obj_set_style_pad_row(box, 5, LV_PART_MAIN);
    switch (detail_) {
      case Detail::time:
        set_label_text(title_, "Time");
        field(box, "Local time");
        field(box, "Date and zone");
        field(box, "Clock source");
        field(box, "Last sync result");
        break;
      case Detail::services:
        set_label_text(title_, "Services");
        field(box, "Weather");
        field(box, "Provider");
        field(box, "MQTT");
        field(box, "Web");
        static_cast<void>(control(body_, "Device password", 300, open_password, this));
        break;
      case Detail::resources:
        set_label_text(title_, "Resources");
        field(box, "Uptime");
        field(box, "Internal heap");
        field(box, "PSRAM");
        field(box, "Station loop (last 30 s)");
        break;
      case Detail::about:
        set_label_text(title_, "About");
        field(box, "Firmware");
        field(box, "Built / UTC");
        field(box, "Platform");
        field(box, "Reset reason");
        field(box, "Project storage");
        static_cast<void>(label(body_,
                                "Experimental DIY monitor.\nNot a certified safety instrument.",
                                tokens::kTextSecondary));
        break;
      case Detail::device:
      case Detail::bootstrap:
      case Detail::wifi_start:
      case Detail::wifi_stop:
      case Detail::password:
      case Detail::storage:
      case Detail::none:
        break;
    }
  }
  render();
}

void DisplayDiagnosticsUi::build_root() noexcept {
  auto* box = panel(body_);
  lv_obj_set_style_pad_row(box, 5, LV_PART_MAIN);
  heading_ = label(box, "Loading diagnostics", tokens::kAccent, &lv_font_montserrat_24);
  description_ = label(box, "", tokens::kTextSecondary);
  hidden(description_, true);
  if (page_ == DisplayPage::system) {
    lv_obj_t* caption = nullptr;
    recovery_button_ = row(body_, caption);
    set_pair(caption, "Storage recovery", "Measurements unavailable");
    set_tone(caption, DisplayTone::warning);
    hidden(recovery_button_, true);
    lv_obj_add_event_cb(recovery_button_, open_recovery, LV_EVENT_CLICKED, this);
    constexpr std::array<const char*, 4> names{"Time", "Services", "Resources", "About"};
    for (std::size_t index = 0; index < names.size(); ++index) {
      lv_obj_t* entry = row(body_, system_labels_[index]);
      set_label_text(system_labels_[index], names[index]);
      links_[index] = {this, index};
      lv_obj_add_event_cb(entry, open, LV_EVENT_CLICKED, &links_[index]);
    }
  } else {
    box = panel(body_);
    lv_obj_set_style_pad_row(box, 5, LV_PART_MAIN);
    field(box, "Network");
    field(box, "Station IP address");
    field(box, "Station hostname");
    lv_obj_t* caption = nullptr;
    setup_button_ = row(body_, caption);
    set_label_text(caption, bootstrap_->available() ? "Wi-Fi setup" : "Wi-Fi recovery");
    lv_obj_add_event_cb(setup_button_, open_setup, LV_EVENT_CLICKED, this);
  }
}

void DisplayDiagnosticsUi::build_bootstrap() noexcept {
  set_label_text(title_, "Wi-Fi setup");
  auto* box = panel(body_);
  field(box, "1. Join this Wi-Fi");
  field(box, "2. Enter this password");
  lv_obj_set_style_text_font(values_[1], &enenra_wifi_passphrase_font, LV_PART_MAIN);
  field(box, "3. Open setup after connecting");
  render_bootstrap();
  static_cast<void>(control(body_, "End Wi-Fi setup", 300, open_wifi_stop, this));
}

void DisplayDiagnosticsUi::render_bootstrap() noexcept {
  value(0, bootstrap_->ssid.data());
  // The label borrows one GUI-owned password buffer and never makes a copy.
  lv_label_set_text_static(values_[1], bootstrap_->passphrase.data());
  value(2, bootstrap_->url[0] == '\0' ? "Use the Wi-Fi sign-in page" : bootstrap_->url.data());
}

void DisplayDiagnosticsUi::refresh_bootstrap() noexcept {
  if (detail_ == Detail::wifi_start && bootstrap_->available()) {
    detail_ = Detail::bootstrap;
    build();
    return;
  }
  if ((detail_ == Detail::bootstrap || detail_ == Detail::wifi_stop) && !bootstrap_->available()) {
    detail_ = Detail::none;
    build();
    return;
  }
  if (detail_ == Detail::bootstrap) {
    render_bootstrap();
  } else if (detail_ == Detail::none && setup_button_ != nullptr) {
    set_label_text(lv_obj_get_child(setup_button_, 0),
                   bootstrap_->available() ? "Wi-Fi setup" : "Wi-Fi recovery");
  }
}

void DisplayDiagnosticsUi::open_setup(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  self.wifi_result_ = WifiSetupResult::none;
  self.detail_ = self.bootstrap_->available() ? Detail::bootstrap : Detail::wifi_start;
  self.build();
}

void DisplayDiagnosticsUi::open_wifi_stop(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  self.wifi_result_ = WifiSetupResult::none;
  self.detail_ = Detail::wifi_stop;
  self.build();
}

void DisplayDiagnosticsUi::build_wifi_confirmation() noexcept {
  const bool start = detail_ == Detail::wifi_start;
  set_label_text(title_, start ? "Wi-Fi recovery" : "End Wi-Fi setup");
  auto* box = panel(body_);
  static_cast<void>(label(box, start ? "Open a temporary Wi-Fi network to change the saved network."
                                     : "Devices joined to setup Wi-Fi will disconnect."));
  if (start) {
    static_cast<void>(
        label(box, "The current connection may briefly restart.", tokens::kTextSecondary));
  }
  description_ = label(box, "", tokens::kWarning);
  setup_button_ = control(body_, start ? "Start Wi-Fi setup" : "Stop setup Wi-Fi", 300,
                          confirm_wifi_setup, this);
  render_wifi_confirmation();
}

void DisplayDiagnosticsUi::render_wifi_confirmation() noexcept {
  const char* message = "";
  if (wifi_pending_) {
    message = "Please wait...";
  } else if (wifi_result_ == WifiSetupResult::busy) {
    message = "Finish the network change first.";
  } else if (wifi_result_ == WifiSetupResult::failed) {
    message = "Could not change setup Wi-Fi. Try again.";
  }
  set_label_text(description_, message);
  hidden(description_, message[0] == '\0');
  state(setup_button_, LV_STATE_DISABLED, wifi_pending_);
}

void DisplayDiagnosticsUi::confirm_wifi_setup(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  if (!self.wifi_pending_) {
    self.wifi_action_ =
        self.detail_ == Detail::wifi_start ? WifiSetupAction::start : WifiSetupAction::stop;
    self.wifi_pending_ = true;
    self.render_wifi_confirmation();
  }
}

WifiSetupAction DisplayDiagnosticsUi::take_wifi_setup_action() noexcept {
  return std::exchange(wifi_action_, WifiSetupAction::none);
}

void DisplayDiagnosticsUi::finish_wifi_setup(const WifiSetupResult result,
                                             const bool network_visible) noexcept {
  wifi_pending_ = false;
  wifi_result_ = result;
  if (network_visible && (detail_ == Detail::wifi_start || detail_ == Detail::wifi_stop)) {
    render_wifi_confirmation();
  }
}

void DisplayDiagnosticsUi::open_password(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  self.detail_ = Detail::password;
  self.build();
}

void DisplayDiagnosticsUi::hold_password(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  if (lv_event_get_code(event) == LV_EVENT_PRESSED) {
    self.holding_ = true;
    self.hold_started_ = lv_tick_get();
    return;
  }
  // CLICKED is delivered on release. Losing the press cancels the entire interval.
  if (std::exchange(self.holding_, false) && lv_event_get_code(event) == LV_EVENT_CLICKED &&
      lv_tick_elaps(self.hold_started_) >= 3'000U) {
    auto* hold = lv_event_get_target_obj(event);
    state(hold, LV_STATE_DISABLED, true);
    set_label_text(lv_obj_get_child(hold, 0), "Hold complete");
    state(self.recovery_button_, LV_STATE_DISABLED, false);
  }
}

void DisplayDiagnosticsUi::confirm_password(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  if (lv_obj_has_state(self.recovery_button_, LV_STATE_DISABLED)) {
    return;
  }
  state(self.recovery_button_, LV_STATE_DISABLED, true);
  state(self.back_, LV_STATE_DISABLED, true);
  self.password_pending_ = true;
  self.password_requested_ = true;
  set_label_text(self.heading_, "Removing password...");
}

bool DisplayDiagnosticsUi::take_password_recovery() noexcept {
  return std::exchange(password_requested_, false);
}

void DisplayDiagnosticsUi::finish_password_recovery(const bool succeeded) noexcept {
  if (!std::exchange(password_pending_, false) || detail_ != Detail::password) {
    return;
  }
  state(back_, LV_STATE_DISABLED, false);
  set_label_text(heading_, succeeded ? "Device changes are not password-protected. Set a new "
                                       "password on the Web."
                                     : "Could not remove password. Go back and try again.");
}

void DisplayDiagnosticsUi::build_storage_recovery() noexcept {
  set_label_text(title_, "Storage recovery");
  auto* box = panel(body_);
  heading_ = label(box, view_->storage_blocker.data(), tokens::kWarning);
  static_cast<void>(label(box, "Measurements unavailable. Restart to retry loading saved data."));
  static_cast<void>(control(body_, "Restart and retry", 300, request_retry, this));

  auto* guidance = panel(body_);
  static_cast<void>(label(guidance, "Physical factory reset", tokens::kText));
  static_cast<void>(label(guidance,
                          "To erase saved data, hold the GPIO8 reset switch for 3 seconds at "
                          "power-on. This clears settings and the accepted inventory.",
                          tokens::kTextSecondary));
}

void DisplayDiagnosticsUi::open_recovery(lv_event_t* event) noexcept {
  static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event))->open_storage_recovery();
}

void DisplayDiagnosticsUi::open_storage_recovery() noexcept {
  if (page_ == DisplayPage::system && view_ != nullptr && view_->storage_blocker[0] != '\0') {
    detail_ = Detail::storage;
    build();
  }
}

void DisplayDiagnosticsUi::request_retry(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  if (self.view_ == nullptr || self.view_->storage_blocker[0] == '\0') {
    return;
  }
  self.storage_retry_ = true;
  auto* button = lv_event_get_target_obj(event);
  set_label_text(lv_obj_get_child(button, 0), "Restarting");
  state(button, LV_STATE_DISABLED, true);
}

bool DisplayDiagnosticsUi::take_storage_retry() noexcept {
  return std::exchange(storage_retry_, false);
}

void DisplayDiagnosticsUi::build_devices() noexcept {
  const bool listing = detail_ == Detail::none;
  if (!listing) {
    lv_obj_align(title_, LV_ALIGN_TOP_LEFT, kTitleLeft, 20);
  }
  hidden(device_state_, listing);
  if (listing) {
    fault_button_ = row(body_, heading_);
    links_.back() = {this, kPageRows};
    lv_obj_add_event_cb(fault_button_, open, LV_EVENT_CLICKED, &links_.back());
    for (std::size_t index = 0; index < kPageRows; ++index) {
      device_rows_[index] = row(body_, device_labels_[index]);
      auto* entry = device_rows_[index];
      lv_obj_set_style_bg_color(entry, color(tokens::kCanvasGlow), LV_STATE_PRESSED);
      auto* arrow = lv_obj_get_child(entry, -1);
      lv_obj_set_style_text_color(arrow, color(tokens::kTextSecondary), LV_PART_MAIN);
      lv_obj_align(device_labels_[index], LV_ALIGN_TOP_LEFT, 12, 9);
      lv_label_set_long_mode(device_labels_[index], LV_LABEL_LONG_CLIP);
      auto* status = label(entry, "", tokens::kMuted);
      lv_obj_set_width(status, lv_pct(83));
      lv_obj_align(status, LV_ALIGN_BOTTOM_LEFT, 12, -9);
      lv_label_set_long_mode(status, LV_LABEL_LONG_CLIP);
      device_status_labels_[index] = status;
      links_[index] = {this, index};
      lv_obj_add_event_cb(entry, open, LV_EVENT_CLICKED, &links_[index]);
    }
    build_pager();
    return;
  }

  auto* tabs = lv_obj_create(body_);
  plain(tabs, tokens::kCanvas);
  lv_obj_set_size(tabs, lv_pct(100), kControlHeight);
  lv_obj_set_scrollable(tabs, false);
  readings_button_ = control(tabs, "Readings", 146, select_device_view, this);
  diagnostics_button_ = control(tabs, "Diagnostics", 146, select_device_view, this);
  lv_obj_align(diagnostics_button_, LV_ALIGN_TOP_RIGHT, 0, 0);
  state(readings_button_, LV_STATE_CHECKED, !device_diagnostics_);
  state(diagnostics_button_, LV_STATE_CHECKED, device_diagnostics_);
  if (device_diagnostics_) {
    auto* box = panel(body_);
    lv_obj_set_style_pad_all(box, 10, LV_PART_MAIN);
    lv_obj_set_style_pad_row(box, 4, LV_PART_MAIN);
    field(box, "Identity");
    field(box, "Last successful reading");
    field(box, "Last driver error");
    field(box, "Acquisition errors");
    field(box, "Manufacturer status");
  } else {
    heading_ = label(body_, "No selected canonical readings", tokens::kMuted);
    static_assert(2U * kPageRows <= std::tuple_size_v<decltype(values_)>);
    for (std::size_t index = 0; index < kPageRows; ++index) {
      auto*& measurement = values_[index];
      auto*& detail = values_[kPageRows + index];
      measurement = label(body_, "");
      detail = label(body_, "", tokens::kMuted);
      lv_obj_set_height(measurement, 22);
      lv_obj_set_height(detail, 57 - 22 - kGap);
    }
    build_pager();
  }
}

void DisplayDiagnosticsUi::build_pager() noexcept {
  pager_ = lv_obj_create(body_);
  plain(pager_, tokens::kCanvas);
  lv_obj_set_size(pager_, lv_pct(100), kControlHeight);
  lv_obj_set_scrollable(pager_, false);
  lv_obj_set_ignore_layout(pager_, true);
  lv_obj_align(pager_, LV_ALIGN_BOTTOM_MID, 0, 0);
  previous_ = navigation(pager_, ui::icons::kNavigationPrevious32, 112, turn_page, this);
  next_ = navigation(pager_, ui::icons::kNavigationNext32, 112, turn_page, this);
  lv_obj_align(next_, LV_ALIGN_RIGHT_MID, 0, 0);
  page_number_ = label(pager_, "");
  lv_obj_set_width(page_number_, 68);
  lv_obj_set_style_text_align(page_number_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_center(page_number_);
}

void DisplayDiagnosticsUi::render_pager(std::size_t& page, const std::size_t count) noexcept {
  const std::size_t pages = (count + kPageRows - 1U) / kPageRows;
  page = pages == 0 ? 0 : std::min(page, pages - 1U);
  hidden(pager_, pages <= 1U);
  state(previous_, LV_STATE_DISABLED, page == 0);
  state(next_, LV_STATE_DISABLED, page + 1U >= pages);
  DisplayText<24> caption{};
  static_cast<void>(std::snprintf(caption.data(), caption.size(), "%zu / %zu", page + 1U, pages));
  set_label_text(page_number_, caption.data());
}

void DisplayDiagnosticsUi::render_device_list(const std::size_t count) noexcept {
  fault_index_ = count;
  std::size_t faults = 0;
  for (std::size_t index = 0; index < count; ++index) {
    if (view_->devices[index].fault) {
      fault_index_ = std::min(fault_index_, index);
      ++faults;
    }
  }
  DisplayText<40> summary{};
  if (faults > 0) {
    const auto& device = view_->devices[fault_index_];
    DisplayText<64> title{};
    static_cast<void>(std::snprintf(title.data(), title.size(), "%s %s", device.model.data(),
                                    device.state.data()));
    static_cast<void>(std::snprintf(summary.data(), summary.size(), "%zu %s attention", faults,
                                    faults == 1U ? "device needs" : "devices need"));
    set_pair(heading_, title.data(), summary.data());
  } else {
    static_cast<void>(std::snprintf(summary.data(), summary.size(), "%zu accepted", count));
    set_pair(heading_, count == 0 ? "No current device snapshot" : "No active device faults",
             summary.data());
  }
  set_tone(heading_, faults > 0 ? DisplayTone::warning : DisplayTone::neutral);
  state(fault_button_, LV_STATE_DISABLED, faults == 0);
  hidden(lv_obj_get_child(fault_button_, -1), faults == 0);
  render_pager(device_page_, count);
  const auto first_index = device_page_ * kPageRows;
  for (std::size_t row_index = 0; row_index < kPageRows; ++row_index) {
    const auto index = first_index + row_index;
    hidden(device_rows_[row_index], index >= count);
    if (index < count) {
      const auto& device = view_->devices[index];
      DisplayText<52> caption{};
      static_cast<void>(std::snprintf(caption.data(), caption.size(), "%s / I2C 0x%02X",
                                      device.state.data(), device.address));
      set_label_text(device_labels_[row_index], device.model.data());
      set_label_text(device_status_labels_[row_index], caption.data());
      set_tone(device_status_labels_[row_index], device.fault ? device.tone : DisplayTone::neutral);
    }
  }
}

void DisplayDiagnosticsUi::render_device_detail(const std::size_t count) noexcept {
  const DisplayDeviceView* selected = nullptr;
  for (std::size_t index = 0; index < count; ++index) {
    if (view_->devices[index].identity == selected_identity_) {
      selected = &view_->devices[index];
      break;
    }
  }
  set_label_text(title_, selected == nullptr ? "Device" : selected->model.data());
  set_label_text(device_state_, selected == nullptr ? "Unavailable" : selected->state.data());
  set_tone(device_state_, selected == nullptr ? DisplayTone::warning : selected->tone);
  if (device_diagnostics_) {
    constexpr const char* unavailable = "Not available";
    value(0, selected == nullptr ? unavailable : selected->identity.data());
    value(1, selected == nullptr ? unavailable : selected->age.data());
    value(2, selected == nullptr ? unavailable : selected->error.data());
    value(3, selected == nullptr ? unavailable : selected->errors.data());
    value(4, selected == nullptr ? unavailable : selected->hardware.data());
    return;
  }
  const std::size_t readings = selected == nullptr ? 0 : selected->reading_count;
  render_pager(reading_page_, readings);
  hidden(heading_, readings != 0);
  const auto first_index = reading_page_ * kPageRows;
  for (std::size_t row_index = 0; row_index < kPageRows; ++row_index) {
    const auto index = first_index + row_index;
    auto* measurement = values_[row_index];
    auto* detail = values_[kPageRows + row_index];
    hidden(measurement, index >= readings);
    hidden(detail, index >= readings);
    if (index < readings) {
      const auto& reading = view_->readings[selected->first_reading + index];
      set_label_text(measurement, reading.measurement.data());
      set_label_text(detail, reading.detail.data());
      set_tone(detail, reading.tone);
    }
  }
}

void DisplayDiagnosticsUi::value(const std::size_t index, const char* text) noexcept {
  if (values_[index] != nullptr) {
    set_label_text(values_[index], text);
  }
}

void DisplayDiagnosticsUi::render() noexcept {
  if (page_ == DisplayPage::devices) {
    const std::size_t count = view_ == nullptr ? 0 : view_->device_count;
    if (detail_ == Detail::none) {
      render_device_list(count);
    } else {
      render_device_detail(count);
    }
    return;
  }
  if (view_ == nullptr) {
    return;
  }
  if (detail_ == Detail::none) {
    render_root();
  } else {
    render_details();
  }
}

void DisplayDiagnosticsUi::render_root() noexcept {
  const auto& view = *view_;
  if (page_ == DisplayPage::system) {
    const bool blocked = view.storage_blocker[0] != '\0';
    hidden(lv_obj_get_parent(heading_), blocked);
    hidden(recovery_button_, !blocked);
    set_label_text(heading_, view.status.data());
    set_tone(heading_, view.tone);
    set_label_text(description_, view.description.data());
    hidden(description_, view.description[0] == '\0');
    constexpr std::array<const char*, 4> names{"Time", "Services", "Resources", "About"};
    const std::array<const char*, 4> summaries{view.clock.data(), "Weather, MQTT, Web",
                                               view.uptime.data(), view.firmware.data()};
    for (std::size_t index = 0; index < names.size(); ++index) {
      set_pair(system_labels_[index], names[index], summaries[index]);
    }
  } else if (page_ == DisplayPage::network) {
    set_label_text(heading_, view.network_status.data());
    set_tone(heading_, view.network_tone);
    set_label_text(description_, view.network_description.data());
    hidden(description_, view.network_description[0] == '\0');
    value(0, view.ssid.data());
    value(1, view.address.data());
    value(2, view.hostname.data());
  }
}

void DisplayDiagnosticsUi::render_details() noexcept {
  const auto& view = *view_;
  switch (detail_) {
    case Detail::time:
      value(0, view.clock.data());
      value(1, view.date_zone.data());
      value(2, view.time_source.data());
      value(3, view.time_sync.data());
      break;
    case Detail::services:
      value(0, view.weather.data());
      value(1, view.provider.data());
      value(2, view.mqtt.data());
      value(3, view.web.data());
      break;
    case Detail::resources:
      value(0, view.uptime.data());
      value(1, view.heap.data());
      value(2, view.psram.data());
      value(3, view.loop.data());
      break;
    case Detail::about:
      value(0, view.firmware.data());
      value(1, view.built.data());
      value(2, view.platform.data());
      value(3, view.reset.data());
      value(4, view.storage.data());
      break;
    case Detail::device:
    case Detail::bootstrap:
    case Detail::wifi_start:
    case Detail::wifi_stop:
    case Detail::password:
    case Detail::none:
      break;
    case Detail::storage:
      set_label_text(heading_, view.storage_blocker.data());
      break;
  }
}

void DisplayDiagnosticsUi::open(lv_event_t* event) noexcept {
  const auto* link = static_cast<const Link*>(lv_event_get_user_data(event));
  auto& self = *link->ui;
  if (self.page_ == DisplayPage::devices) {
    const bool fault = link->index == kPageRows;
    const auto index = fault ? self.fault_index_ : (self.device_page_ * kPageRows) + link->index;
    if (self.view_ == nullptr || index >= self.view_->device_count) {
      return;
    }
    self.selected_identity_ = self.view_->devices[index].identity;
    self.device_diagnostics_ = fault;
    self.reading_page_ = 0;
    self.detail_ = Detail::device;
  } else {
    self.detail_ = static_cast<Detail>(link->index + 1U);
  }
  self.build();
}

void DisplayDiagnosticsUi::turn_page(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  auto* button = lv_event_get_target_obj(event);
  if (lv_obj_has_state(button, LV_STATE_DISABLED)) {
    return;
  }
  auto& page = self.detail_ == Detail::none ? self.device_page_ : self.reading_page_;
  if (button == self.next_) {
    ++page;
  } else {
    --page;
  }
  self.render();
}

void DisplayDiagnosticsUi::select_device_view(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  const bool diagnostics = lv_event_get_target_obj(event) == self.diagnostics_button_;
  if (diagnostics != self.device_diagnostics_) {
    self.device_diagnostics_ = diagnostics;
    self.build();
  }
}

void DisplayDiagnosticsUi::back(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  if (self.detail_ == Detail::password) {
    self.detail_ = Detail::services;
  } else if (self.detail_ == Detail::wifi_stop) {
    self.detail_ = Detail::bootstrap;
  } else {
    self.detail_ = Detail::none;
  }
  self.build();
}

void DisplayDiagnosticsUi::update(const DisplayDiagnosticsView& view) noexcept {
  view_ = &view;
  if (detail_ == Detail::storage && view.storage_blocker[0] == '\0') {
    detail_ = Detail::none;
    build();
    return;
  }
  render();
}

}  // namespace enenra::presentation
