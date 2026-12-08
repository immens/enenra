#pragma once

/// @file
/// @brief Synthetic values and native-input checks for the production display composition.

#include <string_view>

#include "enenra/presentation/display_ui.h"

namespace enenra::simulator {
void diagnostics_fixture(std::string_view scenario, presentation::DisplayDiagnosticsView& output);
[[nodiscard]] bool verify_local_recovery(presentation::DisplayUi& ui,
                                         const presentation::DisplayDiagnosticsView& original);
[[nodiscard]] bool show_fixture_page(presentation::DisplayUi& ui,
                                     const presentation::DisplayDiagnosticsView& view,
                                     std::string_view page);
[[nodiscard]] bool verify_navigation(presentation::DisplayUi& ui,
                                     const presentation::DisplayDiagnosticsView& view,
                                     lv_display_t* display);
[[nodiscard]] bool verify_status_labels(presentation::DisplayUi& ui,
                                        presentation::DisplayMainView view, lv_display_t* display);
}  // namespace enenra::simulator
