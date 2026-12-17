#pragma once

/// @file
/// @brief Allocation-free sensor provider, driver, and I2C service contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"

namespace enenra::core {

enum class IoStatus : std::uint8_t {
  ok,
  nack,
  invalid_response,  ///< The adapter cannot distinguish a NACK from another transfer failure.
  timeout,
  bus_error,
};

enum class IoOperation : std::uint8_t {
  none,
  probe,
  write,
  read,
  write_read,
};

/// One allocation-free transport result. `detail` is an opaque adapter-native
/// numeric code; portable driver policy must depend only on `status`.
struct IoResult {
  constexpr IoResult() noexcept = default;
  constexpr IoResult(const IoStatus status_value, const std::uint32_t detail_value = 0,
                     const IoOperation operation_value = IoOperation::none) noexcept
      : detail(detail_value), status(status_value), operation(operation_value) {}

  /// Only for bounded identification retries that still require positive model evidence.
  [[nodiscard]] constexpr bool possible_nack() const noexcept {
    return status == IoStatus::nack || status == IoStatus::invalid_response;
  }

  std::uint32_t detail{};
  IoStatus status{IoStatus::ok};
  IoOperation operation{IoOperation::none};
};

static_assert(sizeof(IoResult) <= 8U);

class II2cBus {
 public:
  virtual ~II2cBus() = default;
  /// Upper millisecond boundary after synchronous I/O, in the scheduler clock domain.
  /// Instantaneous test buses can use the dispatch time.
  [[nodiscard]] virtual MonotonicTimeMs completed_ms(MonotonicTimeMs dispatch_ms) const noexcept {
    return dispatch_ms;
  }
  /// Performs one bounded transaction; buffers remain owned by the caller.
  [[nodiscard]] virtual IoResult write(std::uint8_t address,
                                       std::span<const std::uint8_t> bytes) noexcept = 0;
  [[nodiscard]] virtual IoResult read(std::uint8_t address,
                                      std::span<std::uint8_t> bytes) noexcept = 0;
  /// Performs an atomic register/command write followed by a repeated-start
  /// read. Both caller-owned spans must remain valid for the complete call.
  [[nodiscard]] virtual IoResult write_read(std::uint8_t address,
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
  response_size_mismatch,
  checksum_mismatch,
  malformed_response,
  invalid_measurement,
  measurement_not_finite,
  measurement_below_range,
  measurement_above_range,
  inconsistent_measurement,
  accuracy_not_guaranteed,
  configuration_mismatch,
  calibration_rejected,
  device_fault,
  invalid_argument,
  invalid_state,
  busy,
  unsupported,
  capacity_exceeded,
};

enum class OperationContext : std::uint8_t {
  none,
  identity,
  initialization,
  configuration,
  readiness,
  measurement,
  runtime_input,
  maintenance,
  recovery,
  device_status,
  shutdown,
};

struct OperationError {
  OperationStatus status{OperationStatus::ok};
  OperationContext context{OperationContext::none};
  IoOperation operation{IoOperation::none};
  std::uint32_t detail{};
};

static_assert(sizeof(OperationError) <= 8U);

[[nodiscard]] constexpr OperationError operation_error(
    const OperationStatus status, const OperationContext context = OperationContext::none,
    const std::uint32_t detail = 0, const IoOperation operation = IoOperation::none) noexcept {
  return {.status = status, .context = context, .operation = operation, .detail = detail};
}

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

/// Distinguishes cached input from a successful physical device command.
enum class DriverInputApplication : std::uint8_t {
  none,
  applied,
  unchanged,
  staged,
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
  DriverInputApplication application{DriverInputApplication::none};
};

struct DriverInputDiagnostic {
  CapabilityId capability{CapabilityId::carbon_dioxide};
  DriverInputState state{DriverInputState::missing};
  OperationError last_result{};
  MonotonicTimeMs last_observed_ms{};
  MonotonicTimeMs last_applied_ms{};
  MetricProvenance last_applied_provenance{};
  DriverInputApplication last_application{DriverInputApplication::none};
  bool has_last_applied{};
};

enum class DiagnosticEventId : std::uint8_t {
  none,
  identified,
  measurement_accepted,
  measurement_accuracy_not_guaranteed,
  acquisition_error,
  measurement_rejected,
  recovery_started,
  recovery_succeeded,
  recovery_failed,
  driver_failed,
  device_status_read_failed,
  device_fault,
  shutdown,
};

struct DiagnosticEvent {
  MonotonicTimeMs timestamp_ms{};
  DiagnosticEventId id{DiagnosticEventId::none};
  OperationError error{};
  std::uint32_t event_detail{};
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

enum class MaintenanceOperation : std::uint8_t {
  none,
  fan_cleaning,
  forced_recalibration,
  set_temperature_offset,
  set_altitude,
  set_automatic_self_calibration,
  factory_reset,
  count,
};

/// Optional operation payload: reference ppm for FRC or 0/1 for ASC. Other operations require zero.
/// Expert mutations require an explicit acknowledgement of their reference/reset consequences.
struct MaintenanceParameters {
  std::uint16_t value{};
  bool confirmed{};
};

/// Read-only calibration setting, not calibration provenance or accuracy certification.
enum class AutomaticCalibrationSchedule : std::uint8_t {
  unavailable,
  daily_reference,
  weekly_reference
};

struct AutomaticCalibrationDiagnostic {
  MonotonicTimeMs checked_ms{};
  OperationError last_read_error{.status = OperationStatus::unsupported,
                                 .context = OperationContext::configuration};
  bool supported{};
  bool available{};
  bool enabled{};
  std::uint16_t minimum_reference_ppm{};
  std::uint16_t maximum_reference_ppm{};
  MonotonicTimeMs preparation_ms{};
  AutomaticCalibrationSchedule reference_schedule{AutomaticCalibrationSchedule::unavailable};
};

enum class MaintenanceState : std::uint8_t {
  unavailable,
  idle,
  accepted,
  running,
  succeeded,
  failed,
};

/// Latest bounded maintenance state owned by one runtime driver.
///
/// `available` describes whether another operation may be accepted now; terminal state remains
/// visible until the next request so diagnostics can report the last result without persistence.
struct MaintenanceDiagnostic {
  MaintenanceOperation operation{MaintenanceOperation::none};
  MaintenanceState state{MaintenanceState::unavailable};
  OperationError last_result{.status = OperationStatus::unsupported,
                             .context = OperationContext::maintenance};
  MonotonicTimeMs requested_ms{};
  MonotonicTimeMs started_ms{};
  MonotonicTimeMs completed_ms{};
  MonotonicTimeMs deadline_ms{};
  bool available{};
  bool outcome_uncertain{};
};

struct DriverDiagnosticSnapshot {
  DriverState state{DriverState::detected};
  MonotonicTimeMs last_success_ms{};
  OperationError last_error{};
  std::uint32_t consecutive_errors{};
  std::uint32_t acquisition_error_count{};
  OperationError last_acquisition_error{};
  MonotonicTimeMs last_acquisition_error_ms{};
  bool has_acquisition_error{};
  bool has_success{};
  std::uint8_t recovery_cycle{};
  AutomaticCalibrationDiagnostic automatic_calibration{};
  struct DeviceStatus {
    MonotonicTimeMs checked_ms{};
    OperationError last_read_error{.status = OperationStatus::unsupported,
                                   .context = OperationContext::device_status};
    std::uint32_t raw_status{};
    std::uint32_t fault_mask{};
    bool supported{};
    bool available{};
  } device_status{};
  MaintenanceDiagnostic maintenance{};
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
  // Scheduling changes preserve the identity and calibration evidence collected so far.
  [[nodiscard]] ProbeResult wait_until(MonotonicTimeMs deadline) noexcept;
  [[nodiscard]] ProbeResult finish(ProbeState outcome, OperationStatus operation) noexcept;

  ProbeState state{ProbeState::idle};
  OperationStatus status{OperationStatus::pending};
  MonotonicTimeMs next_action_ms{};
  DriverIdentity identity{};
  AutomaticCalibrationDiagnostic automatic_calibration{};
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
  // Each driver declares its inputs and maintenance operations explicitly. Empty lists
  // share the unsupported responses below, with no I/O or state changes.
  [[nodiscard]] virtual DriverInputResult update_input(const DriverInputUpdate& update,
                                                       MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] virtual std::span<const DriverInputDiagnostic> input_diagnostics() const noexcept;
  [[nodiscard]] virtual DriverState state() const noexcept = 0;
  [[nodiscard]] virtual DriverOperationResult start(MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual DriverOperationResult service(MonotonicTimeMs now_ms) noexcept = 0;
  [[nodiscard]] virtual DriverDiagnosticSnapshot diagnostics() const noexcept = 0;
  [[nodiscard]] virtual std::span<const MaintenanceOperation> maintenance_operations()
      const noexcept = 0;
  /// Called on the serialized station task. Validate arguments/eligibility before I/O; pending
  /// acknowledges admission, not success. Reference-sensitive operations require confirmed=true.
  /// Ordinary service owns bounded preparation, acquisition exclusion, result, and resume handling.
  [[nodiscard]] virtual OperationStatus maintain(MaintenanceOperation operation,
                                                 MonotonicTimeMs now_ms,
                                                 MaintenanceParameters parameters = {}) noexcept;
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
[[nodiscard]] OperationError map_io_error(IoResult result, OperationContext context) noexcept;
[[nodiscard]] std::string_view to_string(OperationStatus status) noexcept;
[[nodiscard]] std::string_view to_string(OperationContext context) noexcept;
[[nodiscard]] std::string_view to_string(IoOperation operation) noexcept;
[[nodiscard]] std::string_view to_string(MaintenanceOperation operation) noexcept;
[[nodiscard]] std::string_view to_string(MaintenanceState state) noexcept;
[[nodiscard]] std::string_view to_string(AutomaticCalibrationSchedule schedule) noexcept;
[[nodiscard]] std::string_view to_string(DriverInputPurpose purpose) noexcept;
[[nodiscard]] std::string_view to_string(DriverInputRequirement requirement) noexcept;
[[nodiscard]] std::string_view to_string(DriverInputQualityPolicy policy) noexcept;
[[nodiscard]] std::string_view to_string(DriverInputState state) noexcept;
[[nodiscard]] std::string_view to_string(DriverInputApplication application) noexcept;
[[nodiscard]] OperationContext event_context(DiagnosticEventId id) noexcept;

[[nodiscard]] inline DiagnosticEvent diagnostic_event(
    const MonotonicTimeMs now_ms, const DiagnosticEventId id, OperationError error,
    const std::uint32_t event_detail = 0) noexcept {
  error.context = event_context(id);
  return {now_ms, id, error, event_detail};
}

[[nodiscard]] inline DiagnosticEvent diagnostic_event(
    const MonotonicTimeMs now_ms, const DiagnosticEventId id, const OperationStatus status,
    const std::uint32_t event_detail = 0) noexcept {
  return diagnostic_event(now_ms, id, OperationError{.status = status}, event_detail);
}

}  // namespace enenra::core
