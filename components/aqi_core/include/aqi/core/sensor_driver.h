#pragma once

/// @file
/// @brief Allocation-free sensor provider, driver, and I2C service contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "aqi/core/metric.h"

namespace aqi::core {

enum class IoStatus : std::uint8_t {
  ok,
  nack,
  timeout,
  bus_error,
};

class II2cBus {
 public:
  virtual ~II2cBus() = default;
  /// Performs one bounded transaction; buffers remain owned by the caller.
  [[nodiscard]] virtual IoStatus write(std::uint8_t address,
                                       std::span<const std::uint8_t> bytes) noexcept = 0;
  [[nodiscard]] virtual IoStatus read(std::uint8_t address,
                                      std::span<std::uint8_t> bytes) noexcept = 0;
  /// Performs an atomic register/command write followed by a repeated-start
  /// read. Both caller-owned spans must remain valid for the complete call.
  [[nodiscard]] virtual IoStatus write_read(std::uint8_t address,
                                            std::span<const std::uint8_t> write_bytes,
                                            std::span<std::uint8_t> read_bytes) noexcept = 0;
};

enum class OperationStatus : std::uint8_t {
  ok,
  pending,
  not_ready,
  no_match,
  nack,
  timeout,
  bus_error,
  invalid_response,
  configuration_mismatch,
  invalid_state,
  unsupported,
  capacity_exceeded,
};

inline constexpr std::uint8_t kDriverInputContractVersion = 1;

enum class DriverInputPurpose : std::uint8_t {
  runtime_compensation,
  calibration_reference,
};

enum class DriverInputRequirement : std::uint8_t {
  optional,
  required,
};

enum class DriverInputQualityPolicy : std::uint8_t {
  valid_only,
  valid_or_degraded,
};

enum class DriverInputState : std::uint8_t {
  missing,
  pending,
  active,
  stale,
  rejected,
  apply_failed,
};

/// Declares one source-independent input accepted by a driver.
/// Version 1 supports scalar float capabilities, which covers the accepted PoC
/// runtime-compensation paths. Descriptor storage remains driver-owned.
struct DriverInputDescriptor {
  std::uint8_t contract_version{kDriverInputContractVersion};
  CapabilityId capability{CapabilityId::carbon_dioxide};
  DriverInputPurpose purpose{DriverInputPurpose::runtime_compensation};
  DriverInputRequirement requirement{DriverInputRequirement::optional};
  DriverInputQualityPolicy quality_policy{DriverInputQualityPolicy::valid_only};
  MonotonicTimeMs maximum_age_ms{};
  MonotonicTimeMs minimum_application_interval_ms{};
  float minimum_value{};
  float maximum_value{};
};

/// One bounded observation delivered by common orchestration. The metric is
/// populated for pending, active-candidate, stale, and rejected observations;
/// missing observations carry the default metric value with has_value=false.
struct DriverInputUpdate {
  std::uint8_t contract_version{kDriverInputContractVersion};
  CapabilityId capability{CapabilityId::carbon_dioxide};
  DriverInputState state{DriverInputState::missing};
  Metric metric{};
};

struct DriverInputResult {
  OperationStatus status{OperationStatus::ok};
  DriverInputState state{DriverInputState::missing};
  MonotonicTimeMs next_action_ms{};
};

struct DriverInputDiagnostic {
  CapabilityId capability{CapabilityId::carbon_dioxide};
  DriverInputState state{DriverInputState::missing};
  OperationStatus last_status{OperationStatus::ok};
  MonotonicTimeMs last_observed_ms{};
  MonotonicTimeMs last_applied_ms{};
  MetricProvenance last_applied_provenance{};
  bool has_last_applied{};
};

enum class DiagnosticEventId : std::uint8_t {
  none,
  identified,
  measurement_accepted,
  acquisition_error,
  recovery_started,
  recovery_succeeded,
  recovery_failed,
  driver_failed,
  shutdown,
};

struct DiagnosticEvent {
  MonotonicTimeMs timestamp_ms{};
  DiagnosticEventId id{DiagnosticEventId::none};
  OperationStatus status{OperationStatus::ok};
  std::uint32_t detail{};
};

struct DriverOperationResult {
  OperationStatus status{OperationStatus::ok};
  MonotonicTimeMs next_action_ms{};
  std::span<const Metric> metrics{static_cast<const Metric*>(nullptr), 0U};
  BoundedVector<DiagnosticEvent, 2> events{};
};

struct DriverTimingProfile {
  static constexpr std::size_t kMaximumRecoverySteps = 4;

  MonotonicTimeMs readiness_poll_ms{};
  MonotonicTimeMs expected_update_ms{};
  MonotonicTimeMs warmup_ms{};
  std::array<MonotonicTimeMs, kMaximumRecoverySteps> recovery_delays_ms{};
  std::uint8_t recovery_delay_count{};
  std::uint8_t consecutive_errors_before_recovery{};
  MonotonicTimeMs failed_reprobe_ms{};
};

struct DriverDiagnosticSnapshot {
  DriverState state{DriverState::detected};
  MonotonicTimeMs last_success_ms{};
  OperationStatus last_error{OperationStatus::ok};
  std::uint32_t consecutive_errors{};
  std::uint8_t recovery_cycle{};
  bool automatic_self_calibration_enabled{};
};

enum class MaintenanceOperation : std::uint8_t {
  forced_recalibration,
  set_temperature_offset,
  set_altitude,
  set_automatic_self_calibration,
};

struct ProbeEndpoint {
  std::uint8_t bus_id{};
  std::uint8_t address{};
};

enum class ProbeState : std::uint8_t {
  idle,
  pending,
  matched,
  no_match,
  failed,
};

struct ProbeResult {
  ProbeState state{ProbeState::idle};
  OperationStatus status{OperationStatus::pending};
  MonotonicTimeMs next_action_ms{};
  DriverIdentity identity{};
  bool automatic_self_calibration_enabled{};
};

class ISensorDriver {
 public:
  virtual ~ISensorDriver() = default;
  /// Returned descriptors and views remain valid for the lifetime of the driver.
  [[nodiscard]] virtual const DriverIdentity& identity() const noexcept = 0;
  [[nodiscard]] virtual std::span<const SourceCapabilityDescriptor> capabilities()
      const noexcept = 0;
  [[nodiscard]] virtual const DriverTimingProfile& timing_profile() const noexcept = 0;
  [[nodiscard]] virtual std::span<const DriverInputDescriptor> input_descriptors()
      const noexcept = 0;
  [[nodiscard]] virtual DriverInputResult update_input(const DriverInputUpdate& update,
                                                       MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual std::span<const DriverInputDiagnostic> input_diagnostics()
      const noexcept = 0;
  [[nodiscard]] virtual DriverState state() const noexcept = 0;
  [[nodiscard]] virtual DriverOperationResult start(MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual DriverOperationResult service(MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual DriverDiagnosticSnapshot diagnostics() const noexcept = 0;
  [[nodiscard]] virtual std::span<const MaintenanceOperation> maintenance_operations()
      const noexcept = 0;
  [[nodiscard]] virtual OperationStatus maintain(MaintenanceOperation operation,
                                                 MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual DriverOperationResult shutdown(MonotonicTimeMs now_ms) noexcept = 0;
};

class ISensorDriverProvider {
 public:
  virtual ~ISensorDriverProvider() = default;
  /// Returned endpoint storage remains valid for the lifetime of the provider.
  [[nodiscard]] virtual std::span<const ProbeEndpoint> endpoints() const noexcept = 0;
  [[nodiscard]] virtual ProbeResult begin_probe(ProbeEndpoint endpoint,
                                                MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual ProbeResult step_probe(II2cBus& bus, MonotonicTimeMs now_ms) noexcept = 0;
  // The provider owns the returned instance. Its address remains stable until
  // reset() or the provider is destroyed; at most one instance is supported by
  // the PoC profile.
  [[nodiscard]] virtual ISensorDriver* create(II2cBus& bus) noexcept = 0;
  virtual void reset() noexcept = 0;
};

[[nodiscard]] OperationStatus map_io_status(IoStatus status) noexcept;

}  // namespace aqi::core
