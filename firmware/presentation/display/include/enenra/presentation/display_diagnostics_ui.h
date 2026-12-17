#pragma once

/// @file
/// @brief Stock LVGL diagnostics and local recovery with a single selected widget tree.

#include <array>
#include <cstddef>

#include "enenra/presentation/display_diagnostics_view.h"
#include "lvgl.h"

namespace enenra::presentation {

enum class DisplayPage : std::uint8_t { status, system, network, devices };

/// Owns GUI-task-only handles, never service handles. create() borrows the root; update() borrows
/// one GUI-owned latest snapshot whose address/lifetime must remain stable until the next create().
class DisplayDiagnosticsUi final {
 public:
  void create(lv_obj_t* root, DisplayPage page, const DisplayDiagnosticsView* view,
              const DisplayBootstrapView& bootstrap, const std::array<lv_obj_t*, 4>& dots) noexcept;
  void update(const DisplayDiagnosticsView& view) noexcept;
  void refresh_bootstrap() noexcept;
  [[nodiscard]] WifiSetupAction take_wifi_setup_action() noexcept;
  void finish_wifi_setup(WifiSetupResult result, bool network_visible) noexcept;
  [[nodiscard]] bool take_password_recovery() noexcept;
  void finish_password_recovery(bool succeeded) noexcept;
  void open_storage_recovery() noexcept;
  [[nodiscard]] bool take_storage_retry() noexcept;
  [[nodiscard]] bool details_open() const noexcept { return detail_ != Detail::none; }
  [[nodiscard]] bool idle_return_blocked() const noexcept {
    return password_pending_ || wifi_pending_ || storage_retry_ || detail_ == Detail::wifi_start ||
           detail_ == Detail::wifi_stop;
  }

 private:
  enum class Detail : std::uint8_t {
    none,
    time,
    services,
    resources,
    about,
    device,
    bootstrap,
    wifi_start,
    wifi_stop,
    password,
    storage
  };
  static constexpr std::size_t kPageRows = 4;
  struct Link {
    DisplayDiagnosticsUi* ui{};
    std::size_t index{};
  };
  static void open(lv_event_t* event) noexcept;
  static void back(lv_event_t* event) noexcept;
  static void open_setup(lv_event_t* event) noexcept;
  static void open_wifi_stop(lv_event_t* event) noexcept;
  static void confirm_wifi_setup(lv_event_t* event) noexcept;
  static void open_recovery(lv_event_t* event) noexcept;
  static void open_password(lv_event_t* event) noexcept;
  static void hold_password(lv_event_t* event) noexcept;
  static void confirm_password(lv_event_t* event) noexcept;
  static void request_retry(lv_event_t* event) noexcept;
  static void turn_page(lv_event_t* event) noexcept;
  static void select_device_view(lv_event_t* event) noexcept;
  void build() noexcept;
  void build_root() noexcept;
  void build_devices() noexcept;
  void build_bootstrap() noexcept;
  void build_wifi_confirmation() noexcept;
  void build_storage_recovery() noexcept;
  void build_pager() noexcept;
  void render() noexcept;
  void render_bootstrap() noexcept;
  void render_wifi_confirmation() noexcept;
  void render_device_list(std::size_t count) noexcept;
  void render_device_detail(std::size_t count) noexcept;
  void render_pager(std::size_t& page, std::size_t count) noexcept;
  void render_root() noexcept;
  void render_details() noexcept;
  void value(std::size_t index, const char* text) noexcept;
  void field(lv_obj_t* parent, const char* name) noexcept;

  const DisplayDiagnosticsView* view_{};
  const DisplayBootstrapView* bootstrap_{};
  DisplayPage page_{DisplayPage::system};
  Detail detail_{Detail::none};
  DisplayText<40> selected_identity_{};
  std::size_t device_page_{};
  std::size_t reading_page_{};
  std::size_t fault_index_{};
  bool device_diagnostics_{};
  bool storage_retry_{};
  bool password_requested_{};
  bool password_pending_{};
  bool holding_{};
  std::uint32_t hold_started_{};
  WifiSetupAction wifi_action_{};
  WifiSetupResult wifi_result_{};
  bool wifi_pending_{};
  lv_obj_t* title_{};
  lv_obj_t* back_{};
  std::array<lv_obj_t*, 4> dots_{};
  lv_obj_t* body_{};
  lv_obj_t* heading_{};
  lv_obj_t* description_{};
  std::array<lv_obj_t*, 8> values_{};
  std::size_t value_count_{};
  lv_obj_t* device_state_{};
  lv_obj_t* fault_button_{};
  lv_obj_t* readings_button_{};
  lv_obj_t* diagnostics_button_{};
  lv_obj_t* pager_{};
  lv_obj_t* previous_{};
  lv_obj_t* next_{};
  lv_obj_t* page_number_{};
  lv_obj_t* setup_button_{};
  lv_obj_t* recovery_button_{};
  std::array<lv_obj_t*, kPageRows> device_rows_{};
  std::array<lv_obj_t*, kPageRows> device_labels_{};
  std::array<lv_obj_t*, kPageRows> device_status_labels_{};
  std::array<lv_obj_t*, 4> system_labels_{};
  std::array<Link, kPageRows + 1U> links_{};
};

}  // namespace enenra::presentation
