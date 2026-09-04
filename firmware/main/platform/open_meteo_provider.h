#pragma once

/// @file
/// @brief Target-private statically isolated ESP-IDF Open-Meteo HTTPS adapter.

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "enenra/core/platform_diagnostics.h"
#include "enenra/weather/open_meteo_codec.h"
#include "esp_http_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace enenra::station {

/// Caller-owned bounded bulk transport storage placed in static PSRAM by the composition root.
struct OpenMeteoProviderStorage {
  weather::ForecastUrl url{};
  std::array<std::uint8_t, weather::kMaximumForecastPayloadBytes> payload{};
};

/// Isolates ESP-IDF DNS/HTTPS/JSON work behind one statically allocated CPU0 worker.
///
/// WeatherService remains the station-task owner of pacing, retry, freshness, and cache state.
/// The station-facing methods only exchange one generation-tagged request/result through static
/// queues. The worker alone owns the ESP-IDF client handle and sleeps indefinitely while idle.
class EspOpenMeteoProvider final : public weather::IWeatherProvider {
 public:
  explicit EspOpenMeteoProvider(OpenMeteoProviderStorage& storage) noexcept : storage_(&storage) {}

  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] bool start(const weather::ForecastRequest& request) noexcept override;
  [[nodiscard]] weather::ProviderPollStatus poll(weather::ProviderResult& output) noexcept override;
  void cancel() noexcept override;
  [[nodiscard]] core::RecurringTaskDiagnosticsSnapshot diagnostics() const noexcept;

 private:
  struct WorkerCommand {
    weather::ForecastRequest request{};
    std::uint32_t generation{};
  };

  struct WorkerResult {
    weather::ProviderResult result{};
    std::uint32_t generation{};
  };

  static_assert(std::is_trivially_copyable_v<WorkerCommand>);
  static_assert(std::is_trivially_copyable_v<WorkerResult>);

  static constexpr std::uint32_t kWorkerStackBytes = 6'144U;
  static constexpr UBaseType_t kWorkerPriority = 4U;
  static constexpr BaseType_t kWorkerCore = 0;
  static constexpr std::uint32_t kRequestDeadlineMs = 15'000U;
  static constexpr int kTransportStepTimeoutMs = 1'000;

  static void worker_entry(void* context) noexcept;
  static esp_err_t event_handler(esp_http_client_event_t* event) noexcept;
  void worker_loop() noexcept;
  void execute(const WorkerCommand& command) noexcept;
  void publish(const WorkerCommand& command, const weather::ProviderResult& result) noexcept;
  void capture_worker_diagnostics() noexcept;
  [[nodiscard]] std::uint32_t active_generation() const noexcept;
  void set_active_generation(std::uint32_t generation) noexcept;
  void capture_header(const esp_http_client_event_t& event) noexcept;
  void capture_data(const char* data, int size) noexcept;
  void complete(esp_err_t status, weather::ProviderResult& result) noexcept;
  void cleanup() noexcept;
  [[nodiscard]] weather::ProviderResultStatus classify_transport_error(
      esp_err_t status, std::uint32_t& detail) noexcept;

  OpenMeteoProviderStorage* storage_{};
  esp_http_client_handle_t client_{};
  StaticTask_t task_storage_{};
  std::array<StackType_t, kWorkerStackBytes> task_stack_{};
  StaticQueue_t command_queue_storage_{};
  StaticQueue_t result_queue_storage_{};
  std::array<std::uint8_t, sizeof(WorkerCommand)> command_storage_{};
  std::array<std::uint8_t, sizeof(WorkerResult)> result_storage_{};
  QueueHandle_t command_queue_{};
  QueueHandle_t result_queue_{};
  TaskHandle_t task_{};
  mutable portMUX_TYPE state_lock_ = portMUX_INITIALIZER_UNLOCKED;
  std::uint32_t active_generation_{};
  std::uint32_t minimum_free_stack_bytes_{kWorkerStackBytes};
  std::uint32_t observed_core_{};
  std::uint32_t effective_priority_{kWorkerPriority};
  std::size_t payload_size_{};
  std::uint32_t retry_after_seconds_{};
  std::uint32_t generation_{};
  bool payload_overflow_{};
  bool initialized_{};
  bool request_active_{};
  bool diagnostics_available_{};
};

}  // namespace enenra::station
