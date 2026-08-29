#pragma once

/// @file
/// @brief Fixed-capacity volatile history of significant diagnostic events.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/sensor_driver.h"

namespace enenra::core {

inline constexpr std::size_t kSignificantEventCapacity = 32U;

enum class SignificantEventCategory : std::uint8_t {
  lifecycle,
  inventory,
  source_selection,
  maintenance,
  recovery,
};

enum class SignificantEventSeverity : std::uint8_t {
  info,
  warning,
  error,
};

enum class SignificantEventKind : std::uint8_t {
  none,
  sensor_state_changed,
  sensor_failed,
  sensor_device_fault,
  inventory_enrolled,
  inventory_reconciled,
  inventory_device_unavailable,
  source_selected,
  source_fallback,
  source_restored,
  source_unavailable,
  maintenance_accepted,
  maintenance_running,
  maintenance_succeeded,
  maintenance_failed,
  maintenance_unavailable,
  recovery_started,
  recovery_succeeded,
  recovery_failed,
};

/// One self-contained typed record. Fields unused by a given kind retain their default values.
/// Source events use subject/related/preferred for current/previous/preferred instance IDs;
/// lifecycle and maintenance events use subject for the owning device instance.
struct SignificantEvent {
  std::uint64_t sequence{};
  MonotonicTimeMs timestamp_ms{};
  std::uint64_t subject_instance_id{};
  std::uint64_t related_instance_id{};
  std::uint64_t preferred_instance_id{};
  OperationError error{};
  std::uint16_t accepted_count{};
  std::uint16_t found_count{};
  std::uint16_t missing_count{};
  std::uint16_t replaced_count{};
  SignificantEventKind kind{SignificantEventKind::none};
  CapabilityId capability{CapabilityId::count};
  DriverState previous_driver_state{DriverState::unavailable};
  DriverState current_driver_state{DriverState::unavailable};
  MaintenanceOperation maintenance_operation{MaintenanceOperation::none};
};

static_assert(sizeof(SignificantEvent) <= 64U,
              "A significant diagnostic event exceeded its fixed 64-byte budget");

struct SignificantEventRingSnapshot {
  std::uint64_t revision{};
  std::uint64_t overwritten_count{};
  std::size_t count{};
};

enum class SignificantEventRingStatus : std::uint8_t {
  ok,
  invalid_event,
  out_of_range,
  snapshot_expired,
};

/// Station-owned O(1) ring. It is intentionally not internally synchronized; a target adapter
/// shall serialize cross-task append/snapshot/read calls without retaining a lock during I/O.
class SignificantEventRing final {
 public:
  [[nodiscard]] SignificantEventRingStatus append(SignificantEvent event) noexcept;
  [[nodiscard]] SignificantEventRingSnapshot snapshot() const noexcept;
  [[nodiscard]] SignificantEventRingStatus read(const SignificantEventRingSnapshot& snapshot,
                                                std::size_t chronological_offset,
                                                SignificantEvent& output) const noexcept;

 private:
  std::array<SignificantEvent, kSignificantEventCapacity> events_{};
  std::uint64_t revision_{};
  std::uint64_t next_sequence_{1U};
  std::uint64_t overwritten_count_{};
  std::size_t write_index_{};
  std::size_t count_{};
};

[[nodiscard]] SignificantEventCategory significant_event_category(
    SignificantEventKind kind) noexcept;
[[nodiscard]] SignificantEventSeverity significant_event_severity(
    const SignificantEvent& event) noexcept;
[[nodiscard]] std::string_view to_string(SignificantEventCategory category) noexcept;
[[nodiscard]] std::string_view to_string(SignificantEventSeverity severity) noexcept;
[[nodiscard]] std::string_view to_string(SignificantEventKind kind) noexcept;

}  // namespace enenra::core
