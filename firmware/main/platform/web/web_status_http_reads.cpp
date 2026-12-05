#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

#include "enenra/platform/platform_diagnostics.h"
#include "enenra/web/ambient_light_api.h"
#include "enenra/web/diagnostics_overview_api.h"
#include "enenra/web/driver_input_diagnostics_api.h"
#include "enenra/web/inventory_diagnostics_api.h"
#include "enenra/web/mqtt_diagnostics_api.h"
#include "enenra/web/network_diagnostics_api.h"
#include "enenra/web/platform_diagnostics_api.h"
#include "enenra/web/significant_events_api.h"
#include "enenra/web/system_health_api.h"
#include "enenra/web/system_time_api.h"
#include "enenra/web/weather_api.h"
#include "esp_attr.h"
#include "web_status_http_internal.h"

namespace enenra::web::http_detail {

[[nodiscard]] bool copy_configuration(TargetState& state, core::ConfigurationSnapshot& output,
                                      bool& available) noexcept {
  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_configuration;
  if (available) {
    output = state.latest_configuration;
  }
  give(state.configuration_mutex);
  return true;
}

namespace {

constexpr char kHttpNotModified[] = "304 Not Modified";
constexpr std::size_t kMaximumEntityHeaderBytes = WebEntityTag::kCapacity;
constexpr std::size_t kMaximumHistoryQueryBytes = 64U;
constexpr std::size_t kResponseBatchBytes = 1'024U;
static_assert(kResponseBatchBytes % kWebJsonChunkBytes == 0U);
EXT_RAM_BSS_ATTR std::array<char, kResponseBatchBytes> response_buffer;

struct HistoryRequestContext {
  TargetState* state{};
  history::TrendHistorySnapshot snapshot{};
};

struct SignificantEventRequestContext {
  TargetState* state{};
  core::SignificantEventRingSnapshot snapshot{};
};

struct MaintenanceCopyAvailability {
  std::optional<core::MonotonicTimeMs> station_copied_ms;
  bool diagnostics{};
  bool station{};
};

struct StationCopyAvailability {
  bool station{};
};

[[nodiscard]] bool request_matches(httpd_req_t* const request,
                                   const WebEntityTag& current) noexcept {
  const std::size_t length = httpd_req_get_hdr_value_len(request, "If-None-Match");
  if (length == 0U || length >= kMaximumEntityHeaderBytes) {
    return false;
  }
  std::array<char, kMaximumEntityHeaderBytes> value{};
  if (httpd_req_get_hdr_value_str(request, "If-None-Match", value.data(), value.size()) != ESP_OK) {
    return false;
  }
  return entity_tag_matches(std::string_view{value.data(), length}, current);
}

[[nodiscard]] esp_err_t begin_json(httpd_req_t* const request,
                                   const WebEntityTag& entity) noexcept {
  if (httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-cache") != ESP_OK ||
      httpd_resp_set_hdr(request, "ETag", entity.c_str()) != ESP_OK) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

[[nodiscard]] esp_err_t send_not_modified(httpd_req_t* const request,
                                          const WebEntityTag& entity) noexcept {
  if (httpd_resp_set_status(request, kHttpNotModified) != ESP_OK ||
      httpd_resp_set_hdr(request, "ETag", entity.c_str()) != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, nullptr, 0U);
}

[[nodiscard]] bool copy_station(TargetState& state, core::StationSnapshot& output,
                                StationCopyAvailability& availability) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  availability.station = state.has_station;
  if (availability.station) {
    output = state.snapshots->latest_station;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_driver_input_diagnostics(TargetState& state,
                                                 core::DriverInputDiagnosticsSnapshot& output,
                                                 bool& available) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_driver_input_diagnostics;
  if (available) {
    output = state.snapshots->latest_driver_input_diagnostics;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_inventory_diagnostics(TargetState& state,
                                              core::InventoryDiagnosticsSnapshot& output,
                                              bool& available) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_inventory_diagnostics;
  if (available) {
    output = state.snapshots->latest_inventory_diagnostics;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_maintenance_diagnostics(
    TargetState& state, core::MaintenanceDiagnosticsSnapshot& output,
    core::StationSnapshot& station, MaintenanceSubmissionSnapshot& submission,
    MaintenanceCopyAvailability& availability) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  availability.diagnostics = state.has_maintenance_diagnostics;
  availability.station = state.has_station;
  if (availability.diagnostics) {
    output = state.snapshots->latest_maintenance_diagnostics;
  }
  if (availability.station) {
    station = state.snapshots->latest_station;
  }
  availability.station_copied_ms = monotonic_ms();
  give(state.station_mutex);
  if (!take(state.maintenance_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  submission = state.maintenance_mailbox.snapshot();
  give(state.maintenance_mutex);
  return true;
}

[[nodiscard]] bool capture_history(TargetState& state,
                                   history::TrendHistorySnapshot& output) noexcept {
  if (!take(state.history_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (state.history == nullptr) {
    give(state.history_mutex);
    return false;
  }
  output = state.history->snapshot();
  give(state.history_mutex);
  return true;
}

[[nodiscard]] bool copy_system_health(TargetState& state,
                                      core::SystemHealthSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_system_health;
  output.revision += state.authentication_revision;
  give(state.system_health_mutex);
  if (state.owner_credentials != nullptr) {
    output.authentication =
        auth::owner_credential_health(state.owner_credentials->snapshot(monotonic_ms()));
  }
  return true;
}

[[nodiscard]] bool copy_runtime_task_diagnostics(TargetState& state) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  state.snapshots->request_station_loop = state.snapshots->latest_station_loop;
  state.snapshots->request_weather_worker = state.snapshots->latest_weather_worker;
  state.snapshots->request_mqtt_worker = state.snapshots->latest_mqtt_worker;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_system_time(TargetState& state, time::WallClockSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_system_time;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_weather(TargetState& state, weather::WeatherSnapshot& output) noexcept {
  if (!take(state.weather_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_weather;
  give(state.weather_mutex);
  return true;
}

[[nodiscard]] bool copy_mqtt(TargetState& state, mqtt::PublisherDiagnostics& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_mqtt;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_network(TargetState& state,
                                network::NetworkDiagnosticsSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_network;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool capture_significant_events(TargetState& state,
                                              core::SignificantEventRingSnapshot& output) noexcept {
  if (!take(state.significant_events_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (state.significant_events == nullptr) {
    give(state.significant_events_mutex);
    return false;
  }
  output = state.significant_events->snapshot();
  give(state.significant_events_mutex);
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus read_significant_event(
    TargetState& state, const core::SignificantEventRingSnapshot& snapshot,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  if (!take(state.significant_events_mutex, kRequestLockWaitTicks)) {
    return core::SignificantEventRingStatus::snapshot_expired;
  }
  if (state.significant_events == nullptr) {
    give(state.significant_events_mutex);
    return core::SignificantEventRingStatus::snapshot_expired;
  }
  const core::SignificantEventRingStatus status =
      state.significant_events->read(snapshot, offset, output);
  give(state.significant_events_mutex);
  return status;
}

[[nodiscard]] bool significant_events_snapshot_callback(
    void* const context, core::SignificantEventRingSnapshot& output) noexcept {
  output = static_cast<SignificantEventRequestContext*>(context)->snapshot;
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus significant_events_read_callback(
    void* const context, const core::SignificantEventRingSnapshot& snapshot,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  return read_significant_event(*static_cast<SignificantEventRequestContext*>(context)->state,
                                snapshot, offset, output);
}

[[nodiscard]] history::TrendHistoryStatus read_history(
    TargetState& state, const history::TrendHistorySnapshot& snapshot, const std::size_t offset,
    history::TrendBucket& output) noexcept {
  if (!take(state.history_mutex, kRequestLockWaitTicks)) {
    return history::TrendHistoryStatus::snapshot_expired;
  }
  if (state.history == nullptr) {
    give(state.history_mutex);
    return history::TrendHistoryStatus::snapshot_expired;
  }
  const history::TrendHistoryStatus status = state.history->read_bucket(snapshot, offset, output);
  give(state.history_mutex);
  return status;
}

// The HTTP server executes one handler at a time, so streamed responses share one PSRAM buffer.
struct BufferedResponse {
  httpd_req_t* request;
  std::size_t size{};

  [[nodiscard]] bool flush() noexcept {
    const std::size_t pending = std::exchange(size, 0U);
    return pending == 0U || response_chunk(request, {response_buffer.data(), pending});
  }

  [[nodiscard]] static bool write(void* const context, const std::string_view chunk) noexcept {
    auto& response = *static_cast<BufferedResponse*>(context);
    if (chunk.size() > response_buffer.size() - response.size && !response.flush()) {
      return false;
    }
    if (chunk.size() > response_buffer.size()) {
      return response_chunk(response.request, chunk);
    }
    response.size += chunk.copy(response_buffer.data() + response.size, chunk.size());
    return true;
  }
};

[[nodiscard]] bool history_snapshot(void* const context,
                                    history::TrendHistorySnapshot& output) noexcept {
  output = static_cast<HistoryRequestContext*>(context)->snapshot;
  return true;
}

[[nodiscard]] history::TrendHistoryStatus history_bucket(
    void* const context, const history::TrendHistorySnapshot& snapshot, const std::size_t offset,
    history::TrendBucket& output) noexcept {
  return read_history(*static_cast<HistoryRequestContext*>(context)->state, snapshot, offset,
                      output);
}

}  // namespace

[[nodiscard]] esp_err_t station_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  // ESP-IDF's synchronous server dispatches registered handlers on its one server task. The
  // shared request copy is therefore bounded static work storage, not per-connection state.
  StationCopyAvailability availability{};
  if (!copy_station(state, state.snapshots->request_station, availability)) {
    return send_temporarily_unavailable(request);
  }
  const std::uint64_t generation =
      availability.station ? state.snapshots->request_station.generation : 0U;
  const WebEntityTag entity = station_entity_tag(state.boot_id, generation);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const WebStatusApiStatus status =
      stream_station_json(availability.station ? &state.snapshots->request_station : nullptr,
                          monotonic_ms(), {.context = &response, .write = BufferedResponse::write});
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t assessment_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  StationCopyAvailability availability{};
  if (!copy_station(state, state.snapshots->request_station, availability)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_assessment_diagnostics_json(
      availability.station ? &state.snapshots->request_station.attention : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t history_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  HistoryRequest history_request{};
  const std::size_t query_length = httpd_req_get_url_query_len(request);
  if (query_length != 0U) {
    if (query_length >= kMaximumHistoryQueryBytes) {
      return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
    }
    std::array<char, kMaximumHistoryQueryBytes> query{};
    if (httpd_req_get_url_query_str(request, query.data(), query.size()) != ESP_OK ||
        !parse_history_query({query.data(), query_length}, history_request)) {
      return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
    }
  }
  HistoryRequestContext context{.state = &state};
  if (!capture_history(state, context.snapshot) ||
      !copy_system_time(state, state.snapshots->request_system_time)) {
    return send_temporarily_unavailable(request);
  }
  const auto& wall_time = state.snapshots->request_system_time;
  const WebEntityTag entity =
      history_entity_tag(state.boot_id, context.snapshot, history_request, wall_time);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const WebStatusApiStatus status = stream_history_json(
      {.context = &context, .snapshot = history_snapshot, .read_bucket = history_bucket},
      &wall_time, {.context = &response, .write = BufferedResponse::write}, history_request);
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t configuration_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_configuration(state, state.request_configuration, available) ||
      state.configuration_registry == nullptr) {
    return send_temporarily_unavailable(request);
  }
  const std::uint64_t generation = available ? state.request_configuration.generation : 0U;
  const WebEntityTag entity = configuration_entity_tag(generation);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebConfigurationApiStatus status = stream_configuration_json(
      *state.configuration_registry, available ? &state.request_configuration : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebConfigurationApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t configuration_mutation_operation_handler(
    httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_configuration_mutation = state.configuration_mutation_mailbox.snapshot();
  give(state.configuration_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_configuration_mutation_operation_json(
      state.request_configuration_mutation, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t network_configuration_operation_handler(
    httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.network_configuration_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_network_configuration = state.network_configuration_mailbox.snapshot();
  const network::StationMdnsName mdns_name = state.network_names.mdns_name;
  give(state.network_configuration_mutex);

  network::OptionalIpv4Address address{};
  auto& network_snapshot = state.snapshots->request_network;
  if (state.request_network_configuration.state == NetworkConfigurationSubmissionState::succeeded &&
      copy_network(state, network_snapshot) &&
      network_snapshot.runtime.station_state == network::NetworkStationState::connected &&
      !network_snapshot.candidate_active) {
    address = network_snapshot.station_ipv4;
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_network_configuration_operation_json(
      state.request_network_configuration, mdns_name.view(), address,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t system_health_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_system_health(state, state.snapshots->request_system_health)) {
    return send_temporarily_unavailable(request);
  }
  const WebEntityTag entity =
      system_health_entity_tag(state.boot_id, state.snapshots->request_system_health.revision);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_system_health_json(state.snapshots->request_system_health, monotonic_ms(),
                                {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t platform_diagnostics_handler(httpd_req_t* const request) noexcept {
  core::PlatformDiagnosticsSnapshot snapshot{};
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!platform::capture_platform_diagnostics(kWebTaskStackBytes, snapshot) ||
      !copy_runtime_task_diagnostics(state)) {
    return send_temporarily_unavailable(request);
  }
  snapshot.station_loop = state.snapshots->request_station_loop;
  snapshot.weather_worker = state.snapshots->request_weather_worker;
  snapshot.mqtt_worker = state.snapshots->request_mqtt_worker;
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_platform_diagnostics_json(snapshot, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t system_time_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_system_time(state, state.snapshots->request_system_time)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_system_time_json(
      state.snapshots->request_system_time, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t weather_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_weather(state, state.snapshots->request_weather)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_weather_json(
      state.snapshots->request_weather, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t mqtt_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_mqtt(state, state.snapshots->request_mqtt)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_mqtt_diagnostics_json(
      state.snapshots->request_mqtt, monotonic_ms(), {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t ambient_light_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  core::AmbientLightSnapshot snapshot{};
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  snapshot = state.snapshots->latest_light;
  give(state.system_health_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  if (stream_ambient_light_json(snapshot, monotonic_ms(),
                                {.context = request, .write = response_chunk}) !=
      WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t network_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_network(state, state.snapshots->request_network)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_network_diagnostics_json(state.snapshots->request_network, monotonic_ms(),
                                      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t time_zone_catalog_handler(httpd_req_t* const request) noexcept {
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_time_zone_catalog_json({.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t driver_input_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_driver_input_diagnostics(state, state.snapshots->request_driver_input_diagnostics,
                                     available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_driver_input_diagnostics_json(
      available ? &state.snapshots->request_driver_input_diagnostics : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t inventory_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_inventory_diagnostics(state, state.snapshots->request_inventory_diagnostics,
                                  available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_inventory_diagnostics_json(
      available ? &state.snapshots->request_inventory_diagnostics : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t inventory_control_operation_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.inventory_control_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_inventory_control = state.inventory_control_mailbox.snapshot();
  give(state.inventory_control_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_inventory_control_operation_json(
      state.request_inventory_control, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t maintenance_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  MaintenanceCopyAvailability available{};
  if (!copy_maintenance_diagnostics(state, state.snapshots->request_maintenance_diagnostics,
                                    state.snapshots->request_station, state.request_maintenance,
                                    available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_maintenance_diagnostics_json(
      available.diagnostics ? &state.snapshots->request_maintenance_diagnostics : nullptr,
      available.station ? &state.snapshots->request_station : nullptr, state.request_maintenance,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t diagnostics_overview_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  auto& snapshots = *state.snapshots;
  MaintenanceCopyAvailability available{};
  const bool maintenance =
      copy_maintenance_diagnostics(state, snapshots.request_maintenance_diagnostics,
                                   snapshots.request_station, state.request_maintenance, available);
  DiagnosticsOverview overview{
      .station_copied_ms = available.station_copied_ms,
      .runtime_copied_ms = std::nullopt,
      .station = available.station ? &snapshots.request_station : nullptr,
      .maintenance = available.diagnostics ? &snapshots.request_maintenance_diagnostics : nullptr,
      .maintenance_submission = maintenance ? &state.request_maintenance : nullptr,
  };
  core::AmbientLightSnapshot light{};
  if (take(state.system_health_mutex, kRequestLockWaitTicks)) {
    snapshots.request_network = snapshots.latest_network;
    snapshots.request_mqtt = snapshots.latest_mqtt;
    snapshots.request_system_time = snapshots.latest_system_time;
    light = snapshots.latest_light;
    overview.runtime_copied_ms = monotonic_ms();
    give(state.system_health_mutex);
    overview.network = &snapshots.request_network;
    overview.mqtt = &snapshots.request_mqtt;
    overview.light = &light;
    overview.time = &snapshots.request_system_time;
  }
  if (!overview.station_copied_ms.has_value() && !overview.runtime_copied_ms.has_value()) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const auto status = stream_diagnostics_overview_json(
      overview, {.context = &response, .write = BufferedResponse::write});
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t manual_time_operation_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.manual_time_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_manual_time = state.manual_time_mailbox.snapshot();
  give(state.manual_time_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_manual_time_operation_json(
      state.request_manual_time, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t significant_events_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  SignificantEventRequestContext context{.state = &state};
  if (!capture_significant_events(state, context.snapshot)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_significant_events_json({.context = &context,
                                      .snapshot = significant_events_snapshot_callback,
                                      .read = significant_events_read_callback},
                                     {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

}  // namespace enenra::web::http_detail
