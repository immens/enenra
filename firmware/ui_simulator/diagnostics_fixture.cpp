#include "diagnostics_fixture.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "SDL2/SDL.h"

namespace enenra::simulator {
namespace {
template <std::size_t Capacity>
void text(presentation::DisplayText<Capacity>& output, const char* input) {
  static_cast<void>(std::snprintf(output.data(), output.size(), "%s", input));
}

[[nodiscard]] lv_obj_t* button(lv_obj_t* object, const std::string_view caption) {
  if (lv_obj_check_type(object, &lv_button_class) && lv_obj_get_child_count(object) > 0) {
    lv_obj_t* label = lv_obj_get_child(object, 0);
    if (lv_obj_check_type(label, &lv_label_class) &&
        std::string_view{lv_label_get_text(label)}.starts_with(caption)) {
      return object;
    }
  }
  for (std::uint32_t index = 0; index < lv_obj_get_child_count(object); ++index) {
    if (lv_obj_t* found =
            button(lv_obj_get_child(object, static_cast<std::int32_t>(index)), caption)) {
      return found;
    }
  }
  return nullptr;
}

struct Pointer {
  lv_point_t point{};
  bool pressed{};
};
std::uint32_t test_tick{};
std::uint32_t read_tick() { return test_tick; }
struct TestClock {
  explicit TestClock(lv_display_t* display) : display_(display) {
    test_tick = lv_tick_get();
    lv_tick_set_cb(read_tick);
  }
  ~TestClock() {
    lv_tick_set_cb(SDL_GetTicks);
    lv_display_trigger_activity(display_);
  }
  lv_display_t* display_;
};
void read_pointer(lv_indev_t* input, lv_indev_data_t* data) {
  const auto* state = static_cast<const Pointer*>(lv_indev_get_user_data(input));
  data->point = state->point;
  data->state = state->pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void count_invalidation(lv_event_t* event) {
  ++*static_cast<unsigned*>(lv_event_get_user_data(event));
}

void swipe(lv_indev_t* input, Pointer& state, const bool forward) {
  for (int index = 0; index <= 6; ++index) {
    state.point = {forward ? 260 - index * 32 : 60 + index * 32, 110};
    state.pressed = index != 6;
    test_tick += 20;
    lv_indev_read(input);
  }
}
}  // namespace

void diagnostics_fixture(const std::string_view scenario,
                         presentation::DisplayDiagnosticsView& out) {
  text(out.status, "Running");
  text(out.description, "7 devices operational\nNo active hardware faults");
  text(out.clock, "12:45");
  text(out.date_zone, "2026-11-17 / UTC");
  text(out.time_source, "SNTP");
  text(out.time_sync, "Success");
  text(out.mqtt, "Disabled");
  text(out.weather, "Ready");
  text(out.provider, "WeatherAPI.com");
  text(out.web, "Available");
  text(out.uptime, "2 d 04 h 18 min");
  text(out.heap, "112 KiB free / 256 KiB\nMinimum 28 KiB since boot");
  text(out.psram, "7884 KiB free / 8192 KiB");
  text(out.loop, "Maximum pass 12 ms\nMaximum lateness 14 ms");
  text(out.firmware, "0.1.0-dev");
  text(out.built, "2026-11-17 09:00:00Z");
  text(out.platform, "ESP32-S3 / 2 cores / 160 MHz");
  text(out.reset, "Power on");
  text(out.storage, "Healthy");
  text(out.network_status, "Connected");
  text(out.network_description, "Web is available on the local network.");
  text(out.ssid, "Example Wi-Fi");
  text(out.address, "192.0.2.24");
  text(out.hostname, "enenra-example.local");
  constexpr std::array<const char*, 7> models{"SHT4x", "BME280", "SCD30",   "SGP4x",
                                              "SPS30", "SFA4x",  "VEML7700"};
  out.device_count = std::min(models.size(), out.devices.size());
  for (std::size_t index = 0; index < out.device_count; ++index) {
    auto& device = out.devices[index];
    text(device.model, models[index]);
    static_cast<void>(
        std::snprintf(device.identity.data(), device.identity.size(), "Example device %zu", index));
    text(device.state, "Operational");
    text(device.age, "2 s ago");
    text(device.error, "None");
    text(device.errors, "0 this boot");
    text(device.hardware, "No reported faults");
    text(device.readings, "No selected canonical readings");
  }
  text(out.devices[0].readings, "TEMP: 23.4 C\nValid\nHUMIDITY: 48.2 %\nValid");
  text(out.devices[4].readings, "PM2.5: 8.4 ug/m3\nValid\nPM10: 11.2 ug/m3\nValid");
  if (scenario == "device-fault") {
    text(out.description, "SPS30 is unavailable.\nOther readings remain active.");
    text(out.devices[4].state, "Unavailable");
    text(out.devices[4].age, "4 min ago");
    text(out.devices[4].error, "NACK / measurement response");
    text(out.devices[4].errors, "3 this boot");
    text(out.devices[4].readings, "PM2.5: unavailable\nStale\nPM10: unavailable\nStale");
  } else if (scenario == "storage-fault") {
    out.device_count = 0;
    text(out.status, "Storage error");
    text(out.description, "Saved inventory cannot be read. Measurements unavailable.");
  } else if (scenario == "starting") {
    out.device_count = 0;
    text(out.status, "Starting");
    text(out.description, "Waiting for the first complete model.");
  } else if (scenario != "valid") {
    text(out.address, "Not available");
    if (scenario == "reconnecting") {
      text(out.network_status, "Reconnecting");
      text(out.network_description, "Wi-Fi connection was lost.");
    } else if (scenario == "unconfigured") {
      text(out.network_status, "Not configured");
      text(out.network_description, "No accepted station Wi-Fi profile.");
      text(out.ssid, "Not configured");
    } else if (scenario == "captive") {
      text(out.network_status, "Local access");
      text(out.network_description, "Captive portal is active.");
    } else if (scenario == "connecting") {
      text(out.network_status, "Testing connection");
      text(out.network_description, "Requesting an IP address.");
    } else if (scenario == "handover") {
      text(out.network_status, "AP + Wi-Fi");
      text(out.network_description, "Local and LAN access are available.");
      text(out.address, "192.0.2.24");
    } else {
      text(out.network_status, "Connection failed");
      text(out.network_description, "Wi-Fi authentication failed.");
    }
  }
}

bool show_fixture_page(presentation::DisplayUi& ui,
                       const presentation::DisplayDiagnosticsView& view,
                       const std::string_view page) {
  constexpr std::array<std::string_view, 4> names{"status", "system", "network", "devices"};
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (page == names[index]) {
      ui.show_page(static_cast<presentation::DisplayPage>(index));
      ui.update_diagnostics(view);
      return true;
    }
  }
  constexpr std::array<std::string_view, 5> detail_names{"time", "services", "resources", "about",
                                                         "device"};
  constexpr std::array<const char*, 5> labels{"Time", "Services", "Resources", "About", "SPS30"};
  for (std::size_t index = 0; index < detail_names.size(); ++index) {
    if (page == detail_names[index]) {
      ui.show_page(index == 4 ? presentation::DisplayPage::devices
                              : presentation::DisplayPage::system);
      ui.update_diagnostics(view);
      lv_obj_t* entry = button(lv_screen_active(), labels[index]);
      if (entry == nullptr) {
        return false;
      }
      lv_obj_send_event(entry, LV_EVENT_CLICKED, nullptr);
      return true;
    }
  }
  return false;
}

bool verify_navigation(presentation::DisplayUi& ui,
                       const presentation::DisplayDiagnosticsView& view, lv_display_t* display) {
  const TestClock clock{display};
  Pointer state{};
  std::size_t peak_used = 0;
  lv_indev_t* input = lv_indev_create();
  lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
  lv_indev_set_display(input, display);
  lv_indev_set_user_data(input, &state);
  lv_indev_set_read_cb(input, read_pointer);
  ui.show_page(presentation::DisplayPage::status);
  for (const bool forward : {true, false}) {
    for (unsigned index = 1; index <= 4; ++index) {
      lv_obj_update_layout(lv_screen_active());
      swipe(input, state, forward);
      const unsigned expected = forward ? index % 4 : (4 - index) % 4;
      if (static_cast<unsigned>(ui.page()) != expected || !ui.transition_active()) {
        lv_indev_delete(input);
        return false;
      }
      lv_mem_monitor_t memory{};
      lv_mem_monitor(&memory);
      peak_used = std::max(peak_used, memory.total_size - memory.free_size);
      if (memory.total_size - memory.free_size > 65'536U) {
        lv_indev_delete(input);
        return false;
      }
      for (unsigned frame = 0; frame < 20 && ui.transition_active(); ++frame) {
        test_tick += 20;
        static_cast<void>(lv_timer_handler());
      }
      if (ui.transition_active() || lv_display_get_screen_prev(display) != nullptr) {
        lv_indev_delete(input);
        return false;
      }
      state.pressed = false;
      lv_indev_read(input);
      ui.update_diagnostics(view);
    }
  }
  for (const auto root : {presentation::DisplayPage::system, presentation::DisplayPage::network,
                          presentation::DisplayPage::devices}) {
    ui.show_page(root);
    ui.update_diagnostics(view);
    lv_refr_now(display);
    unsigned invalidations = 0;
    lv_display_add_event_cb(display, count_invalidation, LV_EVENT_INVALIDATE_AREA, &invalidations);
    ui.update_diagnostics(view);
    lv_display_remove_event_cb_with_user_data(display, count_invalidation, &invalidations);
    if (invalidations != 0) {
      lv_indev_delete(input);
      return false;
    }
  }
  for (const auto name : {"time", "services", "resources", "about"}) {
    if (!show_fixture_page(ui, view, name)) {
      lv_indev_delete(input);
      return false;
    }
    lv_obj_t* back = button(lv_screen_active(), LV_SYMBOL_LEFT);
    if (back == nullptr) {
      lv_indev_delete(input);
      return false;
    }
    lv_obj_send_event(back, LV_EVENT_CLICKED, nullptr);
  }
  ui.show_page(presentation::DisplayPage::network);
  lv_display_trigger_activity(display);
  test_tick += 60'001;
  state.point = {160, 120};
  state.pressed = true;
  lv_indev_read(input);
  ui.service();
  if (ui.page() != presentation::DisplayPage::network) {
    lv_indev_delete(input);
    return false;
  }
  state.pressed = false;
  lv_indev_read(input);
  test_tick += 60'001;
  ui.update_diagnostics(view);
  ui.service();
  const bool returned = ui.page() == presentation::DisplayPage::status;
  lv_indev_delete(input);
  std::printf("Transient carousel pool peak: %zu / 65536 B\n", peak_used);
  std::puts(
      returned
          ? "Carousel: native pointer swipes, wraparound, details, pool and idle return passed."
          : "Carousel idle return failed.");
  return returned;
}
}  // namespace enenra::simulator
