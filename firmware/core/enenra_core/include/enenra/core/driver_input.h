#pragma once

/// @file
/// @brief Fixed-capacity driver-input dependency graph and dispatcher.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

namespace enenra::core {

enum class DriverInputGraphStatus : std::uint8_t {
  ok,
  sealed,
  duplicate_driver,
  capacity_exceeded,
  invalid_descriptor,
  duplicate_input,
  missing_required_producer,
  self_dependency,
  cycle,
  not_built,
};

struct DriverInputGraphResult {
  DriverInputGraphStatus status{DriverInputGraphStatus::ok};
  CapabilityId capability{CapabilityId::carbon_dioxide};
  std::uint64_t driver_instance_id{};
};

struct DriverInputDispatchResult {
  DriverInputGraphStatus status{DriverInputGraphStatus::ok};
  MonotonicTimeMs next_action_ms{};
  std::uint16_t applied_count{};
  std::uint16_t unchanged_count{};
  std::uint16_t staged_count{};
  std::uint16_t pending_count{};
  std::uint16_t rejected_count{};
  std::uint16_t failed_count{};
  bool has_next_action{};
};

struct DriverInputDiagnosticRecord {
  DriverIdentity target{};
  DriverInputDescriptor descriptor{};
  DriverInputDiagnostic diagnostic{};
};

/// One self-contained station-task copy of every declared input in the configured profile.
/// Driver identity string views refer only to driver-owned static strings and remain valid for
/// the complete statically composed runtime lifetime.
struct DriverInputDiagnosticsSnapshot {
  MonotonicTimeMs captured_ms{};
  BoundedVector<DriverInputDiagnosticRecord, kDriverInputCapacity> inputs{};
};

enum class DriverInputDiagnosticsStatus : std::uint8_t {
  ok,
  not_built,
  inconsistent_driver_contract,
  capacity_exceeded,
};

static_assert(sizeof(DriverInputDiagnosticRecord) <= 256U,
              "One driver-input diagnostic record exceeded its fixed budget");
static_assert(sizeof(DriverInputDiagnosticsSnapshot) <= (kDriverInputCapacity * 256U) + 24U,
              "Driver-input diagnostics must scale only with the configured input capacity");

/// Owns no drivers or metrics. Registered driver storage and descriptor views
/// must remain valid until clear(). Registration and build happen only during
/// startup discovery or a controlled rescan; dispatch is allocation-free.
class DriverInputGraph final {
 public:
  [[nodiscard]] DriverInputGraphStatus register_driver(ISensorDriver& driver) noexcept;
  [[nodiscard]] DriverInputGraphStatus register_external_producer(CapabilityId capability) noexcept;
  [[nodiscard]] DriverInputGraphResult build() noexcept;
  [[nodiscard]] DriverInputDispatchResult dispatch(std::span<const Metric> metrics,
                                                   MonotonicTimeMs now_ms) noexcept;
  /// Copies current driver-owned input diagnostics without retaining a live driver view.
  [[nodiscard]] DriverInputDiagnosticsStatus diagnostics_snapshot(
      MonotonicTimeMs now_ms, DriverInputDiagnosticsSnapshot& output) const noexcept;

  [[nodiscard]] std::span<ISensorDriver* const> ordered_drivers() const noexcept;
  [[nodiscard]] std::size_t binding_count() const noexcept;
  [[nodiscard]] bool built() const noexcept;
  void clear() noexcept;

 private:
  struct Binding {
    ISensorDriver* driver{};
    DriverInputDescriptor descriptor{};
    Metric pending_metric{};
    Metric last_observed_metric{};
    MonotonicTimeMs last_dispatch_ms{};
    MonotonicTimeMs retry_not_before_ms{};
    DriverState last_driver_state{DriverState::unavailable};
    DriverInputState last_notified_state{DriverInputState::missing};
    bool has_pending{};
    bool has_last_observed{};
    bool has_last_dispatch{};
    bool has_driver_state{};
    bool has_notified_state{};
  };

  struct MetricCandidate {
    const Metric* metric{};
    std::size_t matching_count{};
  };

  using EdgeMatrix = std::array<std::array<bool, kSensorDriverCapacity>, kSensorDriverCapacity>;
  using DriverCounts = std::array<std::size_t, kSensorDriverCapacity>;
  using DriverFlags = std::array<bool, kSensorDriverCapacity>;

  [[nodiscard]] DriverInputGraphResult validate_driver(std::size_t driver_index) const noexcept;
  [[nodiscard]] bool has_producer(CapabilityId capability) const noexcept;
  [[nodiscard]] bool driver_produces(std::size_t driver_index,
                                     CapabilityId capability) const noexcept;
  [[nodiscard]] DriverInputGraphResult build_order() noexcept;
  [[nodiscard]] DriverInputGraphResult build_bindings() noexcept;
  [[nodiscard]] static MetricCandidate find_metric(std::span<const Metric> metrics,
                                                   CapabilityId capability) noexcept;
  static void dispatch_binding(Binding& binding, std::span<const Metric> metrics,
                               MonotonicTimeMs now_ms, DriverInputDispatchResult& result) noexcept;
  static void notify_ineligible(Binding& binding, const Metric* metric,
                                DriverInputState observed_state, bool observation_changed,
                                MonotonicTimeMs now_ms, DriverInputDispatchResult& result) noexcept;
  static void apply_pending(Binding& binding, MonotonicTimeMs now_ms,
                            DriverInputDispatchResult& result) noexcept;
  void add_dependency_edges(EdgeMatrix& edges, DriverCounts& indegree) const noexcept;
  [[nodiscard]] std::size_t find_ready_driver(const DriverCounts& indegree,
                                              const DriverFlags& emitted) const noexcept;
  void emit_driver(std::size_t driver_index, const EdgeMatrix& edges, DriverCounts& indegree,
                   DriverFlags& emitted) noexcept;

  std::array<ISensorDriver*, kSensorDriverCapacity> drivers_{};
  std::array<ISensorDriver*, kSensorDriverCapacity> ordered_drivers_{};
  std::array<Binding, kDriverInputCapacity> bindings_{};
  std::array<CapabilityId, kExternalInputProducerCapacity> external_producers_{};
  std::size_t driver_count_{};
  std::size_t ordered_driver_count_{};
  std::size_t binding_count_{};
  std::size_t external_producer_count_{};
  bool built_{};
  bool sealed_{};
};

}  // namespace enenra::core
