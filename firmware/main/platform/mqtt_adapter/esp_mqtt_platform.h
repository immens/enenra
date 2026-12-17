#pragma once

/// @file
/// @brief Private ESP-MQTT implementation of the bounded telemetry platform seam.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "enenra/core/platform_diagnostics.h"
#include "enenra/mqtt/mqtt_telemetry.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mqtt_client.h"

namespace enenra::station {

class EspMqttPlatform final : public mqtt::IMqttPlatform {
 public:
  explicit EspMqttPlatform(mqtt::MqttPayloadStorage& transport_payload) noexcept
      : transport_payload_(&transport_payload) {}
  /// Lifetime worker; initialize once during station startup, never create recurring tasks per
  /// reconnect.
  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] core::RecurringTaskDiagnosticsSnapshot diagnostics() const noexcept;

  [[nodiscard]] mqtt::PlatformResult start(
      const mqtt::ConnectionParameters& parameters) noexcept override;
  [[nodiscard]] mqtt::PlatformResult stop(bool graceful) noexcept override;
  [[nodiscard]] mqtt::PlatformResult publish_online() noexcept override;
  [[nodiscard]] mqtt::PlatformResult publish_state(std::string_view payload) noexcept override;
  [[nodiscard]] bool poll_event(mqtt::PlatformEvent& event) noexcept override;

 private:
  struct Control {
    mqtt::BrokerHost broker_host{};
    mqtt::Username username{};
    mqtt::Password password{};
    core::BoundedText<19> client_id{};
    core::BoundedText<32> state_topic{};
    core::BoundedText<39> availability_topic{};
    std::uint32_t generation{};
    std::uint32_t reconnect_timeout_ms{};
    std::uint16_t broker_port{};
    std::uint16_t keep_alive_seconds{};
    bool enabled{};
    bool graceful{};
  };
  struct Event {
    mqtt::PlatformEvent value{};
    std::uint32_t generation{};
  };
  static void worker_entry(void* argument) noexcept;
  void worker_loop() noexcept;
  void post_control(Control& command) noexcept;
  [[nodiscard]] bool take_control(Control& command) noexcept;
  void apply_control(Control& next) noexcept;
  void publish_pending() noexcept;
  [[nodiscard]] mqtt::PlatformResult worker_start() noexcept;
  [[nodiscard]] bool worker_stop(bool graceful) noexcept;
  struct AckWait {
    int message_id;
    std::uint32_t timeout_ms;
  };
  [[nodiscard]] bool wait_ack(AckWait wait) noexcept;
  [[nodiscard]] bool abort_transport() noexcept;
  static void event_handler(void* argument, esp_event_base_t event_base, std::int32_t event_id,
                            void* event_data) noexcept;
  void enqueue_event(mqtt::PlatformEvent event) noexcept;
  void clear_client() noexcept;

  static constexpr std::size_t kEventCapacity = 8U;
  static constexpr std::uint64_t kOutboxLimitBytes = 20ULL * 1024U;
  static constexpr std::uint32_t kWorkerStackBytes = 6'144U;
  static constexpr int kAbortAck = -100;

  Control control_{};  // Worker-only, SDK configuration borrows these strings during start.
  mqtt::MqttPayloadStorage* transport_payload_{};
  std::array<Event, kEventCapacity> events_{};
  portMUX_TYPE event_lock_ = portMUX_INITIALIZER_UNLOCKED;
  std::size_t event_head_{};
  std::size_t event_size_{};
  esp_mqtt_client_handle_t client_{};
  esp_transport_handle_t transport_{};
  StaticTask_t task_storage_{};
  std::array<StackType_t, kWorkerStackBytes> task_stack_{};
  // A generation of zero denotes an empty slot. Receive and erase under the same lock.
  Control pending_control_{};
  portMUX_TYPE control_lock_ = portMUX_INITIALIZER_UNLOCKED;
  StaticQueue_t ack_queue_storage_{};
  std::array<std::uint8_t, sizeof(int) * kEventCapacity> ack_storage_{};
  QueueHandle_t ack_queue_{};
  TaskHandle_t task_{};
  std::atomic<std::uint32_t> generation_;
  std::atomic<std::uint32_t> online_generation_;
  std::atomic<std::uint32_t> payload_generation_;
  std::atomic<bool> payload_busy_;
  std::atomic<std::uint32_t> minimum_free_stack_bytes_{kWorkerStackBytes};
  std::atomic<std::uint8_t> observed_core_;
  std::atomic<std::uint8_t> effective_priority_{4U};
  std::atomic<bool> diagnostics_available_;
  std::uint32_t stop_failure_detail_{};
  bool client_started_{};
  bool abort_requested_{};
  std::atomic<bool> abort_completed_;
  std::atomic<bool> session_usable_;
};

}  // namespace enenra::station
