#pragma once

/// @file
/// @brief Bounded complete-StationModel MQTT projection and publication state machine.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/station_model.h"
#include "enenra/mqtt/mqtt_configuration.h"

namespace enenra::mqtt {

inline constexpr std::size_t kStatePayloadCapacity = 12U * 1024U;
inline constexpr core::MonotonicTimeMs kMaterialTransitionCoalescingMs = 5'000U;
inline constexpr core::MonotonicTimeMs kConnectionRetryMs = 10'000U;
inline constexpr std::uint16_t kKeepAliveSeconds = 60U;

struct MqttPayloadStorage {
  std::array<char, kStatePayloadCapacity> bytes{};
  std::size_t size{};

  [[nodiscard]] std::string_view view() const noexcept { return {bytes.data(), size}; }
};

struct DeviceIdentity {
  core::BoundedText<12> device_id{};
  core::BoundedText<19> client_id{};
  core::BoundedText<32> state_topic{};
  core::BoundedText<39> availability_topic{};
};

[[nodiscard]] bool make_device_identity(std::span<const std::uint8_t, 6> station_mac,
                                        DeviceIdentity& output) noexcept;

struct WallTime {
  std::int64_t unix_seconds{};
  bool valid{};
};

enum class EncodeStatus : std::uint8_t {
  ok,
  invalid_argument,
  capacity_exceeded,
};

[[nodiscard]] EncodeStatus encode_state_json(const core::StationSnapshot& snapshot,
                                             const DeviceIdentity& identity,
                                             core::MonotonicTimeMs now_ms, WallTime wall_time,
                                             MqttPayloadStorage& output) noexcept;

struct ConnectionParameters {
  std::string_view broker_host;
  std::string_view username;
  std::string_view password;
  std::string_view client_id;
  std::string_view state_topic;
  std::string_view availability_topic;
  std::uint16_t broker_port{};
  std::uint16_t keep_alive_seconds{kKeepAliveSeconds};
  std::uint32_t reconnect_timeout_ms{static_cast<std::uint32_t>(kConnectionRetryMs)};
};

enum class PlatformStatus : std::uint8_t {
  ok,
  pending,
  busy,
  invalid_configuration,
  unavailable,
  command_failed,
};

struct PlatformResult {
  PlatformStatus status{PlatformStatus::ok};
  std::uint32_t detail{};

  [[nodiscard]] bool succeeded() const noexcept { return status == PlatformStatus::ok; }
};

enum class PlatformEventId : std::uint8_t {
  connected,
  disconnected,
  error,
  state_published,
  stop_failed,
};

struct PlatformEvent {
  PlatformEventId id{PlatformEventId::error};
  std::uint32_t detail{};
};

/// Nonblocking target seam: calls hand off bounded work, never wait for network/client locks.
/// start() copies all borrowed parameters. stop() invalidates events from the old session.
class IMqttPlatform {
 public:
  virtual ~IMqttPlatform() = default;
  [[nodiscard]] virtual PlatformResult start(const ConnectionParameters& parameters) noexcept = 0;
  /// A graceful stop attempts retained `offline`; an ungraceful stop leaves Will handling to
  /// broker.
  [[nodiscard]] virtual PlatformResult stop(bool graceful) noexcept = 0;
  [[nodiscard]] virtual PlatformResult publish_online() noexcept = 0;
  /// Copies payload before returning pending; completion arrives as state_published/error.
  /// busy accepts nothing. ok is synchronous completion, primarily for host implementations.
  [[nodiscard]] virtual PlatformResult publish_state(std::string_view payload) noexcept = 0;
  [[nodiscard]] virtual bool poll_event(PlatformEvent& event) noexcept = 0;
};

enum class PublisherState : std::uint8_t {
  disabled,
  waiting_for_network,
  waiting_for_time,
  connecting,
  connected,
  fault,
};

struct PublisherDiagnostics {
  PublisherState state{PublisherState::disabled};
  PlatformStatus last_error{PlatformStatus::ok};
  std::uint32_t last_error_detail{};
  std::uint64_t last_published_generation{};
  core::MonotonicTimeMs last_publish_ms{};
  std::uint32_t connection_count{};
  std::uint32_t disconnect_count{};
  std::uint32_t publication_failure_count{};
  bool enabled{};
  bool session_usable{};
};

class MqttTelemetry final {
 public:
  MqttTelemetry(IMqttPlatform& platform, MqttPayloadStorage& payload_storage,
                DeviceIdentity identity) noexcept
      : platform_(&platform), payload_storage_(&payload_storage), identity_(identity) {
    identity_valid_ =
        identity_.device_id.view().size() == 12U && !identity_.client_id.view().empty() &&
        !identity_.state_topic.view().empty() && !identity_.availability_topic.view().empty();
  }

  [[nodiscard]] bool set_device_identity(DeviceIdentity identity) noexcept;
  [[nodiscard]] bool apply_configuration(const MqttConfiguration& configuration,
                                         core::MonotonicTimeMs now_ms) noexcept;
  void service(const core::StationSnapshot* snapshot, bool network_available,
               core::MonotonicTimeMs now_ms, WallTime wall_time) noexcept;
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept;
  [[nodiscard]] const PublisherDiagnostics& diagnostics() const noexcept { return diagnostics_; }

 private:
  struct MetricMaterial {
    std::uint64_t source{};
    core::MetricQuality quality{core::MetricQuality::unavailable};
    core::QualityReason reason{core::QualityReason::input_unavailable};
    bool present{};
    bool has_value{};

    friend bool operator==(const MetricMaterial&, const MetricMaterial&) noexcept = default;
  };

  struct DeviceMaterial {
    std::uint64_t instance{};
    core::DriverState state{core::DriverState::unavailable};
    core::OperationError error{};
    bool present{};
  };

  struct MaterialState {
    std::array<MetricMaterial, core::kMaximumStationCanonicalMetrics> metrics{};
    std::array<DeviceMaterial, core::kAcceptedInventoryCapacity> devices{};
    core::ConditionResult room{};
    core::FactorId factor{core::FactorId::none};
    core::ActionId action{core::ActionId::none};
  };

  [[nodiscard]] static MaterialState material_state(const core::StationSnapshot& snapshot) noexcept;
  [[nodiscard]] static bool same_material(const MaterialState& left,
                                          const MaterialState& right) noexcept;
  void wait_for_prerequisite(bool network_available, core::MonotonicTimeMs now_ms) noexcept;
  void process_events(core::MonotonicTimeMs now_ms) noexcept;
  void record_failure(PlatformResult result) noexcept;
  void complete_publication(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool start(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool publish(const core::StationSnapshot& snapshot, core::MonotonicTimeMs now_ms,
                             WallTime wall_time, const MaterialState& material) noexcept;

  static constexpr core::MonotonicTimeMs kNoDeadline =
      std::numeric_limits<core::MonotonicTimeMs>::max();

  IMqttPlatform* platform_{};
  MqttPayloadStorage* payload_storage_{};
  DeviceIdentity identity_{};
  MqttConfiguration configuration_{};
  MaterialState last_published_material_{};
  MaterialState pending_material_{};
  std::uint64_t pending_generation_{};
  PublisherDiagnostics diagnostics_{};
  core::MonotonicTimeMs next_publish_ms_{kNoDeadline};
  core::MonotonicTimeMs transition_publish_ms_{kNoDeadline};
  core::MonotonicTimeMs retry_ms_{};
  bool configuration_applied_{};
  bool identity_valid_{};
  bool started_{};
  bool immediate_publish_{};
  bool online_pending_{};
  bool last_material_valid_{};
  bool publication_pending_{};
};

[[nodiscard]] std::string_view to_string(PublisherState state) noexcept;
[[nodiscard]] std::string_view to_string(PlatformStatus status) noexcept;

}  // namespace enenra::mqtt
