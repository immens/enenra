#include "enenra/presentation/display_diagnostics_ui.h"

#include <cstdio>
#include <cstring>

#include "enenra/ui/design_tokens.h"

namespace enenra::presentation {
namespace {

namespace tokens = ui::tokens;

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
  lv_obj_remove_flag(result, LV_OBJ_FLAG_SCROLLABLE);
  return result;
}

[[nodiscard]] lv_obj_t* row(lv_obj_t* parent, lv_obj_t*& caption) noexcept {
  lv_obj_t* result = lv_button_create(parent);
  plain(result, tokens::kRaised);
  lv_obj_set_size(result, lv_pct(100), 76);
  lv_obj_set_style_radius(result, 10, LV_PART_MAIN);
  caption = label(result, "");
  lv_obj_set_width(caption, lv_pct(83));
  lv_obj_align(caption, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_t* arrow = label(result, LV_SYMBOL_RIGHT, tokens::kMuted);
  lv_obj_set_width(arrow, 18);
  lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -12, 0);
  return result;
}

void hidden(lv_obj_t* object, const bool hide) noexcept {
  if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN) == hide) {
    return;
  }
  if (hide) {
    lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  }
}

}  // namespace

void DisplayDiagnosticsUi::create(lv_obj_t* root, const DisplayPage page,
                                  const DisplayDiagnosticsView* view) noexcept {
  page_ = page;
  detail_ = Detail::none;
  view_ = view;
  title_ = label(root, "", tokens::kText, &lv_font_montserrat_24);
  lv_obj_set_width(title_, 192);
  lv_obj_set_style_text_align(title_, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_align(title_, LV_ALIGN_TOP_MID, 0, 18);
  back_ = lv_button_create(root);
  plain(back_, tokens::kRaised);
  lv_obj_set_size(back_, 60, 60);
  lv_obj_set_pos(back_, 2, 2);
  lv_obj_set_style_radius(back_, 10, LV_PART_MAIN);
  lv_obj_t* arrow = label(back_, LV_SYMBOL_LEFT);
  lv_obj_set_style_text_align(arrow, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_center(arrow);
  lv_obj_add_event_cb(back_, back, LV_EVENT_CLICKED, this);
  body_ = lv_obj_create(root);
  plain(body_, tokens::kCanvas);
  lv_obj_set_pos(body_, 0, 64);
  lv_obj_set_size(body_, 320, 400);
  lv_obj_set_style_pad_all(body_, 12, LV_PART_MAIN);
  lv_obj_set_style_pad_row(body_, 10, LV_PART_MAIN);
  lv_obj_set_flex_flow(body_, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(body_, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(body_, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_bg_color(body_, color(tokens::kMuted), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(body_, LV_OPA_60, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(body_, 3, LV_PART_SCROLLBAR);
  build();
}

void DisplayDiagnosticsUi::field(lv_obj_t* parent, const char* name) noexcept {
  static_cast<void>(label(parent, name, tokens::kMuted, &lv_font_montserrat_14));
  values_[value_count_++] = label(parent, "Not available");
}

void DisplayDiagnosticsUi::build() noexcept {
  lv_obj_clean(body_);
  lv_obj_scroll_to_y(body_, 0, LV_ANIM_OFF);
  values_.fill(nullptr);
  value_count_ = 0;
  device_rows_.fill(nullptr);
  device_labels_.fill(nullptr);
  heading_ = nullptr;
  description_ = nullptr;
  hidden(back_, detail_ == Detail::none);
  constexpr std::array<const char*, 4> titles{"Status", "System", "Network", "Devices"};
  set_label_text(title_, titles[static_cast<std::size_t>(page_)]);
  if (detail_ == Detail::none && page_ == DisplayPage::devices) {
    static_cast<void>(label(body_, "Accepted hardware", tokens::kMuted, &lv_font_montserrat_14));
    heading_ = label(body_, "Waiting for diagnostics", tokens::kMuted);
    for (std::size_t index = 0; index < device_rows_.size(); ++index) {
      device_rows_[index] = row(body_, device_labels_[index]);
      links_[index + 4U] = {this, index};
      lv_obj_add_event_cb(device_rows_[index], open, LV_EVENT_CLICKED, &links_[index + 4U]);
    }
  } else {
    lv_obj_t* box = panel(body_);
    if (detail_ == Detail::none) {
      heading_ = label(box, "Waiting for diagnostics", tokens::kAccent, &lv_font_montserrat_24);
      description_ = label(box, "", tokens::kTextSecondary);
      if (page_ == DisplayPage::system) {
        constexpr std::array<const char*, 4> names{"Time", "Services", "Resources", "About"};
        for (std::size_t index = 0; index < names.size(); ++index) {
          lv_obj_t* entry = row(body_, system_labels_[index]);
          set_label_text(system_labels_[index], names[index]);
          links_[index] = {this, index};
          lv_obj_add_event_cb(entry, open, LV_EVENT_CLICKED, &links_[index]);
        }
      } else {
        box = panel(body_);
        field(box, "Network");
        field(box, "Address");
        field(box, "Open Web");
      }
    } else {
      switch (detail_) {
        case Detail::time:
          set_label_text(title_, "Time");
          field(box, "Local time");
          field(box, "Date and zone");
          field(box, "Source");
          field(box, "Last synchronization");
          break;
        case Detail::services:
          set_label_text(title_, "Services");
          field(box, "Weather");
          field(box, "Provider");
          field(box, "MQTT");
          field(box, "Web");
          break;
        case Detail::resources:
          set_label_text(title_, "Resources");
          field(box, "Uptime");
          field(box, "Internal heap");
          field(box, "PSRAM");
          field(box, "Station loop / last 30 s");
          break;
        case Detail::about:
          set_label_text(title_, "About");
          field(box, "Firmware");
          field(box, "Built / UTC");
          field(box, "Platform");
          field(box, "Reset reason");
          field(box, "Project storage");
          static_cast<void>(label(box,
                                  "Experimental DIY monitor.\nNot a certified safety instrument.",
                                  tokens::kTextSecondary));
          break;
        case Detail::device:
          field(box, "Identity");
          field(box, "State");
          field(box, "Last successful reading");
          field(box, "Last driver error");
          field(box, "Acquisition errors");
          field(box, "Manufacturer status");
          field(box, "Selected canonical readings");
          break;
        case Detail::none:
          break;
      }
    }
  }
  render();
}

void DisplayDiagnosticsUi::value(const std::size_t index, const char* text) noexcept {
  if (values_[index] != nullptr) {
    set_label_text(values_[index], text);
  }
}

void DisplayDiagnosticsUi::render() noexcept {
  if (view_ == nullptr) {
    if (page_ == DisplayPage::devices && detail_ == Detail::none) {
      for (lv_obj_t* row : device_rows_) {
        hidden(row, true);
      }
    }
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
    set_label_text(heading_, view.status.data());
    set_tone(heading_, view.tone);
    set_label_text(description_, view.description.data());
    constexpr std::array<const char*, 4> names{"Time", "Services", "Resources", "About"};
    const std::array<const char*, 4> summaries{view.clock.data(), view.weather.data(),
                                               view.uptime.data(), view.firmware.data()};
    for (std::size_t index = 0; index < names.size(); ++index) {
      set_pair(system_labels_[index], names[index], summaries[index]);
    }
  } else if (page_ == DisplayPage::network) {
    set_label_text(heading_, view.network_status.data());
    set_tone(heading_, view.network_tone);
    set_label_text(description_, view.network_description.data());
    value(0, view.ssid.data());
    value(1, view.address.data());
    value(2, view.hostname.data());
  } else {
    set_label_text(heading_, view.device_count == 0 ? "No current device snapshot" : "");
    for (std::size_t index = 0; index < device_rows_.size(); ++index) {
      const bool visible = index < view.device_count;
      hidden(device_rows_[index], !visible);
      if (visible) {
        const auto& device = view.devices[index];
        set_pair(device_labels_[index], device.model.data(), device.state.data());
        set_tone(device_labels_[index], device.tone);
      }
    }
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
    case Detail::device: {
      const DisplayDeviceView* selected = nullptr;
      for (std::size_t index = 0; index < view.device_count; ++index) {
        if (view.devices[index].identity == selected_identity_) {
          selected = &view.devices[index];
          break;
        }
      }
      if (selected == nullptr) {
        for (std::size_t index = 0; index < value_count_; ++index) {
          value(index, "Not available");
        }
        set_label_text(title_, "Device unavailable");
      } else {
        set_label_text(title_, selected->model.data());
        value(0, selected->identity.data());
        value(1, selected->state.data());
        value(2, selected->age.data());
        value(3, selected->error.data());
        value(4, selected->errors.data());
        value(5, selected->hardware.data());
        value(6, selected->readings.data());
      }
      break;
    }
    case Detail::none:
      break;
  }
}

void DisplayDiagnosticsUi::open(lv_event_t* event) noexcept {
  const auto* link = static_cast<const Link*>(lv_event_get_user_data(event));
  auto& self = *link->ui;
  if (self.page_ == DisplayPage::devices) {
    if (self.view_ == nullptr || link->index >= self.view_->device_count) {
      return;
    }
    self.selected_identity_ = self.view_->devices[link->index].identity;
    self.detail_ = Detail::device;
  } else {
    self.detail_ = static_cast<Detail>(link->index + 1U);
  }
  self.build();
}

void DisplayDiagnosticsUi::back(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayDiagnosticsUi*>(lv_event_get_user_data(event));
  self.detail_ = Detail::none;
  self.build();
}

void DisplayDiagnosticsUi::update(const DisplayDiagnosticsView& view) noexcept {
  view_ = &view;
  render();
}

}  // namespace enenra::presentation
