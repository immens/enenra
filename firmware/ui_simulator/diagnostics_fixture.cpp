#include "diagnostics_fixture.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "SDL2/SDL.h"
#include "enenra/ui/design_tokens.h"
#include "enenra/ui/icons.h"

namespace enenra::simulator {
namespace {
template <std::size_t Capacity>
void text(presentation::DisplayText<Capacity>& output, const char* input) {
  static_cast<void>(std::snprintf(output.data(), output.size(), "%s", input));
}

constexpr auto* kBack = &ui::icons::kNavigationBack32;
constexpr auto* kPrevious = &ui::icons::kNavigationPrevious32;
constexpr auto* kNext = &ui::icons::kNavigationNext32;

bool matches(lv_obj_t* child, const lv_image_dsc_t* icon) {
  return lv_obj_check_type(child, &lv_image_class) && lv_image_get_src(child) == icon;
}

bool matches(lv_obj_t* child, const std::string_view caption) {
  if (!lv_obj_check_type(child, &lv_label_class)) {
    return false;
  }
  const std::string_view text{lv_label_get_text(child)};
  return text.substr(0, text.find('\n')) == caption;
}

[[nodiscard]] lv_obj_t* button(lv_obj_t* object, const auto target) {
  if (lv_obj_is_hidden(object)) {
    return nullptr;
  }
  if (lv_obj_check_type(object, &lv_button_class) && lv_obj_get_child_count(object) > 0) {
    for (std::uint32_t index = 0; index < lv_obj_get_child_count(object); ++index) {
      auto* child = lv_obj_get_child(object, static_cast<std::int32_t>(index));
      if (!lv_obj_is_hidden(child) && matches(child, target)) {
        return object;
      }
    }
  }
  for (std::uint32_t index = 0; index < lv_obj_get_child_count(object); ++index) {
    if (lv_obj_t* found =
            button(lv_obj_get_child(object, static_cast<std::int32_t>(index)), target)) {
      return found;
    }
  }
  return nullptr;
}

bool click(const auto target) {
  lv_obj_t* entry = button(lv_screen_active(), target);
  if (entry == nullptr || lv_obj_has_state(entry, LV_STATE_DISABLED)) {
    return false;
  }
  lv_obj_send_event(entry, LV_EVENT_CLICKED, nullptr);
  return true;
}

bool any_visible(lv_obj_t* object, const auto& predicate) {
  if (lv_obj_is_hidden(object)) {
    return false;
  }
  if (predicate(object)) {
    return true;
  }
  for (std::uint32_t index = 0; index < lv_obj_get_child_count(object); ++index) {
    if (any_visible(lv_obj_get_child(object, static_cast<std::int32_t>(index)), predicate)) {
      return true;
    }
  }
  return false;
}

bool displays(lv_obj_t* object, const std::string_view caption) {
  return any_visible(object, [caption](lv_obj_t* child) {
    return lv_obj_check_type(child, &lv_label_class) &&
           std::string_view{lv_label_get_text(child)}.find(caption) != std::string_view::npos;
  });
}

bool carousel_cue(lv_obj_t* root, bool visible) {
  for (const auto* icon : {&ui::icons::kNavigationPrevious16, &ui::icons::kNavigationNext16}) {
    if (any_visible(root, [icon](lv_obj_t* child) { return matches(child, icon); }) != visible) {
      return false;
    }
  }
  return true;
}

bool fits(lv_obj_t* object, const lv_area_t limits = {0, 0, 319, 479}) {
  if (lv_obj_is_hidden(object)) {
    return true;
  }
  lv_area_t bounds{};
  lv_obj_get_coords(object, &bounds);
  if (lv_obj_check_type(object, &lv_label_class) &&
      lv_obj_get_self_height(object) > lv_obj_get_height(object)) {
    std::fprintf(stderr, "Clipped label: %s\n", lv_label_get_text(object));
    return false;
  }
  if (bounds.x1 < limits.x1 || bounds.y1 < limits.y1 || bounds.x2 > limits.x2 ||
      bounds.y2 > limits.y2) {
    std::fprintf(stderr, "Object (%d,%d)-(%d,%d) exceeds (%d,%d)-(%d,%d).\n", bounds.x1, bounds.y1,
                 bounds.x2, bounds.y2, limits.x1, limits.y1, limits.x2, limits.y2);
    return false;
  }
  for (std::uint32_t index = 0; index < lv_obj_get_child_count(object); ++index) {
    if (!fits(lv_obj_get_child(object, static_cast<std::int32_t>(index)), bounds)) {
      return false;
    }
  }
  return true;
}

// Screen bounds alone cannot detect two adjacent status items covering each other.
bool status_row_fits(lv_obj_t* screen, const lv_image_dsc_t* network, bool fault) {
  lv_obj_update_layout(screen);
  std::array<lv_area_t, 5> items{};
  bool has_network = false;
  bool has_fault = false;
  std::size_t count{};
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
    auto* child = lv_obj_get_child(screen, static_cast<std::int32_t>(i));
    lv_area_t box{};
    lv_obj_get_coords(child, &box);
    if (lv_obj_is_hidden(child) || box.y1 > 14 || box.y2 < 14) {
      continue;
    }
    if (count == items.size()) {
      return false;
    }
    for (std::size_t j = 0; j < count; ++j) {
      if (box.x1 <= items[j].x2 && box.x2 >= items[j].x1) {
        return false;
      }
    }
    has_network |= matches(child, network);
    has_fault |= matches(child, &ui::icons::kDeviceWarning24);
    items[count++] = box;
  }
  return has_network && has_fault == fault && fits(screen);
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

presentation::DisplayBootstrapView example_bootstrap() {
  presentation::DisplayBootstrapView bootstrap{};
  text(bootstrap.ssid, "Enenra-ABC123");
  text(bootstrap.passphrase, "01234567");
  text(bootstrap.url, "http://192.168.4.1");
  return bootstrap;
}
}  // namespace

bool verify_status_labels(presentation::DisplayUi& ui, presentation::DisplayMainView view,
                          lv_display_t* display) {
  ui.update(view);
  lv_refr_now(display);
  unsigned invalidations = 0;
  lv_display_add_event_cb(display, count_invalidation, LV_EVENT_INVALIDATE_AREA, &invalidations);
  ui.update(view);
  const unsigned unchanged_invalidations = invalidations;
  const auto readings = view.metrics_for(presentation::MetricGroup::gases);
  auto& value = readings.front().value;
  text(value, "643");
  ui.update(view);
  lv_display_remove_event_cb_with_user_data(display, count_invalidation, &invalidations);
  const bool changed_was_rendered =
      invalidations > unchanged_invalidations && displays(lv_screen_active(), "643");
  const auto weather = view.bar;
  view.bar = {};
  view.bar.network = presentation::DisplayNetwork::setup;
  ui.update(view);
  auto* screen = lv_screen_active();
  if (!status_row_fits(screen, &ui::icons::kNetworkSetup24, false) || !displays(screen, "--:--") ||
      displays(screen, "-4°C") || displays(screen, "Wi-Fi setup")) {
    return false;
  }
  // The widest time and temperature must leave both icons visible.
  view.bar = weather;
  text(view.bar.clock, "00:00");
  text(view.bar.temperature, "-140°C");
  view.bar.device_fault = true;
  view.bar.network = presentation::DisplayNetwork::offline;
  ui.update(view);
  if (!status_row_fits(screen, &ui::icons::kNetworkOffline24, true) ||
      !displays(screen, "-140°C")) {
    return false;
  }
  view.bar.network = presentation::DisplayNetwork::setup;
  ui.update(view);
  if (!status_row_fits(screen, &ui::icons::kNetworkSetup24, true)) {
    return false;
  }
  view.bar = weather;
  text(view.bar.clock, "23:59");
  ui.update(view);
  if (!status_row_fits(screen, &ui::icons::kNetworkConnected24, false) ||
      !displays(screen, "23:59") || !displays(screen, "-4°C")) {
    return false;
  }
  ui.show_page(presentation::DisplayPage::system);
  text(value, "648");
  ui.update(view);
  ui.show_page(presentation::DisplayPage::status);
  const bool rebuilt = displays(lv_screen_active(), "648") && displays(lv_screen_active(), "23:59");
  if (unchanged_invalidations != 0 || !changed_was_rendered || !rebuilt) {
    std::fprintf(stderr, "Status labels: unchanged invalidations=%u, changed=%d, rebuilt=%d\n",
                 unchanged_invalidations, static_cast<int>(changed_was_rendered),
                 static_cast<int>(rebuilt));
    return false;
  }
  return true;
}

void diagnostics_fixture(const std::string_view scenario,
                         presentation::DisplayDiagnosticsView& out) {
  text(out.status, "Running");
  text(out.description, "9 devices operational\nNo active hardware faults");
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
  text(out.loop, "Longest cycle: 12 ms\nMax start delay: 14 ms");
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
  constexpr std::array<const char*, 9> models{"SHT45",  "BME280", "SCD30", "SGP41", "SFA40",
                                              "BMP581", "SCD41",  "SGP30", "SPS30"};
  constexpr std::array<std::uint8_t, 9> addresses{0x44, 0x76, 0x61, 0x59, 0x5D,
                                                  0x47, 0x62, 0x58, 0x69};
  out.device_count = std::min(models.size(), out.devices.size());
  for (std::size_t index = 0; index < out.device_count; ++index) {
    auto& device = out.devices[index];
    text(device.model, models[index]);
    device.address = addresses[index];
    static_cast<void>(
        std::snprintf(device.identity.data(), device.identity.size(), "Example device %zu", index));
    text(device.state, "Operational");
    text(device.age, "2 s ago");
    text(device.error, "None");
    text(device.errors, "0 this boot");
    text(device.hardware, "No reported faults");
    device.tone = presentation::DisplayTone::good;
  }
  out.devices[0].reading_count = 2;
  out.readings[0] = {{"TEMP: 23.4 C"}, {"Valid / 2 s ago"}};
  out.readings[1] = {{"HUMIDITY: 48.2 %"}, {"Valid / 2 s ago"}};
  auto& sgp41 = out.devices[3];
  sgp41.first_reading = 2;
  sgp41.reading_count = 2;
  out.readings[2] = {{"VOC INDEX: 93 index"}, {"Valid / 2 s ago"}};
  out.readings[3] = {{"NOx INDEX: 11 index"}, {"Valid / 2 s ago"}};
  auto& sps30 = out.devices[models.size() - 1U];
  constexpr std::array<const char*, 10> metrics{"PM1.0", "PM2.5", "PM4.0", "PM10", "NC0.5",
                                                "NC1.0", "NC2.5", "NC4.0", "NC10", "PARTICLE SIZE"};
  sps30.first_reading = 4;
  sps30.reading_count = metrics.size();
  for (std::size_t index = 0; index < metrics.size(); ++index) {
    auto& reading = out.readings[sps30.first_reading + index];
    const char* sample = index < 4U ? "8.0 ug/m3" : index == 9U ? "1.1 um" : "1140.2 #/cm3";
    static_cast<void>(std::snprintf(reading.measurement.data(), reading.measurement.size(),
                                    "%s: %s", metrics[index],
                                    scenario == "device-fault" ? "--" : sample));
    text(reading.detail, scenario == "device-fault" ? "Stale / 4 min ago"
                         : scenario == "degraded"   ? "Accuracy limited / 2 s ago"
                                                    : "Valid / 2 s ago");
    if (scenario == "device-fault" || scenario == "degraded") {
      reading.tone = presentation::DisplayTone::warning;
    }
  }
  if (scenario == "device-fault") {
    text(out.description, "SPS30 is unavailable.\nOther readings remain active.");
    text(sps30.state, "Unavailable");
    text(sps30.age, "4 min ago");
    text(sps30.error, "NACK / measurement response");
    text(sps30.errors, "3 this boot");
    sps30.fault = true;
    sps30.tone = presentation::DisplayTone::warning;
  } else if (scenario == "storage-fault") {
    out.device_count = 0;
    text(out.status, "Storage error");
    text(out.description, "Saved inventory cannot be read. Measurements unavailable.");
    text(out.storage_blocker, "Saved inventory is unreadable.");
  } else if (scenario == "starting") {
    out.device_count = 0;
    text(out.status, "Starting");
    text(out.description, "Waiting for the first complete model.");
  } else if (scenario == "reconnecting") {
    text(out.address, "Not available");
    text(out.network_status, "Reconnecting");
    text(out.network_description, "Wi-Fi connection was lost.");
  } else if (scenario == "unconfigured") {
    text(out.address, "Not available");
    text(out.network_status, "Not configured");
    text(out.network_description, "No accepted station Wi-Fi profile.");
    text(out.ssid, "Not configured");
  } else if (scenario == "captive") {
    text(out.address, "Not available");
    text(out.network_status, "Local access");
    text(out.network_description, "Captive portal is active.");
  } else if (scenario == "connecting") {
    text(out.address, "Not available");
    text(out.network_status, "Testing connection");
    text(out.network_description, "Requesting an IP address.");
  } else if (scenario == "handover") {
    text(out.network_status, "AP + Wi-Fi");
    text(out.network_description, "Local and LAN access are available.");
  } else if (scenario == "authentication-failed") {
    text(out.address, "Not available");
    text(out.network_status, "Connection failed");
    text(out.network_description, "Wi-Fi authentication failed.");
  }
}

bool show_fixture_page(presentation::DisplayUi& ui,
                       const presentation::DisplayDiagnosticsView& view,
                       const std::string_view page) {
  if (page == "wifi-recovery") {
    ui.update_bootstrap({});
    ui.show_page(presentation::DisplayPage::network);
    ui.update_diagnostics(view);
    return click("Wi-Fi recovery");
  }
  if (page == "setup" || page == "recovery") {
    if (page == "setup") {
      ui.update_bootstrap(example_bootstrap());
      ui.show_page(presentation::DisplayPage::network);
    } else {
      ui.show_page(presentation::DisplayPage::system);
    }
    ui.update_diagnostics(view);
    return click(page == "setup" ? "Wi-Fi setup" : "Storage recovery");
  }
  constexpr std::array<std::string_view, 4> names{"status", "system", "network", "devices"};
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (page == names[index]) {
      ui.show_page(static_cast<presentation::DisplayPage>(index));
      ui.update_diagnostics(view);
      return true;
    }
  }
  if (page == "device") {
    ui.show_page(presentation::DisplayPage::devices);
    ui.update_diagnostics(view);
    while (click(kNext)) {
    }
    return click("SPS30");
  }
  constexpr std::array<std::string_view, 4> detail_names{"time", "services", "resources", "about"};
  constexpr std::array<const char*, 4> labels{"Time", "Services", "Resources", "About"};
  for (std::size_t index = 0; index < detail_names.size(); ++index) {
    if (page == detail_names[index]) {
      ui.show_page(presentation::DisplayPage::system);
      ui.update_diagnostics(view);
      return click(labels[index]);
    }
  }
  return false;
}

bool verify_local_recovery(presentation::DisplayUi& ui,
                           const presentation::DisplayDiagnosticsView& original) {
  using presentation::WifiSetupAction;
  using presentation::WifiSetupResult;
  auto* display = lv_display_get_default();
  const TestClock clock{display};
  presentation::DisplayDiagnosticsView captive{};
  diagnostics_fixture("captive", captive);
  auto bootstrap = example_bootstrap();
  ui.show_page(presentation::DisplayPage::network);
  ui.update_diagnostics(captive);
  ui.update_bootstrap({});
  auto* root = lv_screen_active();
  if (!click("Wi-Fi recovery") || ui.take_wifi_setup_action() != WifiSetupAction::none ||
      !click(kBack) || !click("Wi-Fi recovery")) {
    return false;
  }
  lv_display_trigger_activity(display);
  test_tick += 60'001U;
  ui.service();
  if (ui.page() != presentation::DisplayPage::network || !displays(root, "Start Wi-Fi setup")) {
    return false;
  }
  lv_obj_update_layout(root);
  if (!fits(root) || displays(root, "01234567") || !click("Start Wi-Fi setup") ||
      ui.take_wifi_setup_action() != WifiSetupAction::start || click("Start Wi-Fi setup") ||
      ui.take_wifi_setup_action() != WifiSetupAction::none) {
    return false;
  }
  test_tick += 60'001U;
  ui.service();
  if (ui.page() != presentation::DisplayPage::network || !displays(root, "Please wait...")) {
    return false;
  }
  ui.finish_wifi_setup(WifiSetupResult::failed);
  if (!displays(root, "Could not change setup Wi-Fi. Try again.") || !click("Start Wi-Fi setup") ||
      ui.take_wifi_setup_action() != WifiSetupAction::start) {
    return false;
  }
  ui.update_bootstrap(bootstrap);
  ui.finish_wifi_setup(WifiSetupResult::succeeded);
  lv_obj_update_layout(root);
  if (!fits(root) || !displays(root, "01234567") || !displays(root, "http://192.168.4.1") ||
      !click(kBack) || displays(root, "01234567") || !click("Wi-Fi setup")) {
    return false;
  }
  text(bootstrap.passphrase, "87654321");
  ui.update_bootstrap(bootstrap);
  if (displays(root, "01234567") || !displays(root, "87654321")) {
    return false;
  }
  if (!click("End Wi-Fi setup") || ui.take_wifi_setup_action() != WifiSetupAction::none ||
      !click(kBack) || !displays(root, "87654321") || !click("End Wi-Fi setup") ||
      !click("Stop setup Wi-Fi") || ui.take_wifi_setup_action() != WifiSetupAction::stop) {
    return false;
  }
  ui.finish_wifi_setup(WifiSetupResult::busy);
  if (!displays(root, "Finish the network change first.") || !click("Stop setup Wi-Fi") ||
      ui.take_wifi_setup_action() != WifiSetupAction::stop) {
    return false;
  }
  ui.update_bootstrap({});
  ui.finish_wifi_setup(WifiSetupResult::succeeded);
  if (displays(root, "87654321") || button(root, "Wi-Fi recovery") == nullptr ||
      click("Wi-Fi setup") || button(root, kBack) != nullptr) {
    return false;
  }

  ui.show_page(presentation::DisplayPage::system);
  const auto open_password = [&]() {
    lv_obj_update_layout(root);
    if (!fits(root) || !click("Device password")) {
      return false;
    }
    lv_obj_update_layout(root);
    return fits(root) && !click("Remove password");
  };
  const auto hold = [&](std::uint32_t duration, bool lost) {
    auto* entry = button(root, "Hold for 3 seconds");
    if (entry == nullptr) {
      return false;
    }
    lv_obj_send_event(entry, LV_EVENT_PRESSED, nullptr);
    test_tick += duration;
    lv_obj_send_event(entry, lost ? LV_EVENT_PRESS_LOST : LV_EVENT_CLICKED, nullptr);
    return true;
  };
  if (!click("Services") || !open_password() || !hold(2'999, false) || click("Remove password") ||
      !hold(3'000, true) || click("Remove password") || !hold(3'000, false) ||
      ui.take_password_recovery() || !click(kBack) || !open_password()) {
    std::fputs("Device password: hold cancellation or return to Services failed.\n", stderr);
    return false;
  }
  for (const bool success : {false, true}) {
    if (!hold(3'000, false) || !click("Remove password") || click("Remove password") ||
        click(kBack) || !ui.take_password_recovery() || ui.take_password_recovery()) {
      return false;
    }
    ui.finish_password_recovery(success);
    lv_obj_update_layout(root);
    if (!fits(root) || !displays(root, success ? "not password-protected" : "Could not remove") ||
        !click(kBack) || (!success && !open_password())) {
      return false;
    }
  }

  if (button(root, "Device password") == nullptr || !click(kBack) ||
      button(root, "Services") == nullptr || button(root, kBack) != nullptr) {
    std::fputs("Device password: expected Back to Services, then System.\n", stderr);
    return false;
  }

  presentation::DisplayDiagnosticsView storage{};
  diagnostics_fixture("storage-fault", storage);
  ui.show_page(presentation::DisplayPage::status);
  ui.update({});
  ui.update_diagnostics(storage);
  if (!displays(root, "No readings") || !click("Storage recovery")) {
    return false;
  }
  lv_obj_update_layout(root);
  if (!fits(root) || !displays(root, "GPIO8 reset switch") || !click("Restart and retry") ||
      !ui.take_storage_retry() || ui.take_storage_retry() || click("Restart and retry")) {
    return false;
  }
  ui.update_diagnostics(captive);
  const bool recovered = !displays(root, "GPIO8 reset switch") && !click("Storage recovery");
  ui.update_diagnostics(original);
  return recovered;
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
  auto* root = lv_screen_active();
  const auto fits_page = [root]() {
    lv_obj_update_layout(root);
    return fits(root);
  };
  // Exercise native hit testing over the icon, including after a page rebuild.
  const auto tap = [&](const lv_image_dsc_t* icon) {
    lv_obj_update_layout(root);
    auto* entry = button(root, icon);
    if (entry == nullptr) {
      return false;
    }
    lv_area_t bounds{};
    lv_obj_get_coords(entry, &bounds);
    state.point = {(bounds.x1 + bounds.x2) / 2, (bounds.y1 + bounds.y2) / 2};
    for (const bool pressed : {true, false}) {
      state.pressed = pressed;
      test_tick += 20;
      lv_indev_read(input);
    }
    return true;
  };
  if (!fits_page()) {
    std::fputs("Status exceeds its fixed viewport.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  if (button(root, "Gases") != nullptr || button(root, "Particles") != nullptr ||
      button(root, "Microclimate") != nullptr) {
    std::fputs("Status group cards must be passive.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  for (const bool forward : {true, false}) {
    for (unsigned index = 1; index <= 4; ++index) {
      lv_obj_update_layout(lv_screen_active());
      swipe(input, state, forward);
      const unsigned expected = forward ? index % 4 : (4 - index) % 4;
      if (static_cast<unsigned>(ui.page()) != expected || !carousel_cue(root, true)) {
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
      if (lv_display_get_screen_prev(display) != nullptr) {
        lv_indev_delete(input);
        return false;
      }
      state.pressed = false;
      lv_indev_read(input);
      ui.update_diagnostics(view);
    }
  }
  presentation::DisplayDiagnosticsView long_labels = view;
  text(long_labels.mqtt, "Connection failed");
  text(long_labels.weather, "Ready");
  text(long_labels.date_zone, "2026-12-04 / America/Argentina/Buenos_Aires");
  text(long_labels.ssid, "A 32-byte Wi-Fi name for Enenra!");
  text(long_labels.network_description,
       "Authentication rejected. Web is unreachable over station Wi-Fi.");
  for (const auto page : {presentation::DisplayPage::system, presentation::DisplayPage::network,
                          presentation::DisplayPage::devices}) {
    ui.show_page(page);
    ui.update_diagnostics(long_labels);
    lv_refr_now(display);
    unsigned invalidations = 0;
    lv_display_add_event_cb(display, count_invalidation, LV_EVENT_INVALIDATE_AREA, &invalidations);
    ui.update_diagnostics(long_labels);
    lv_display_remove_event_cb_with_user_data(display, count_invalidation, &invalidations);
    if (invalidations != 0 || !fits_page() ||
        (page == presentation::DisplayPage::system && !displays(root, "Weather, MQTT, Web"))) {
      std::fprintf(stderr, "Root %u failed layout or unchanged redraw (%u invalidations).\n",
                   static_cast<unsigned>(page), invalidations);
      lv_indev_delete(input);
      return false;
    }
  }
  for (const auto name : {"time", "services", "resources", "about"}) {
    if (!show_fixture_page(ui, long_labels, name) || !fits_page() ||
        (std::string_view{name} == "services" && !displays(root, "Connection failed"))) {
      std::fprintf(stderr, "%s layout exceeded its fixed viewport.\n", name);
      lv_indev_delete(input);
      return false;
    }
    if (!tap(kBack) || button(root, kBack) != nullptr) {
      lv_indev_delete(input);
      return false;
    }
  }

  presentation::DisplayDiagnosticsView faults{};
  diagnostics_fixture("device-fault", faults);
  faults.readings[2] = {
      {"VOC INDEX: 93 index"}, {"Accuracy limited / 59 s ago"}, presentation::DisplayTone::warning};
  ui.show_page(presentation::DisplayPage::devices);
  ui.update_diagnostics(faults);
  auto* healthy_device = button(root, "SHT45");
  auto* previous = button(root, kPrevious);
  if (healthy_device == nullptr || previous == nullptr ||
      lv_obj_has_state(healthy_device, LV_STATE_DISABLED) ||
      !lv_obj_has_state(previous, LV_STATE_DISABLED) || !click("SHT45") ||
      !displays(root, "TEMP: 23.4 C") || !fits_page() || !click(kBack)) {
    std::fputs("Devices: active device row or disabled Previous failed.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  const auto shows_color = [root](std::string_view caption, std::uint32_t color) {
    return any_visible(root, [=](lv_obj_t* child) {
      return matches(child, caption) &&
             lv_color_eq(lv_obj_get_style_text_color(child, LV_PART_MAIN), lv_color_hex(color));
    });
  };
  if (!click("SGP41") || !shows_color("VOC INDEX: 93 index", ui::tokens::kText) ||
      !shows_color("Accuracy limited / 59 s ago", ui::tokens::kWarning) ||
      !displays(root, "NOx INDEX: 11 index") || !fits_page() || !carousel_cue(root, false)) {
    std::fputs("Devices: integer gas readings are unreachable.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  faults.readings[2] = {{"VOC INDEX: 93 index"}, {"Valid / 1 s ago"}};
  ui.update_diagnostics(faults);
  if (!shows_color("Valid / 1 s ago", ui::tokens::kMuted) || !click(kBack) ||
      !carousel_cue(root, true)) {
    std::fputs("Devices: reading quality did not recover.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  if (!fits_page() || !displays(root, "1 / 3") || !click("SPS30 Unavailable") ||
      !displays(root, "NACK / measurement response") || !fits_page() || !click("Readings") ||
      !displays(root, "PM1.0: --") || !tap(kNext) || !displays(root, "NC0.5: --") || !fits_page() ||
      !tap(kNext) || !displays(root, "PARTICLE SIZE: --") || !fits_page() || !tap(kNext) ||
      !displays(root, "3 / 3") || !tap(kPrevious) || !displays(root, "2 / 3") || !tap(kBack) ||
      !displays(root, "1 / 3") || !tap(kNext) || !displays(root, "2 / 3") || !fits_page() ||
      !tap(kNext) || !click("SPS30") || !fits_page()) {
    std::fputs("Devices: fixed pages, readings, fault shortcut or Back failed.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  swipe(input, state, true);
  if (ui.page() != presentation::DisplayPage::devices || !displays(root, "PM1.0: --") ||
      !tap(kBack) || !displays(root, "3 / 3") || !fits_page()) {
    std::fputs("Devices: detail swipe isolation or Back failed.\n", stderr);
    lv_indev_delete(input);
    return false;
  }
  swipe(input, state, true);
  const bool left_devices = ui.page() == presentation::DisplayPage::status;
  lv_obj_update_layout(root);
  swipe(input, state, false);
  ui.update_diagnostics(faults);
  if (!left_devices || ui.page() != presentation::DisplayPage::devices ||
      !displays(root, "1 / 3")) {
    std::fputs("Devices: root swipe or page-one re-entry failed.\n", stderr);
    lv_indev_delete(input);
    return false;
  }

  ui.show_page(presentation::DisplayPage::network);
  lv_display_trigger_activity(display);
  test_tick += 60'001;
  state.point = {160, 120};
  state.pressed = true;
  lv_indev_read(input);
  test_tick += 60'001U;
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
  ui.update_diagnostics(view);
  std::printf("Root carousel SDL memory: %zu B (target budget: 65536 B)\n", peak_used);
  std::puts(
      returned
          ? "Carousel and fixed Devices: native swipes, paging, details and idle return passed."
          : "Carousel idle return failed.");
  return returned;
}
}  // namespace enenra::simulator
