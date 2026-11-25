#pragma once

/// @file
/// @brief Stock LVGL read-only diagnostic pages with a single selected widget tree.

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
  void create(lv_obj_t* root, DisplayPage page, const DisplayDiagnosticsView* view) noexcept;
  void update(const DisplayDiagnosticsView& view) noexcept;
  [[nodiscard]] bool details_open() const noexcept { return detail_ != Detail::none; }

 private:
  enum class Detail : std::uint8_t { none, time, services, resources, about, device };
  struct Link {
    DisplayDiagnosticsUi* ui{};
    std::size_t index{};
  };
  static void open(lv_event_t* event) noexcept;
  static void back(lv_event_t* event) noexcept;
  void build() noexcept;
  void render() noexcept;
  void render_root() noexcept;
  void render_details() noexcept;
  void value(std::size_t index, const char* text) noexcept;
  void field(lv_obj_t* parent, const char* name) noexcept;

  const DisplayDiagnosticsView* view_{};
  DisplayPage page_{DisplayPage::system};
  Detail detail_{Detail::none};
  DisplayText<40> selected_identity_{};
  lv_obj_t* title_{};
  lv_obj_t* back_{};
  lv_obj_t* body_{};
  lv_obj_t* heading_{};
  lv_obj_t* description_{};
  std::array<lv_obj_t*, 8> values_{};
  std::size_t value_count_{};
  std::array<lv_obj_t*, core::kAcceptedInventoryCapacity> device_rows_{};
  std::array<lv_obj_t*, core::kAcceptedInventoryCapacity> device_labels_{};
  std::array<lv_obj_t*, 4> system_labels_{};
  std::array<Link, core::kAcceptedInventoryCapacity + 4U> links_{};
};

}  // namespace enenra::presentation
