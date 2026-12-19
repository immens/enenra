#pragma once

/// @file
/// @brief Owned, fixed-capacity read-only display diagnostic projection (UI-037/UI-041).

#include <array>
#include <cstddef>

#include "enenra/core/station_model.h"
#include "enenra/presentation/display_main_view.h"

namespace enenra::presentation {

enum class WifiSetupAction : std::uint8_t { none, start, stop };
enum class WifiSetupResult : std::uint8_t { none, succeeded, busy, failed };

/// Local-only credential for the current AP activation. Keep outside DisplayDiagnosticsView.
struct DisplayBootstrapView {
  DisplayText<14> ssid{};
  DisplayText<9> passphrase{};
  DisplayText<24> url{};
  [[nodiscard]] bool available() const noexcept { return ssid[0] != '\0'; }
  friend bool operator==(const DisplayBootstrapView&,
                         const DisplayBootstrapView&) noexcept = default;
};

struct DisplayDeviceView {
  DisplayText<24> model{};
  DisplayText<40> identity{};
  DisplayText<32> state{};
  DisplayText<32> age{};
  DisplayText<96> error{};
  DisplayText<32> errors{};
  DisplayText<48> hardware{};
  std::size_t first_reading{};
  std::size_t reading_count{};
  std::uint8_t address{};
  bool fault{};
  DisplayTone tone{DisplayTone::neutral};
  friend bool operator==(const DisplayDeviceView&, const DisplayDeviceView&) noexcept = default;
};

/// Each reading has a neutral measurement line and an independently styled quality and age.
struct DisplayReadingView {
  DisplayText<56> measurement{};
  DisplayText<48> detail{};
  DisplayTone tone{DisplayTone::neutral};
  friend bool operator==(const DisplayReadingView&, const DisplayReadingView&) noexcept = default;
};

/// Latest complete value copied across the station/GUI boundary; no borrowed strings or handles.
/// Device capacity follows accepted inventory, including disabled-driver placeholders.
struct DisplayDiagnosticsView {
  DisplayText<40> status{};
  DisplayText<128> description{};
  DisplayTone tone{DisplayTone::neutral};
  DisplayText<32> clock{};
  DisplayText<96> date_zone{};
  DisplayText<16> time_source{};
  DisplayText<40> time_sync{};
  DisplayText<48> mqtt{};
  DisplayText<64> weather{};
  DisplayText<40> provider{};
  DisplayText<32> web{};
  DisplayText<32> uptime{};
  DisplayText<64> heap{};
  DisplayText<64> psram{};
  DisplayText<80> loop{};
  DisplayText<40> firmware{};
  DisplayText<48> built{};
  DisplayText<48> platform{};
  DisplayText<40> reset{};
  DisplayText<48> storage{};
  DisplayText<64> storage_blocker{};
  DisplayText<40> network_status{};
  DisplayText<128> network_description{};
  DisplayText<40> ssid{};
  DisplayText<32> address{};
  DisplayText<80> hostname{};
  DisplayTone network_tone{DisplayTone::neutral};
  std::array<DisplayDeviceView, core::kAcceptedInventoryCapacity> devices{};
  std::array<DisplayReadingView, core::kMaximumStationCanonicalMetrics> readings{};
  std::size_t device_count{};
  friend bool operator==(const DisplayDiagnosticsView&,
                         const DisplayDiagnosticsView&) noexcept = default;
};

static_assert(sizeof(DisplayDiagnosticsView) <= 1'600U + (340U * core::kAcceptedInventoryCapacity) +
                                                    (112U * core::kMaximumStationCanonicalMetrics));

}  // namespace enenra::presentation
