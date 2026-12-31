#pragma once

/// @file
/// @brief Secret-redacted streamed projection of the enabled configuration registry.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/configuration.h"
#include "enenra/network/network_configuration.h"
#include "enenra/web/detail/mutation_slot.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

enum class WebConfigurationApiStatus : std::uint8_t {
  ok,
  invalid_argument,
  invalid_snapshot,
  write_failed,
};

[[nodiscard]] WebEntityTag configuration_entity_tag(std::uint64_t generation) noexcept;

/// A checked read-side copy that never contains credential bytes.
class ConfigurationClientSnapshot final {
 public:
  [[nodiscard]] WebConfigurationApiStatus capture(
      const core::ConfigurationRegistry& registry,
      const core::ConfigurationSnapshot& active) noexcept;
  [[nodiscard]] std::uint64_t generation() const noexcept { return values_.generation; }

 private:
  friend WebConfigurationApiStatus stream_configuration_json(
      const core::ConfigurationRegistry& registry, const ConfigurationClientSnapshot* snapshot,
      JsonChunkSink sink) noexcept;

  core::ConfigurationSnapshot values_{};
  const core::ConfigurationRegistry* registry_{};
};

/// Streams one complete enabled registry and caller-owned stable public snapshot copy.
///
/// A null snapshot produces an explicit startup response. Secret values and defaults are never
/// emitted; only configured/unconfigured state is exposed. Structured settings are decoded by
/// their owning component adapter rather than exposed as internal persisted bytes.
[[nodiscard]] WebConfigurationApiStatus stream_configuration_json(
    const core::ConfigurationRegistry& registry, const ConfigurationClientSnapshot* snapshot,
    JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(WebConfigurationApiStatus status) noexcept;

// The generic PATCH cannot write Wi-Fi settings, which have separate bounded routes.
inline constexpr std::size_t kMaximumConfigurationMutationRequestBytes =
    512U +
    ((core::kConfigurationSettingCapacity - network::kNetworkConfigurationSettingCount) * 128U) +
    ((core::kConfigurationValueCapacity - network::kNetworkConfigurationValueCapacity) * 6U);

struct ConfigurationMutationUpdates {
  core::BoundedVector<core::ConfigurationEntry, core::kConfigurationSettingCapacity> entries{};
  std::array<std::uint8_t, core::kConfigurationValueCapacity> values{};
  std::uint16_t value_size{};

  void clear() noexcept;
  [[nodiscard]] bool append(core::SettingId id, core::SettingValueType type,
                            std::span<const std::uint8_t> value) noexcept;
  [[nodiscard]] std::span<std::uint8_t> writable_value_bytes() noexcept;
  [[nodiscard]] bool commit_decoded_value(core::SettingId id, core::SettingValueType type,
                                          std::size_t size) noexcept;
  [[nodiscard]] std::span<const std::uint8_t> value(
      const core::ConfigurationEntry& entry) const noexcept;
};

enum class ConfigurationMutationParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
  unknown_setting,
  ineligible_setting,
  duplicate_setting,
  invalid_value,
};

struct ParsedConfigurationMutationRequest {
  ConfigurationMutationUpdates updates{};
  std::span<const std::uint8_t> owner_password;
  std::uint64_t expected_revision{};
  std::uint64_t client_request_id{};
};

/// Parses the strict private configuration-mutation schema.
///
/// Enabled live scalar descriptors, the write-only MQTT broker password, owner-projected system
/// coordinates, and the evaluator's complete expert profile are accepted. Network credentials
/// remain separately owned. Every structured value requires an explicit component-owned decoder.
/// The decoded update values are owned by `output`; only the owner-password view borrows from
/// `body`. No configured secret is returned by the complementary read projection.
[[nodiscard]] ConfigurationMutationParseStatus parse_configuration_mutation_request(
    const core::ConfigurationRegistry& registry, std::span<std::uint8_t> body,
    ParsedConfigurationMutationRequest& output) noexcept;

struct ConfigurationMutationSubmissionRequest {
  ConfigurationMutationUpdates updates{};
  std::uint64_t request_id{};
  std::uint64_t expected_revision{};
  std::uint64_t client_request_id{};
};

enum class ConfigurationMutationSubmissionState : std::uint8_t {
  idle,
  queued,
  succeeded,
  failed,
};

enum class ConfigurationMutationStatus : std::uint8_t {
  none,
  applied,
  revision_conflict,
  invalid_update,
  apply_failed,
  persistence_failed_rolled_back,
  persistence_outcome_unknown,
  rollback_failed,
};

enum class ConfigurationMutationSubmitStatus : std::uint8_t {
  accepted,
  busy,
};

struct ConfigurationMutationSubmitResult {
  ConfigurationMutationSubmitStatus status{ConfigurationMutationSubmitStatus::busy};
  std::uint64_t request_id{};
};

struct ConfigurationMutationSubmissionSnapshot {
  ConfigurationMutationSubmissionState state{ConfigurationMutationSubmissionState::idle};
  ConfigurationMutationStatus status{ConfigurationMutationStatus::none};
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::uint64_t expected_revision{};
  std::uint64_t resulting_revision{};
};

struct ConfigurationMutationExecutionResult {
  ConfigurationMutationStatus status{ConfigurationMutationStatus::invalid_update};
  std::uint64_t resulting_revision{};
};

/// Executes one accepted request through the shared service in the caller's owning task.
[[nodiscard]] ConfigurationMutationExecutionResult execute_configuration_mutation(
    core::ConfigurationService& service, const ConfigurationMutationSubmissionRequest& request,
    std::span<core::SettingUpdate> scratch) noexcept;

/// Parse the optional result selector. Zero selects the latest operation.
[[nodiscard]] bool parse_configuration_operation_query(std::string_view query,
                                                       std::uint64_t& client_request_id) noexcept;

/// One pending write, with separate read-only results for concurrent clients.
/// The target adapter supplies synchronization around each call.
class ConfigurationMutationMailbox final {
 public:
  [[nodiscard]] ConfigurationMutationSubmitResult submit(
      const ConfigurationMutationUpdates& updates, std::uint64_t expected_revision,
      std::uint64_t client_request_id) noexcept;
  [[nodiscard]] bool release_to_station(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool cancel_submission(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool take(ConfigurationMutationSubmissionRequest& output) noexcept;
  void publish_result(std::uint64_t request_id, ConfigurationMutationStatus status,
                      std::uint64_t resulting_revision) noexcept;

  [[nodiscard]] const ConfigurationMutationSubmissionSnapshot& snapshot() const noexcept {
    return snapshot_;
  }
  [[nodiscard]] ConfigurationMutationSubmissionSnapshot snapshot(
      std::uint64_t client_request_id) const noexcept;

 private:
  detail::MutationSlot<ConfigurationMutationSubmissionRequest> pending_{};
  ConfigurationMutationSubmissionSnapshot snapshot_{};
  // One result per supported Web connection, including the latest above.
  std::array<ConfigurationMutationSubmissionSnapshot, 5> previous_{};
};

[[nodiscard]] WebStatusApiStatus stream_configuration_mutation_operation_json(
    const ConfigurationMutationSubmissionSnapshot& snapshot, JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(ConfigurationMutationParseStatus status) noexcept;
[[nodiscard]] const char* to_string(ConfigurationMutationSubmissionState state) noexcept;
[[nodiscard]] const char* to_string(ConfigurationMutationStatus status) noexcept;
[[nodiscard]] const char* to_string(ConfigurationMutationSubmitStatus status) noexcept;

}  // namespace enenra::web
