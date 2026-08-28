#include "enenra/presentation/ssd1306_bootstrap.h"

#include <algorithm>
#include <string_view>

namespace enenra::presentation {
namespace {

using Row = Ssd1306TextFrame::Row;

void clear_frame(Ssd1306TextFrame& frame) noexcept {
  for (Row& row : frame.rows) {
    row.fill(' ');
    row.back() = '\0';
  }
}

void write_text(Row& row, const std::size_t offset, const std::string_view text) noexcept {
  if (offset >= Ssd1306TextFrame::kMaximumCharactersPerRow) {
    return;
  }
  const std::size_t length =
      std::min(text.size(), Ssd1306TextFrame::kMaximumCharactersPerRow - offset);
  for (std::size_t index = 0U; index < length; ++index) {
    row[offset + index] = text[index];
  }
}

[[nodiscard]] constexpr const char* failure_message(
    const network::NetworkPlatformFailure failure) noexcept {
  switch (failure) {
    case network::NetworkPlatformFailure::none:
      return "";
    case network::NetworkPlatformFailure::association_rejected:
      return "WiFi network not found";
    case network::NetworkPlatformFailure::authentication_rejected:
      return "WiFi password rejected";
    case network::NetworkPlatformFailure::ip_configuration_rejected:
      return "IP configuration failed";
    case network::NetworkPlatformFailure::disconnected:
      return "WiFi connection lost";
    case network::NetworkPlatformFailure::platform_error:
      return "Network hardware error";
    case network::NetworkPlatformFailure::timed_out:
      return "Connection timed out";
    case network::NetworkPlatformFailure::commit_failed:
      return "Could not save settings";
  }
  return "Network setup failed";
}

}  // namespace

bool Ssd1306BootstrapProjector::project(
    const network::NetworkBootstrapPresentationSnapshot* const snapshot,
    Ssd1306TextFrame& output) noexcept {
  output = {};
  if (snapshot == nullptr || !snapshot->applicable() || snapshot->access == nullptr) {
    return false;
  }
  clear_frame(output);

  const bool failed = snapshot->last_failure != network::NetworkPlatformFailure::none;
  const char* title = "NETWORK SETUP";
  const char* primary = "Connect phone or laptop";
  const char* secondary = "Open WiFi sign-in page";
  const char* footer = "Waiting for settings";
  switch (snapshot->state) {
    case network::CaptiveTransitionState::captive_available:
      if (failed) {
        title = "SETUP FAILED";
        primary = failure_message(snapshot->last_failure);
        secondary = "Correct settings, retry";
        footer = "Setup AP stays available";
      }
      break;
    case network::CaptiveTransitionState::candidate_connecting:
      title = "TRYING NETWORK";
      primary = "Testing WiFi settings";
      secondary = "Setup AP remains active";
      footer = "Please wait";
      break;
    case network::CaptiveTransitionState::candidate_usable_ip:
      title = "NETWORK REACHED";
      primary = "IP configuration works";
      secondary = "Ready to save settings";
      footer = "Setup AP remains active";
      break;
    case network::CaptiveTransitionState::successful_handover:
      title = "NETWORK CONNECTED";
      primary = "Settings saved";
      secondary = "Setup AP closing soon";
      footer = "Use the local network";
      break;
    case network::CaptiveTransitionState::inactive:
    case network::CaptiveTransitionState::closed:
      return false;
  }

  write_text(output.rows[0], 0U, title);
  write_text(output.rows[1], 0U, "WiFi ");
  write_text(output.rows[1], 5U, snapshot->access->ssid.view());
  write_text(output.rows[2], 0U, "Pass ");
  write_text(output.rows[2], 5U, snapshot->access->passphrase.view());
  write_text(output.rows[4], 0U, primary);
  write_text(output.rows[5], 0U, secondary);
  write_text(output.rows[7], 0U, footer);
  return true;
}

}  // namespace enenra::presentation
