#include "esp_wifi_platform.h"

#include <sys/time.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "enenra/core/host_address.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "mbedtls/platform_util.h"
#include "mdns.h"
#include "nvs_flash.h"

namespace {
// One SDK SNTP client. Deinit synchronously stops lwIP before the slot is cleared.
struct SntpReply {
  timeval utc{};
  std::int64_t received_us{};
  bool pending{};
};
portMUX_TYPE reply_lock = portMUX_INITIALIZER_UNLOCKED;
SntpReply pending_reply{};

SntpReply take_sntp_reply() noexcept {
  taskENTER_CRITICAL(&reply_lock);
  const auto reply = pending_reply;
  pending_reply = {};
  taskEXIT_CRITICAL(&reply_lock);
  return reply;
}
}  // namespace

// Override the SDK weak hook before it sets POSIX time. Never write the clock on the TCP/IP task.
extern "C" void sntp_sync_time(struct timeval* tv) {
  const auto received = esp_timer_get_time();
  taskENTER_CRITICAL(&reply_lock);
  pending_reply = {*tv, received, true};
  taskEXIT_CRITICAL(&reply_lock);
}

namespace enenra::station {
namespace {

constexpr char kLogTag[] = "network";
constexpr core::MonotonicTimeMs kSntpFirstReplyTimeoutMs = 60'000U;

[[nodiscard]] network::NetworkPlatformResult failure(const network::NetworkPlatformStatus status,
                                                     const esp_err_t detail) noexcept {
  return {.status = status, .detail = static_cast<std::uint32_t>(detail)};
}

[[nodiscard]] network::NetworkPlatformFailure disconnect_failure(
    const std::uint8_t reason) noexcept {
  switch (reason) {
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_AUTH_LEAVE:
    case WIFI_REASON_ASSOC_NOT_AUTHED:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_GROUP_KEY_UPDATE_TIMEOUT:
    case WIFI_REASON_IE_IN_4WAY_DIFFERS:
    case WIFI_REASON_GROUP_CIPHER_INVALID:
    case WIFI_REASON_PAIRWISE_CIPHER_INVALID:
    case WIFI_REASON_AKMP_INVALID:
    case WIFI_REASON_UNSUPP_RSN_IE_VERSION:
    case WIFI_REASON_INVALID_RSN_IE_CAP:
    case WIFI_REASON_802_1X_AUTH_FAILED:
    case WIFI_REASON_CIPHER_SUITE_REJECTED:
    case WIFI_REASON_BAD_CIPHER_OR_AKM:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
      return network::NetworkPlatformFailure::authentication_rejected;
    case WIFI_REASON_ASSOC_TOOMANY:
    case WIFI_REASON_DISASSOC_SUPCHAN_BAD:
    case WIFI_REASON_BEACON_TIMEOUT:
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_ASSOC_FAIL:
    case WIFI_REASON_CONNECTION_FAIL:
    case WIFI_REASON_ASSOC_COMEBACK_TIME_TOO_LONG:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
      return network::NetworkPlatformFailure::association_rejected;
    default:
      return network::NetworkPlatformFailure::disconnected;
  }
}

[[nodiscard]] std::uint32_t address_value(const network::Ipv4Address& address) noexcept {
  return ESP_IP4TOADDR(address.octets[0], address.octets[1], address.octets[2], address.octets[3]);
}

// ESP-IDF logging macros expand to nested level checks; keep that implementation detail out of
// the platform control flow measured by Clang-Tidy.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_start_requested(const bool keep_captive, const bool hidden,
                                 const network::IpAssignmentMode assignment) noexcept {
  ESP_LOGD(kLogTag, "event=network.station_start_requested keep_captive=%s hidden=%s assignment=%u",
           keep_captive ? "true" : "false", hidden ? "true" : "false",
           static_cast<unsigned>(assignment));
}

// See log_station_start_requested(). NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_connect_command(const esp_err_t status) noexcept {
  ESP_LOGD(kLogTag, "event=network.station_connect_command status=0x%08lX",
           static_cast<unsigned long>(status));
}

// See log_station_start_requested(). NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_disconnected(const std::uint8_t reason,
                              const network::NetworkPlatformFailure classified) noexcept {
  ESP_LOGD(kLogTag, "event=network.station_disconnected reason=%u classified_failure=%u",
           static_cast<unsigned>(reason), static_cast<unsigned>(classified));
}

// See log_station_start_requested(). NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_associated(const wifi_event_sta_connected_t& connected) noexcept {
  ESP_LOGD(kLogTag, "event=network.station_associated channel=%u authmode=%u aid=%u",
           static_cast<unsigned>(connected.channel), static_cast<unsigned>(connected.authmode),
           static_cast<unsigned>(connected.aid));
}

// See log_station_start_requested(). NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_usable_ip(const ip_event_got_ip_t& got_ip) noexcept {
  ESP_LOGD(kLogTag,
           "event=network.station_usable_ip address=" IPSTR " netmask=" IPSTR " gateway=" IPSTR,
           IP2STR(&got_ip.ip_info.ip), IP2STR(&got_ip.ip_info.netmask), IP2STR(&got_ip.ip_info.gw));
}

// See log_station_start_requested(). NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_station_ip_lost() noexcept { ESP_LOGD(kLogTag, "event=network.station_ip_lost"); }

// ESP-IDF logging macros expand to nested level checks; the source-level recovery flow has two
// branches. NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t initialize_system_nvs(bool& initialized) noexcept {
  esp_err_t status = nvs_flash_init();
  if (status == ESP_ERR_NVS_NO_FREE_PAGES || status == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_LOGW(kLogTag, "event=network.system_nvs_reinitialized reason=0x%08lX",
             static_cast<unsigned long>(status));
    status = nvs_flash_erase();
    if (status == ESP_OK) {
      status = nvs_flash_init();
    }
  }
  initialized = status == ESP_OK;
  return status;
}

}  // namespace

bool EspNetworkEntropy::random_u32(std::uint32_t& value) noexcept {
  esp_fill_random(&value, sizeof(value));
  return true;
}

EspWifiPlatform::~EspWifiPlatform() { shutdown(); }

bool EspWifiPlatform::read_station_mac(std::array<std::uint8_t, 6>& output) noexcept {
  output = {};
  return esp_read_mac(output.data(), ESP_MAC_WIFI_STA) == ESP_OK;
}

network::NetworkPlatformResult EspWifiPlatform::initialize(
    const network::DeviceNetworkNames& names) noexcept {
  if (initialized_) {
    return {};
  }
  esp_err_t status = initialize_system_nvs(system_nvs_initialized_);
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::initialization_failed, status);
  }
  status = esp_netif_init();
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::initialization_failed, status);
  }
  status = esp_event_loop_create_default();
  if (status == ESP_OK) {
    event_loop_owned_ = true;
  } else if (status != ESP_ERR_INVALID_STATE) {
    return failure(network::NetworkPlatformStatus::initialization_failed, status);
  }

  station_netif_ = esp_netif_create_default_wifi_sta();
  captive_netif_ = esp_netif_create_default_wifi_ap();
  if (station_netif_ == nullptr || captive_netif_ == nullptr) {
    shutdown();
    return failure(network::NetworkPlatformStatus::initialization_failed, ESP_ERR_NO_MEM);
  }

  wifi_init_config_t wifi_initialization = WIFI_INIT_CONFIG_DEFAULT();
  status = esp_wifi_init(&wifi_initialization);
  if (status != ESP_OK) {
    shutdown();
    return failure(network::NetworkPlatformStatus::initialization_failed, status);
  }
  wifi_initialized_ = true;
  status = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (status == ESP_OK) {
    status = esp_netif_set_hostname(station_netif_, names.hostname.c_str());
  }
  if (status == ESP_OK) {
    status = mdns_init();
  }
  if (status == ESP_OK) {
    mdns_initialized_ = true;
    status = mdns_hostname_set(names.hostname.c_str());
  }
  if (status == ESP_OK) {
    status = mdns_instance_name_set("Enenra");
  }
  if (status == ESP_OK) {
    status = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, this,
                                                 &wifi_event_instance_);
  }
  if (status == ESP_OK) {
    status = esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, event_handler, this,
                                                 &ip_event_instance_);
  }
  if (status != ESP_OK) {
    shutdown();
    return failure(network::NetworkPlatformStatus::initialization_failed, status);
  }
  initialized_ = true;
  return {};
}

network::NetworkPlatformResult EspWifiPlatform::start_captive(
    const network::CaptiveAccessConfiguration& configuration) noexcept {
  if (!initialized_) {
    return {.status = network::NetworkPlatformStatus::not_initialized};
  }
  if (configuration.ssid.empty() ||
      configuration.passphrase.size() != network::kCaptivePassphraseLength ||
      configuration.maximum_clients == 0U ||
      configuration.maximum_clients > network::kMaximumCaptiveClientCount) {
    return {.status = network::NetworkPlatformStatus::invalid_configuration};
  }

  wifi_config_t wifi_configuration{};
  std::copy(configuration.ssid.view().begin(), configuration.ssid.view().end(),
            wifi_configuration.ap.ssid);
  wifi_configuration.ap.ssid_len = static_cast<std::uint8_t>(configuration.ssid.size());
  wifi_configuration.ap.channel = 0U;
  wifi_configuration.ap.authmode = WIFI_AUTH_WPA2_PSK;
  wifi_configuration.ap.max_connection = configuration.maximum_clients;
  wifi_configuration.ap.beacon_interval = 100U;
  wifi_configuration.ap.pmf_cfg.required = false;

  network::NetworkPlatformResult result = set_mode(station_enabled_, true);
  if (!result.succeeded()) {
    return result;
  }
  std::copy(configuration.passphrase.view().begin(), configuration.passphrase.view().end(),
            wifi_configuration.ap.password);
  const esp_err_t status = esp_wifi_set_config(WIFI_IF_AP, &wifi_configuration);
  mbedtls_platform_zeroize(wifi_configuration.ap.password, sizeof(wifi_configuration.ap.password));
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }
  result = configure_captive_dns_offer();
  if (!result.succeeded()) {
    return result;
  }
  result = ensure_started();
  if (!result.succeeded()) {
    return result;
  }
  const esp_err_t dns_status = captive_dns_responder_.start(*captive_netif_);
  if (dns_status != ESP_OK) {
    if (station_enabled_) {
      static_cast<void>(set_mode(true, false));
    } else if (wifi_started_) {
      static_cast<void>(esp_wifi_stop());
      wifi_started_ = false;
    }
    return failure(network::NetworkPlatformStatus::command_failed, dns_status);
  }
  captive_enabled_ = true;
  return {};
}

network::NetworkPlatformResult EspWifiPlatform::stop_captive() noexcept {
  if (!initialized_) {
    return {.status = network::NetworkPlatformStatus::not_initialized};
  }
  if (!captive_enabled_) {
    return {};
  }
  if (station_enabled_) {
    const network::NetworkPlatformResult result = set_mode(true, false);
    if (!result.succeeded()) {
      return result;
    }
  } else if (wifi_started_) {
    const esp_err_t status = esp_wifi_stop();
    if (status != ESP_OK) {
      return failure(network::NetworkPlatformStatus::command_failed, status);
    }
    wifi_started_ = false;
  }
  captive_dns_responder_.stop();
  captive_enabled_ = false;
  return {};
}

network::NetworkPlatformResult EspWifiPlatform::start_station(
    const network::StationNetworkConfiguration& configuration, const bool keep_captive,
    const std::uint32_t station_attempt) noexcept {
  if (!initialized_) {
    return {.status = network::NetworkPlatformStatus::not_initialized};
  }
  if (network::validate_station_network_configuration(configuration) !=
          network::NetworkConfigurationStatus::ok ||
      !configuration.credentials.configured()) {
    return {.status = network::NetworkPlatformStatus::invalid_configuration};
  }

  if (station_enabled_) {
    const auto stopped = stop_station();
    if (!stopped.succeeded()) {
      return stopped;
    }
  }
  // STA_STOP runs after the old netif has been torn down, even for a same-SSID replacement.
  if (waiting_for_station_stop_.load()) {
    return {.status = network::NetworkPlatformStatus::waiting_for_station_stop};
  }

  const bool retain_captive = keep_captive && captive_enabled_;
  log_station_start_requested(retain_captive, configuration.credentials.hidden,
                              configuration.profile.assignment);
  network::NetworkPlatformResult result = set_mode(true, retain_captive);
  if (!result.succeeded()) {
    return result;
  }
  station_enabled_ = true;
  if (!retain_captive) {
    captive_dns_responder_.stop();
  }

  wifi_config_t wifi_configuration{};
  std::copy(configuration.credentials.ssid.view().begin(),
            configuration.credentials.ssid.view().end(), wifi_configuration.sta.ssid);
  std::copy(configuration.credentials.passphrase.view().begin(),
            configuration.credentials.passphrase.view().end(), wifi_configuration.sta.password);
  wifi_configuration.sta.scan_method =
      configuration.credentials.hidden ? WIFI_ALL_CHANNEL_SCAN : WIFI_FAST_SCAN;
  wifi_configuration.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  wifi_configuration.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  wifi_configuration.sta.pmf_cfg.required = false;
  wifi_configuration.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  wifi_configuration.sta.failure_retry_cnt = 0U;

  esp_err_t status = esp_wifi_set_config(WIFI_IF_STA, &wifi_configuration);
  mbedtls_platform_zeroize(wifi_configuration.sta.password,
                           sizeof(wifi_configuration.sta.password));
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }
  result = apply_station_ip(configuration.profile);
  if (!result.succeeded()) {
    return result;
  }
  configure_sntp(configuration.profile);
  result = ensure_started();
  if (!result.succeeded()) {
    return result;
  }
  captive_enabled_ = retain_captive;
  station_attempt_.store(station_attempt);
  status = esp_wifi_connect();
  log_station_connect_command(status);
  return status == ESP_OK ? network::NetworkPlatformResult{}
                          : failure(network::NetworkPlatformStatus::command_failed, status);
}

network::NetworkPlatformResult EspWifiPlatform::stop_station() noexcept {
  if (!initialized_) {
    return {.status = network::NetworkPlatformStatus::not_initialized};
  }
  if (!station_enabled_) {
    stop_sntp();
    return {};
  }
  if (wifi_started_) {
    waiting_for_station_stop_.store(true);
    const esp_err_t status = captive_enabled_ ? esp_wifi_set_mode(WIFI_MODE_AP) : esp_wifi_stop();
    if (status != ESP_OK) {
      waiting_for_station_stop_.store(false);
      return failure(network::NetworkPlatformStatus::command_failed, status);
    }
    wifi_started_ = captive_enabled_;
  }
  station_enabled_ = false;
  stop_sntp();
  return {};
}

network::NetworkPlatformResult EspWifiPlatform::connect_station() noexcept {
  if (!initialized_ || !wifi_started_ || !station_enabled_) {
    return {.status = network::NetworkPlatformStatus::not_initialized};
  }
  const esp_err_t status = esp_wifi_connect();
  return status == ESP_OK ? network::NetworkPlatformResult{}
                          : failure(network::NetworkPlatformStatus::command_failed, status);
}

void EspWifiPlatform::service_sntp() noexcept {
  const auto reply = take_sntp_reply();
  const auto now_us = esp_timer_get_time();
  const auto now_ms = static_cast<core::MonotonicTimeMs>(now_us) / 1'000U;
  esp_err_t detail = ESP_ERR_TIMEOUT;
  std::int64_t applied{};
  if (reply.pending && sntp_initialized_) {
    detail = ESP_ERR_INVALID_ARG;
    const bool success = network::apply_sntp_candidate(
        reply.utc.tv_sec, reply.utc.tv_usec, now_us - reply.received_us,
        [&](std::int64_t seconds, std::int64_t micros) {
          const timeval utc{.tv_sec = seconds, .tv_usec = static_cast<suseconds_t>(micros)};
          applied = seconds;
          detail = ESP_FAIL;
          return settimeofday(&utc, nullptr) == 0;
        });
    if (success) {
      detail = ESP_OK;
    }
  }
  taskENTER_CRITICAL(&event_lock_);
  if ((reply.pending && sntp_initialized_) ||
      (sntp_first_reply_deadline_ms_ != 0U && now_ms >= sntp_first_reply_deadline_ms_)) {
    sntp_first_reply_deadline_ms_ = 0U;
    sntp_state_ = detail == ESP_OK ? network::SntpSynchronizationState::synchronized
                                   : network::SntpSynchronizationState::failed;
    if (detail == ESP_OK) {
      last_sntp_success_unix_seconds_ = applied;
    }
    last_sntp_failure_detail_ = static_cast<std::uint32_t>(detail);
    ++sntp_event_revision_;
  }
  taskEXIT_CRITICAL(&event_lock_);
}

bool EspWifiPlatform::poll_event(network::NetworkPlatformEvent& event) noexcept {
  captive_dns_responder_.service();
  taskENTER_CRITICAL(&event_lock_);
  if (event_size_ == 0U) {
    taskEXIT_CRITICAL(&event_lock_);
    return false;
  }
  event = events_[event_head_];
  event_head_ = (event_head_ + 1U) % events_.size();
  --event_size_;
  taskEXIT_CRITICAL(&event_lock_);
  return true;
}

network::NetworkPlatformDiagnostics EspWifiPlatform::diagnostics() const noexcept {
  taskENTER_CRITICAL(&event_lock_);
  const network::NetworkPlatformDiagnostics diagnostics{
      .dropped_event_count = dropped_event_count_,
      .sntp_event_revision = sntp_event_revision_,
      .sntp_source = sntp_source_,
      .sntp_state = sntp_state_,
      .last_sntp_success_unix_seconds = last_sntp_success_unix_seconds_,
      .last_sntp_failure_detail = last_sntp_failure_detail_,
  };
  taskEXIT_CRITICAL(&event_lock_);
  return diagnostics;
}

network::NetworkPlatformResult EspWifiPlatform::apply_station_ip(
    const network::StationNetworkProfile& profile) noexcept {
  if (profile.assignment == network::IpAssignmentMode::dhcp) {
    const esp_err_t status = esp_netif_dhcpc_start(station_netif_);
    return status == ESP_OK || status == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED
               ? network::NetworkPlatformResult{}
               : failure(network::NetworkPlatformStatus::command_failed, status);
  }

  esp_err_t status = esp_netif_dhcpc_stop(station_netif_);
  if (status != ESP_OK && status != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }
  const network::StaticIpv4Profile& profile_ip = profile.static_ipv4;
  const std::uint32_t logical_netmask =
      0xFFFF'FFFFU << static_cast<std::uint32_t>(32U - profile_ip.prefix_length);
  esp_netif_ip_info_t ip{};
  ip.ip.addr = address_value(profile_ip.address);
  ip.netmask.addr = esp_netif_htonl(logical_netmask);
  ip.gw.addr = profile_ip.gateway.present ? address_value(profile_ip.gateway.value) : 0U;
  status = esp_netif_set_ip_info(station_netif_, &ip);
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }

  // Setting static IP info on the station clears the main and backup DNS slots in ESP-NETIF.
  for (std::size_t index = 0U; index < profile_ip.dns_servers.size(); ++index) {
    esp_netif_dns_info_t dns{};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4.addr = address_value(profile_ip.dns_servers[index]);
    const esp_netif_dns_type_t type = index == 0U ? ESP_NETIF_DNS_MAIN : ESP_NETIF_DNS_BACKUP;
    status = esp_netif_set_dns_info(station_netif_, type, &dns);
    if (status != ESP_OK) {
      return failure(network::NetworkPlatformStatus::command_failed, status);
    }
  }
  return {};
}

network::OptionalIpv4Address EspWifiPlatform::captive_address() const noexcept {
  esp_netif_ip_info_t ip{};
  if (!captive_enabled_ || esp_netif_get_ip_info(captive_netif_, &ip) != ESP_OK ||
      ip.ip.addr == 0U) {
    return {};
  }
  return {.value = network::Ipv4Address::from_octets(esp_ip4_addr1(&ip.ip), esp_ip4_addr2(&ip.ip),
                                                     esp_ip4_addr3(&ip.ip), esp_ip4_addr4(&ip.ip)),
          .present = true};
}

network::NetworkPlatformResult EspWifiPlatform::configure_captive_dns_offer() noexcept {
  esp_netif_ip_info_t ip{};
  esp_err_t status = esp_netif_get_ip_info(captive_netif_, &ip);
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }

  status = esp_netif_dhcps_stop(captive_netif_);
  if (status != ESP_OK && status != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }

  esp_netif_dns_info_t dns{};
  dns.ip.type = ESP_IPADDR_TYPE_V4;
  dns.ip.u_addr.ip4.addr = ip.ip.addr;
  status = esp_netif_set_dns_info(captive_netif_, ESP_NETIF_DNS_MAIN, &dns);
  std::uint8_t offer_dns = 1U;
  if (status == ESP_OK) {
    status = esp_netif_dhcps_option(captive_netif_, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                                    &offer_dns, sizeof(offer_dns));
  }
  const esp_err_t start_status = esp_netif_dhcps_start(captive_netif_);
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }
  return start_status == ESP_OK || start_status == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED
             ? network::NetworkPlatformResult{}
             : failure(network::NetworkPlatformStatus::command_failed, start_status);
}

void EspWifiPlatform::configure_sntp(const network::StationNetworkProfile& profile) noexcept {
  stop_sntp();
  active_sntp_servers_.clear();

  const network::SntpSelection selection = network::select_sntp_servers(profile);
  if (selection.tier == network::SntpSourceTier::explicit_configuration) {
    for (const network::SntpServerName& server : selection.configured_servers) {
      core::HostAddress address{};
      network::SntpServerName normalized{};
      if (core::parse_host_address(server.view(), address) &&
          normalized.assign(address.normalized(server.view()))) {
        static_cast<void>(active_sntp_servers_.push_back(normalized));
      }
    }
  } else {
    network::SntpServerName server{};
    static_cast<void>(server.assign(selection.default_server));
    static_cast<void>(active_sntp_servers_.push_back(server));
  }

  static_assert(CONFIG_LWIP_SNTP_MAX_SERVERS >= network::kMaximumSntpServerCount);
  esp_sntp_config_t configuration{};
  configuration.smooth_sync = false;
  configuration.server_from_dhcp = false;
  configuration.wait_for_sync = false;
  configuration.start = true;
  configuration.sync_cb = nullptr;
  configuration.renew_servers_after_new_IP = false;
  configuration.ip_event_to_renew = IP_EVENT_STA_GOT_IP;
  configuration.index_of_first_server = 0U;
  configuration.num_of_servers = active_sntp_servers_.size();
  for (std::size_t index = 0U; index < active_sntp_servers_.size(); ++index) {
    configuration.servers[index] = active_sntp_servers_[index].c_str();
  }

  const esp_err_t status = esp_netif_sntp_init(&configuration);
  taskENTER_CRITICAL(&event_lock_);
  sntp_source_ = selection.tier;
  sntp_initialized_ = status == ESP_OK;
  sntp_state_ = status == ESP_OK ? network::SntpSynchronizationState::synchronizing
                                 : network::SntpSynchronizationState::failed;
  last_sntp_failure_detail_ = status == ESP_OK ? 0U : static_cast<std::uint32_t>(status);
  if (status != ESP_OK) {
    ++sntp_event_revision_;
  }
  taskEXIT_CRITICAL(&event_lock_);
}

void EspWifiPlatform::stop_sntp() noexcept {
  if (sntp_initialized_) {
    esp_netif_sntp_deinit();
  }
  static_cast<void>(take_sntp_reply());
  taskENTER_CRITICAL(&event_lock_);
  sntp_initialized_ = false;
  sntp_state_ = network::SntpSynchronizationState::inactive;
  sntp_first_reply_deadline_ms_ = 0U;
  taskEXIT_CRITICAL(&event_lock_);
}

network::NetworkPlatformResult EspWifiPlatform::set_mode(const bool station_enabled,
                                                         const bool captive_enabled) noexcept {
  wifi_mode_t mode = WIFI_MODE_NULL;
  if (station_enabled && captive_enabled) {
    mode = WIFI_MODE_APSTA;
  } else if (station_enabled) {
    mode = WIFI_MODE_STA;
  } else if (captive_enabled) {
    mode = WIFI_MODE_AP;
  }
  const esp_err_t status = esp_wifi_set_mode(mode);
  return status == ESP_OK ? network::NetworkPlatformResult{}
                          : failure(network::NetworkPlatformStatus::command_failed, status);
}

network::NetworkPlatformResult EspWifiPlatform::ensure_started() noexcept {
  if (wifi_started_) {
    return {};
  }
  const esp_err_t status = esp_wifi_start();
  if (status != ESP_OK) {
    return failure(network::NetworkPlatformStatus::command_failed, status);
  }
  wifi_started_ = true;
  return {};
}

void EspWifiPlatform::enqueue(network::NetworkPlatformEvent event) noexcept {
  event.station_attempt = station_attempt_.load();
  event.observed_ms = static_cast<core::MonotonicTimeMs>(esp_timer_get_time()) / 1'000U;
  taskENTER_CRITICAL(&event_lock_);
  if (event.id == network::NetworkPlatformEventId::station_usable_ip &&
      sntp_state_ == network::SntpSynchronizationState::synchronizing &&
      sntp_first_reply_deadline_ms_ == 0U) {
    sntp_first_reply_deadline_ms_ =
        core::monotonic_deadline_after(event.observed_ms, kSntpFirstReplyTimeoutMs);
  } else if (event.id == network::NetworkPlatformEventId::station_ip_lost ||
             event.id == network::NetworkPlatformEventId::station_disconnected) {
    sntp_first_reply_deadline_ms_ = 0U;
  }
  if (event_size_ == events_.size()) {
    if (dropped_event_count_ != std::numeric_limits<std::uint32_t>::max()) {
      ++dropped_event_count_;
    }
  } else {
    events_[(event_head_ + event_size_) % events_.size()] = event;
    ++event_size_;
  }
  taskEXIT_CRITICAL(&event_lock_);
}

void EspWifiPlatform::shutdown() noexcept {
  stop_sntp();
  captive_dns_responder_.stop();
  if (wifi_event_instance_ != nullptr) {
    static_cast<void>(
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_instance_));
    wifi_event_instance_ = nullptr;
  }
  if (ip_event_instance_ != nullptr) {
    static_cast<void>(
        esp_event_handler_instance_unregister(IP_EVENT, ESP_EVENT_ANY_ID, ip_event_instance_));
    ip_event_instance_ = nullptr;
  }
  if (wifi_started_) {
    static_cast<void>(esp_wifi_stop());
    wifi_started_ = false;
  }
  if (wifi_initialized_) {
    static_cast<void>(esp_wifi_deinit());
    wifi_initialized_ = false;
  }
  if (mdns_initialized_) {
    mdns_free();
    mdns_initialized_ = false;
  }
  if (station_netif_ != nullptr) {
    esp_netif_destroy_default_wifi(station_netif_);
    station_netif_ = nullptr;
  }
  if (captive_netif_ != nullptr) {
    esp_netif_destroy_default_wifi(captive_netif_);
    captive_netif_ = nullptr;
  }
  if (event_loop_owned_) {
    static_cast<void>(esp_event_loop_delete_default());
    event_loop_owned_ = false;
  }
  if (system_nvs_initialized_) {
    static_cast<void>(nvs_flash_deinit());
    system_nvs_initialized_ = false;
  }
  initialized_ = false;
  station_enabled_ = false;
  station_associated_ = false;
  station_has_ip_ = false;
  waiting_for_station_stop_.store(false);
  captive_enabled_ = false;
}

void EspWifiPlatform::event_handler(void* const argument, const esp_event_base_t event_base,
                                    const std::int32_t event_id, void* const event_data) noexcept {
  auto& self = *static_cast<EspWifiPlatform*>(argument);
  if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_STOP) {
    self.station_associated_ = false;
    self.station_has_ip_ = false;
    self.waiting_for_station_stop_.store(false);
  } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
    const auto& disconnected = *static_cast<wifi_event_sta_disconnected_t*>(event_data);
    self.station_associated_ = false;
    self.station_has_ip_ = false;
    const network::NetworkPlatformFailure classified = disconnect_failure(disconnected.reason);
    log_station_disconnected(disconnected.reason, classified);
    self.enqueue({.id = network::NetworkPlatformEventId::station_disconnected,
                  .failure = classified,
                  .detail = disconnected.reason});
  } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_CONNECTED) {
    const auto& connected = *static_cast<wifi_event_sta_connected_t*>(event_data);
    self.station_associated_ = true;
    log_station_associated(connected);
  } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED) {
    const auto& connected = *static_cast<wifi_event_ap_staconnected_t*>(event_data);
    self.enqueue(
        {.id = network::NetworkPlatformEventId::captive_client_joined, .detail = connected.aid});
  } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STADISCONNECTED) {
    const auto& disconnected = *static_cast<wifi_event_ap_stadisconnected_t*>(event_data);
    self.enqueue(
        {.id = network::NetworkPlatformEventId::captive_client_left, .detail = disconnected.aid});
  } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
    const auto& got_ip = *static_cast<ip_event_got_ip_t*>(event_data);
    if (!self.station_associated_ || got_ip.esp_netif != self.station_netif_ ||
        got_ip.ip_info.ip.addr == 0U) {
      return;
    }
    self.station_has_ip_ = true;
    log_station_usable_ip(got_ip);
    self.enqueue(
        {.id = network::NetworkPlatformEventId::station_usable_ip,
         .station_ipv4 = {.value = network::Ipv4Address::from_octets(
                              esp_ip4_addr1(&got_ip.ip_info.ip), esp_ip4_addr2(&got_ip.ip_info.ip),
                              esp_ip4_addr3(&got_ip.ip_info.ip), esp_ip4_addr4(&got_ip.ip_info.ip)),
                          .present = true}});
  } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_LOST_IP) {
    if (!self.station_has_ip_) {
      return;
    }
    self.station_has_ip_ = false;
    log_station_ip_lost();
    self.enqueue({.id = network::NetworkPlatformEventId::station_ip_lost,
                  .failure = network::NetworkPlatformFailure::ip_configuration_rejected});
  }
}

}  // namespace enenra::station
