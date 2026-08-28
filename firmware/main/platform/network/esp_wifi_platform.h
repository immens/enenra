#pragma once

/// @file
/// @brief Private ESP-IDF Wi-Fi/netif implementation of the network platform seam.

#include <array>
#include <cstddef>
#include <cstdint>

#include "captive_dns_responder.h"
#include "enenra/network/network_runtime.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"

namespace enenra::station {

class EspNetworkEntropy final : public network::INetworkEntropy {
 public:
  [[nodiscard]] bool random_u32(std::uint32_t& value) noexcept override;
};

class EspWifiPlatform final : public network::INetworkPlatform {
 public:
  EspWifiPlatform() noexcept = default;
  ~EspWifiPlatform() override;

  /// Reads the public station-MAC suffix used only for device naming.
  [[nodiscard]] static bool read_station_mac_suffix(std::uint32_t& output) noexcept;
  /// Reads the stable Wi-Fi STA base MAC used by integration identities.
  [[nodiscard]] static bool read_station_mac(std::array<std::uint8_t, 6>& output) noexcept;

  [[nodiscard]] network::NetworkPlatformResult initialize(
      const network::DeviceNetworkNames& names) noexcept override;
  [[nodiscard]] network::NetworkPlatformResult start_captive(
      const network::CaptiveAccessConfiguration& configuration) noexcept override;
  [[nodiscard]] network::NetworkPlatformResult stop_captive() noexcept override;
  [[nodiscard]] network::NetworkPlatformResult start_station(
      const network::StationNetworkConfiguration& configuration,
      bool keep_captive) noexcept override;
  [[nodiscard]] network::NetworkPlatformResult stop_station() noexcept override;
  [[nodiscard]] network::NetworkPlatformResult connect_station() noexcept override;
  [[nodiscard]] bool poll_event(network::NetworkPlatformEvent& event) noexcept override;
  [[nodiscard]] network::NetworkPlatformDiagnostics diagnostics() const noexcept override;

 private:
  EspWifiPlatform(const EspWifiPlatform&) noexcept = delete;
  EspWifiPlatform& operator=(const EspWifiPlatform&) noexcept = delete;

  [[nodiscard]] network::NetworkPlatformResult apply_station_ip(
      const network::StationNetworkProfile& profile) noexcept;
  [[nodiscard]] network::NetworkPlatformResult configure_captive_dns_offer() noexcept;
  void configure_sntp(const network::StationNetworkProfile& profile) noexcept;
  void stop_sntp() noexcept;
  [[nodiscard]] static network::NetworkPlatformResult set_mode(bool station_enabled,
                                                               bool captive_enabled) noexcept;
  [[nodiscard]] network::NetworkPlatformResult ensure_started() noexcept;
  [[nodiscard]] bool station_connection_active() const noexcept;
  void set_station_connection_active(bool active) noexcept;
  void suppress_next_disconnect() noexcept;
  void cancel_suppressed_disconnect() noexcept;
  void enqueue(network::NetworkPlatformEvent event) noexcept;
  void shutdown() noexcept;

  static void event_handler(void* argument, esp_event_base_t event_base, std::int32_t event_id,
                            void* event_data) noexcept;

  static constexpr std::size_t kEventQueueCapacity = 8U;

  std::array<network::NetworkPlatformEvent, kEventQueueCapacity> events_{};
  mutable portMUX_TYPE event_lock_ = portMUX_INITIALIZER_UNLOCKED;
  std::size_t event_head_{};
  std::size_t event_size_{};
  std::uint32_t dropped_event_count_{};
  std::uint8_t suppressed_disconnect_count_{};
  esp_netif_t* station_netif_{};
  esp_netif_t* captive_netif_{};
  esp_event_handler_instance_t wifi_event_instance_{};
  esp_event_handler_instance_t ip_event_instance_{};
  esp_event_handler_instance_t sntp_event_instance_{};
  CaptiveDnsResponder captive_dns_responder_{};
  network::SntpServerList active_sntp_servers_{};
  network::SntpSourceTier sntp_source_{network::SntpSourceTier::firmware_default};
  network::SntpSynchronizationState sntp_state_{network::SntpSynchronizationState::inactive};
  std::int64_t last_sntp_success_unix_seconds_{};
  std::uint32_t last_sntp_failure_detail_{};
  bool initialized_{};
  bool event_loop_owned_{};
  bool mdns_initialized_{};
  bool system_nvs_initialized_{};
  bool sntp_initialized_{};
  bool wifi_initialized_{};
  bool wifi_started_{};
  bool station_enabled_{};
  bool station_connection_active_{};
  bool captive_enabled_{};
};

}  // namespace enenra::station
