#pragma once

/// @file
/// @brief Private state and route interfaces for the ESP-IDF Web adapter.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "enenra/web/status_runtime.h"
#include "esp_http_server.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace enenra::web::http_detail {

inline constexpr char kLogTag[] = "web_status";
inline constexpr char kHttpBadRequest[] = "400 Bad Request";
inline constexpr char kHttpForbidden[] = "403 Forbidden";
inline constexpr char kHttpServiceUnavailable[] = "503 Service Unavailable";
inline constexpr std::string_view kStatusRequestRejected{"request_rejected"};
inline constexpr std::string_view kStatusInvalidRequest{"invalid_request"};
inline constexpr TickType_t kRequestLockWaitTicks = pdMS_TO_TICKS(10U);
inline constexpr std::uint32_t kWebTaskStackBytes = 6'144U;
inline constexpr std::size_t kMaximumContentTypeHeaderBytes = 64U;
inline constexpr std::size_t kMaximumRequestMarkerHeaderBytes = 8U;
inline constexpr std::size_t kMaximumHostHeaderBytes = 96U;
inline constexpr std::size_t kMaximumOriginHeaderBytes = 160U;

struct WebSnapshotStorage {
  core::StationSnapshot latest_station{};
  core::StationSnapshot request_station{};
  core::DriverInputDiagnosticsSnapshot latest_driver_input_diagnostics{};
  core::DriverInputDiagnosticsSnapshot request_driver_input_diagnostics{};
  core::InventoryDiagnosticsSnapshot latest_inventory_diagnostics{};
  core::InventoryDiagnosticsSnapshot request_inventory_diagnostics{};
  core::MaintenanceDiagnosticsSnapshot latest_maintenance_diagnostics{};
  core::MaintenanceDiagnosticsSnapshot request_maintenance_diagnostics{};
  core::SystemHealthSnapshot latest_system_health{};
  core::SystemHealthSnapshot request_system_health{};
  time::WallClockSnapshot latest_system_time{};
  time::WallClockSnapshot request_system_time{};
  weather::WeatherSnapshot latest_weather{};
  weather::WeatherSnapshot request_weather{};
  mqtt::PublisherDiagnostics latest_mqtt{};
  core::AmbientLightSnapshot latest_light{};
  mqtt::PublisherDiagnostics request_mqtt{};
  network::NetworkDiagnosticsSnapshot latest_network{};
  network::NetworkDiagnosticsSnapshot request_network{};
  core::StationLoopDiagnosticsSnapshot latest_station_loop{};
  core::StationLoopDiagnosticsSnapshot request_station_loop{};
  core::RecurringTaskDiagnosticsSnapshot latest_weather_worker{};
  core::RecurringTaskDiagnosticsSnapshot request_weather_worker{};
  core::RecurringTaskDiagnosticsSnapshot latest_mqtt_worker{};
  core::RecurringTaskDiagnosticsSnapshot request_mqtt_worker{};
};

extern WebSnapshotStorage web_snapshot_storage;

struct ManualTimeReceipt {
  std::uint64_t request_id;
  time::ManualTimeSynchronizationResult result;
  core::MonotonicTimeMs completed_ms;
};

struct MaintenanceAdmission {
  std::uint64_t request_id;
  core::OperationStatus status;
  core::MonotonicTimeMs requested_ms;
};

struct MaintenanceProgress {
  std::uint64_t request_id;
  core::MaintenanceDiagnostic diagnostic;
};

struct TargetState {
  WebSnapshotStorage* snapshots{&web_snapshot_storage};
  history::TrendHistoryService* history{};
  auth::OwnerCredentialService* owner_credentials{};
  httpd_handle_t server{};
  StaticSemaphore_t station_mutex_storage{};
  StaticSemaphore_t history_mutex_storage{};
  StaticSemaphore_t configuration_mutex_storage{};
  StaticSemaphore_t system_health_mutex_storage{};
  StaticSemaphore_t weather_mutex_storage{};
  StaticSemaphore_t significant_events_mutex_storage{};
  StaticSemaphore_t network_configuration_mutex_storage{};
  StaticSemaphore_t inventory_control_mutex_storage{};
  StaticSemaphore_t maintenance_mutex_storage{};
  StaticSemaphore_t manual_time_mutex_storage{};
  SemaphoreHandle_t station_mutex{};
  SemaphoreHandle_t history_mutex{};
  SemaphoreHandle_t configuration_mutex{};
  SemaphoreHandle_t system_health_mutex{};
  SemaphoreHandle_t weather_mutex{};
  SemaphoreHandle_t significant_events_mutex{};
  SemaphoreHandle_t network_configuration_mutex{};
  SemaphoreHandle_t inventory_control_mutex{};
  SemaphoreHandle_t maintenance_mutex{};
  SemaphoreHandle_t manual_time_mutex{};
  const core::ConfigurationRegistry* configuration_registry{};
  core::SignificantEventRing* significant_events{};
  core::ConfigurationSnapshot latest_configuration{};
  core::ConfigurationSnapshot request_configuration{};
  ConfigurationMutationMailbox configuration_mutation_mailbox{};
  ParsedConfigurationMutationRequest parsed_configuration_mutation{};
  ConfigurationMutationSubmissionSnapshot request_configuration_mutation{};
  NetworkConfigurationMailbox network_configuration_mailbox{};
  // Station-owned until copied under the mailbox mutex.
  std::uint64_t pending_network_start_id{};
  network::NetworkConfigurationStartResult pending_network_start{};
  ParsedNetworkConfigurationRequest parsed_network_configuration{};
  network::StationNetworkConfiguration merged_network_configuration{};
  NetworkConfigurationSubmissionSnapshot request_network_configuration{};
  InventoryControlMailbox inventory_control_mailbox{};
  std::uint64_t pending_inventory_result_id{};
  InventoryControlExecutionStatus pending_inventory_result{};
  InventoryControlSubmissionSnapshot request_inventory_control{};
  MaintenanceMailbox maintenance_mailbox{};
  std::optional<MaintenanceAdmission> pending_maintenance_admission;
  std::optional<MaintenanceProgress> pending_maintenance_progress;
  MaintenanceSubmissionSnapshot request_maintenance{};
  ManualTimeMailbox manual_time_mailbox{};
  std::optional<ManualTimeReceipt> pending_manual_time_result;
  ManualTimeSubmissionSnapshot request_manual_time{};
  network::DeviceNetworkNames network_names{};
  std::array<char, kMaximumContentTypeHeaderBytes> content_type_header{};
  std::array<char, kMaximumRequestMarkerHeaderBytes> request_marker_header{};
  std::array<char, kMaximumHostHeaderBytes> host_header{};
  std::array<char, kMaximumOriginHeaderBytes> origin_header{};
  std::uint64_t authentication_revision{};
  std::uint64_t boot_id{};
  bool has_station{};
  bool has_driver_input_diagnostics{};
  bool has_inventory_diagnostics{};
  std::atomic<bool> inventory_control_available;
  bool has_maintenance_diagnostics{};
  bool has_configuration{};
};

extern TargetState target_state;

[[nodiscard]] inline core::MonotonicTimeMs monotonic_ms() noexcept {
  return static_cast<core::MonotonicTimeMs>(esp_timer_get_time() / 1'000);
}

[[nodiscard]] inline bool take(const SemaphoreHandle_t mutex,
                               const TickType_t wait_ticks) noexcept {
  return mutex != nullptr && xSemaphoreTake(mutex, wait_ticks) == pdTRUE;
}

inline void give(const SemaphoreHandle_t mutex) noexcept {
  if (mutex != nullptr) {
    static_cast<void>(xSemaphoreGive(mutex));
  }
}

template <std::size_t Size>
[[nodiscard]] bool capture_header(httpd_req_t* const request, const char* const name,
                                  std::array<char, Size>& storage, std::string_view& output,
                                  bool& present) noexcept {
  const std::size_t length = httpd_req_get_hdr_value_len(request, name);
  present = length != 0U;
  output = {};
  if (!present) {
    return true;
  }
  if (length >= storage.size() ||
      httpd_req_get_hdr_value_str(request, name, storage.data(), storage.size()) != ESP_OK) {
    return false;
  }
  output = {storage.data(), length};
  return true;
}

[[nodiscard]] esp_err_t begin_live_json(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t send_temporarily_unavailable(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t send_status_json(httpd_req_t* request, const char* status_line,
                                         std::string_view status,
                                         std::uint32_t retry_after_seconds = 0U) noexcept;
[[nodiscard]] bool response_chunk(void* context, std::string_view chunk) noexcept;
[[nodiscard]] bool copy_configuration(TargetState& state, core::ConfigurationSnapshot& output,
                                      bool& available) noexcept;

[[nodiscard]] esp_err_t station_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t diagnostics_overview_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t assessment_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t history_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t weather_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t configuration_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t configuration_mutation_operation_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t network_configuration_operation_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t system_health_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t platform_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t mqtt_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t ambient_light_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t network_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t system_time_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t time_zone_catalog_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t manual_time_operation_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t driver_input_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t inventory_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t inventory_control_operation_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t maintenance_diagnostics_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t significant_events_handler(httpd_req_t* request) noexcept;

[[nodiscard]] esp_err_t configuration_mutation_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t owner_password_create_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t owner_password_replace_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t network_credentials_submit_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t network_profile_submit_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t manual_time_synchronize_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t inventory_rescan_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t inventory_accept_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t inventory_reject_handler(httpd_req_t* request) noexcept;
[[nodiscard]] esp_err_t maintenance_execute_handler(httpd_req_t* request) noexcept;

}  // namespace enenra::web::http_detail
