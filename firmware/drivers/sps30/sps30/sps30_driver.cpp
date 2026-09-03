#include "sps30_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"
#include "sps30_protocol.h"

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kSensorAddress = 0x69;
constexpr std::uint16_t kStartMeasurementCommand = 0x0010;
constexpr std::uint16_t kStopMeasurementCommand = 0x0104;
constexpr std::uint16_t kReadDataReadyCommand = 0x0202;
constexpr std::uint16_t kReadMeasurementCommand = 0x0300;
constexpr std::uint16_t kReadProductTypeCommand = 0xD002;
constexpr std::uint16_t kReadSerialNumberCommand = 0xD033;
constexpr std::uint16_t kReadDeviceStatusCommand = 0xD206;
constexpr std::uint16_t kStartFanCleaningCommand = 0x5607;
constexpr std::uint16_t kFloatOutputFormat = 0x0300;
constexpr core::MonotonicTimeMs kCommandDelayMs = 20;
constexpr core::MonotonicTimeMs kMeasurementIntervalMs = 1'000;
constexpr core::MonotonicTimeMs kDeviceStatusIntervalMs = 60'000;
constexpr core::MonotonicTimeMs kReadinessProgressTimeoutMs = 15'000;
constexpr core::MonotonicTimeMs kWarmupMs = 30'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 3'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;
constexpr core::MonotonicTimeMs kFanCleaningDurationMs = 10'000;
constexpr core::MonotonicTimeMs kFanCleaningCompletionTimeoutMs = 15'000;

constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kMeasurementIntervalMs,
    .expected_update_ms = kMeasurementIntervalMs,
    .warmup_ms = kWarmupMs,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = kFailedReprobeMs,
};

constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, kSensorAddress}});
constexpr auto kMaintenanceOperations =
    std::to_array<core::MaintenanceOperation>({core::MaintenanceOperation::fan_cleaning});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::pm_mass_concentration_1_0, "sps30.pm_mass_concentration_1_0",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_2_5, "sps30.pm_mass_concentration_2_5",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_4_0, "sps30.pm_mass_concentration_4_0",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_10, "sps30.pm_mass_concentration_10",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_0_5, "sps30.pm_number_concentration_0_5",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_1_0, "sps30.pm_number_concentration_1_0",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_2_5, "sps30.pm_number_concentration_2_5",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_4_0, "sps30.pm_number_concentration_4_0",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_10, "sps30.pm_number_concentration_10",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::typical_particle_size, "sps30.typical_particle_size",
     core::ValueType::float32, kFreshnessMs, "sensirion_sps30_datasheet_v2"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SPS30_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SPS30_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SPS30_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SPS30_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SPS30_INPUTS == 0);
#endif

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::MetricQuality quality,
                                      const core::QualityReason reason,
                                      const std::uint64_t instance_id) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = quality,
      .reason = reason,
      .kind = core::MetricKind::raw,
      .provenance = {"sps30", instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, core::operation_error(status, core::event_context(id)), detail};
}

[[nodiscard]] core::DiagnosticEvent diagnostic_event(const core::MonotonicTimeMs now_ms,
                                                     const core::DiagnosticEventId id,
                                                     const core::OperationStatus status,
                                                     const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, core::operation_error(status, core::event_context(id), detail), 0};
}

[[nodiscard]] core::DiagnosticEvent error_event(const core::MonotonicTimeMs now_ms,
                                                const core::DiagnosticEventId id,
                                                const core::OperationError error,
                                                const std::uint32_t event_detail = 0) noexcept {
  return {
      now_ms, id,
      core::operation_error(error.status, core::event_context(id), error.detail, error.operation),
      event_detail};
}

[[nodiscard]] core::OperationStatus validation_status(
    const sps30::MeasurementValidationStatus status) noexcept {
  switch (status) {
    case sps30::MeasurementValidationStatus::ok:
      return core::OperationStatus::ok;
    case sps30::MeasurementValidationStatus::not_finite:
      return core::OperationStatus::measurement_not_finite;
    case sps30::MeasurementValidationStatus::below_range:
      return core::OperationStatus::measurement_below_range;
    case sps30::MeasurementValidationStatus::inconsistent_bins:
      return core::OperationStatus::inconsistent_measurement;
  }
  return core::OperationStatus::invalid_measurement;
}

[[nodiscard]] core::OperationStatus decode_status(const sps30::DecodeStatus status) noexcept {
  switch (status) {
    case sps30::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case sps30::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case sps30::DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
    case sps30::DecodeStatus::invalid_value:
      return core::OperationStatus::malformed_response;
  }
  return core::OperationStatus::malformed_response;
}

[[nodiscard]] core::OperationStatus identity_status(
    const sps30::IdentityDecodeStatus status) noexcept {
  switch (status) {
    case sps30::IdentityDecodeStatus::ok:
      return core::OperationStatus::ok;
    case sps30::IdentityDecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case sps30::IdentityDecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
    case sps30::IdentityDecodeStatus::unexpected_product:
      return core::OperationStatus::no_match;
    case sps30::IdentityDecodeStatus::invalid_serial:
      return core::OperationStatus::malformed_response;
  }
  return core::OperationStatus::malformed_response;
}

}  // namespace

const core::DriverIdentity& Sps30Driver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Sps30Driver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Sps30Driver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Sps30Driver::input_descriptors() const noexcept {
  return {};
}

core::DriverInputResult Sps30Driver::update_input(const core::DriverInputUpdate& update,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(update);
  static_cast<void>(now_ms);
  return {.status = core::OperationStatus::unsupported, .state = core::DriverInputState::rejected};
}

std::span<const core::DriverInputDiagnostic> Sps30Driver::input_diagnostics() const noexcept {
  return {};
}

core::DriverState Sps30Driver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Sps30Driver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  const core::OperationError error =
      core::map_io_error(write_start_measurement(), core::OperationContext::initialization);
  if (error.status != core::OperationStatus::ok) {
    const core::RecoveryDirective recovery = lifecycle_.begin_recovery(error);
    phase_ = Phase::recovery_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
    core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(error_event(
        now_ms, core::DiagnosticEventId::recovery_started, error, recovery.recovery_cycle)));
    return result;
  }
  lifecycle_.initializing();
  measurement_started_ms_ = now_ms;
  measurement_progress_ms_ = now_ms;
  next_device_status_ms_ = core::monotonic_deadline_after(now_ms, kDeviceStatusIntervalMs);
  accuracy_not_guaranteed_mask_ = 0;
  phase_ = Phase::normal_poll;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
  return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sps30Driver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (maintenance_requested_ && phase_ == Phase::normal_poll) {
    return start_fan_cleaning(now_ms);
  }
  if (phase_ == Phase::maintenance_cleaning_wait) {
    if (now_ms >= maintenance_.deadline_ms) {
      return fail_maintenance_and_recover(
          core::operation_error(core::OperationStatus::timeout,
                                core::OperationContext::maintenance),
          now_ms);
    }
    phase_ = Phase::normal_poll;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::normal_poll || phase_ == Phase::normal_status_response ||
      phase_ == Phase::normal_ready_response || phase_ == Phase::normal_measurement_response) {
    core::DriverOperationResult result = service_normal(now_ms);
    if (maintenance_.state == core::MaintenanceState::running && phase_ == Phase::normal_poll &&
        now_ms >= maintenance_.deadline_ms) {
      if (result.status == core::OperationStatus::ok && !result.metrics.empty()) {
        maintenance_.state = core::MaintenanceState::succeeded;
        maintenance_.last_result =
            core::operation_error(core::OperationStatus::ok, core::OperationContext::maintenance);
        maintenance_.completed_ms = now_ms;
      } else {
        return fail_maintenance_and_recover(
            core::operation_error(core::OperationStatus::timeout,
                                  core::OperationContext::maintenance),
            now_ms);
      }
    } else if (maintenance_.state == core::MaintenanceState::running &&
               result.status == core::OperationStatus::ok && !result.metrics.empty()) {
      maintenance_.state = core::MaintenanceState::succeeded;
      maintenance_.last_result =
          core::operation_error(core::OperationStatus::ok, core::OperationContext::maintenance);
      maintenance_.completed_ms = now_ms;
    } else if (maintenance_requested_ && phase_ == Phase::normal_poll) {
      next_action_ms_ = now_ms;
      result.next_action_ms = next_action_ms_;
    }
    return result;
  }
  return service_recovery(now_ms);
}

core::DriverDiagnosticSnapshot Sps30Driver::diagnostics() const noexcept {
  core::DriverDiagnosticSnapshot snapshot = lifecycle_.diagnostics();
  snapshot.device_status = device_status_;
  snapshot.maintenance = maintenance_;
  snapshot.maintenance.available =
      lifecycle_.state() == core::DriverState::operational && !maintenance_requested_ &&
      !maintenance_needs_fresh_measurement_ &&
      maintenance_.state != core::MaintenanceState::accepted &&
      maintenance_.state != core::MaintenanceState::running &&
      (phase_ == Phase::normal_poll || phase_ == Phase::normal_status_response ||
       phase_ == Phase::normal_ready_response || phase_ == Phase::normal_measurement_response);
  return snapshot;
}

std::span<const core::MaintenanceOperation> Sps30Driver::maintenance_operations() const noexcept {
  return kMaintenanceOperations;
}

core::OperationStatus Sps30Driver::maintain(const core::MaintenanceOperation operation,
                                            const core::MonotonicTimeMs now_ms,
                                            const core::MaintenanceParameters parameters) noexcept {
  if (operation != core::MaintenanceOperation::fan_cleaning) {
    return core::OperationStatus::unsupported;
  }
  if (parameters.value != 0) {
    return core::OperationStatus::invalid_argument;
  }
  if (maintenance_requested_ || maintenance_.state == core::MaintenanceState::accepted ||
      maintenance_.state == core::MaintenanceState::running) {
    return core::OperationStatus::busy;
  }
  if (maintenance_needs_fresh_measurement_) {
    return core::OperationStatus::not_ready;
  }
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::operational ||
      (phase_ != Phase::normal_poll && phase_ != Phase::normal_ready_response &&
       phase_ != Phase::normal_measurement_response)) {
    return core::OperationStatus::invalid_state;
  }
  maintenance_requested_ = true;
  maintenance_needs_fresh_measurement_ = true;
  maintenance_ = {
      .operation = operation,
      .state = core::MaintenanceState::accepted,
      .last_result = core::operation_error(core::OperationStatus::pending,
                                           core::OperationContext::maintenance),
      .requested_ms = now_ms,
  };
  next_action_ms_ = std::min(next_action_ms_, now_ms);
  return core::OperationStatus::pending;
}

core::DriverOperationResult Sps30Driver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state};
  }
  const core::OperationError error =
      core::map_io_error(write_command(kStopMeasurementCommand), core::OperationContext::shutdown);
  lifecycle_.unavailable();
  phase_ = Phase::inactive;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(error_event(now_ms, core::DiagnosticEventId::shutdown, error)));
  return result;
}

void Sps30Driver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.detected();
}

void Sps30Driver::reset_instance() noexcept {
  lifecycle_.configure(kTimingProfile);
  bus_ = nullptr;
  identity_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_started_ms_ = 0;
  measurement_progress_ms_ = 0;
  next_device_status_ms_ = 0;
  accuracy_not_guaranteed_mask_ = 0;
  reported_device_fault_mask_ = 0;
  reprobe_mode_ = false;
  device_status_read_failed_ = false;
  device_status_ = {};
  device_status_.supported = true;
  device_status_.last_read_error = core::operation_error(core::OperationStatus::not_ready,
                                                         core::OperationContext::device_status);
  maintenance_ = {
      .operation = core::MaintenanceOperation::none,
      .state = core::MaintenanceState::idle,
      .last_result =
          core::operation_error(core::OperationStatus::ok, core::OperationContext::maintenance),
  };
  maintenance_requested_ = false;
  maintenance_needs_fresh_measurement_ = false;
  metrics_.clear();
}

core::DriverOperationResult Sps30Driver::start_fan_cleaning(
    const core::MonotonicTimeMs now_ms) noexcept {
  maintenance_requested_ = false;
  const core::OperationError error = core::map_io_error(write_command(kStartFanCleaningCommand),
                                                        core::OperationContext::maintenance);
  if (error.status != core::OperationStatus::ok) {
    maintenance_.state = core::MaintenanceState::failed;
    maintenance_.last_result = error;
    maintenance_.completed_ms = now_ms;
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
    return {.status = error.status, .next_action_ms = next_action_ms_};
  }
  maintenance_.state = core::MaintenanceState::running;
  maintenance_.last_result =
      core::operation_error(core::OperationStatus::pending, core::OperationContext::maintenance);
  maintenance_.started_ms = now_ms;
  maintenance_.deadline_ms =
      core::monotonic_deadline_after(maintenance_.requested_ms, kFanCleaningCompletionTimeoutMs);
  phase_ = Phase::maintenance_cleaning_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kFanCleaningDurationMs);
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sps30Driver::fail_maintenance_and_recover(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  maintenance_requested_ = false;
  maintenance_.state = core::MaintenanceState::failed;
  maintenance_.last_result = error;
  maintenance_.completed_ms = now_ms;
  const core::RecoveryDirective recovery = lifecycle_.begin_recovery(error);
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, recovery.recovery_cycle)));
  return result;
}

core::DriverOperationResult Sps30Driver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_poll) {
    if (maintenance_.state != core::MaintenanceState::running && now_ms >= next_device_status_ms_) {
      return begin_device_status_read(now_ms, DeviceStatusReadMode::background);
    }
    const core::OperationError error = core::map_io_error(write_command(kReadDataReadyCommand),
                                                          core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    phase_ = Phase::normal_ready_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::normal_status_response) {
    return complete_device_status_read(now_ms, DeviceStatusReadMode::background);
  }
  if (phase_ == Phase::normal_ready_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                               now_ms);
    }
    bool data_ready{};
    const sps30::DecodeStatus decode = sps30::decode_data_ready(frame, data_ready);
    if (decode != sps30::DecodeStatus::ok) {
      return acquisition_error(
          core::operation_error(decode_status(decode), core::OperationContext::measurement),
          now_ms);
    }
    if (!data_ready) {
      const bool manual_cleaning = maintenance_.state == core::MaintenanceState::running;
      if (!manual_cleaning &&
          core::monotonic_elapsed(now_ms, measurement_progress_ms_) > kReadinessProgressTimeoutMs) {
        return acquisition_error(core::operation_error(core::OperationStatus::timeout,
                                                       core::OperationContext::readiness),
                                 now_ms);
      }
      phase_ = Phase::normal_poll;
      next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
      return {.status = core::OperationStatus::not_ready, .next_action_ms = next_action_ms_};
    }
    const core::OperationError error = core::map_io_error(write_command(kReadMeasurementCommand),
                                                          core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    phase_ = Phase::normal_measurement_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 60> frame{};
  const core::IoResult io_result = bus_->read(identity_.address, frame);
  if (io_result.status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                             now_ms);
  }
  return accepted_measurement(frame, now_ms);
}

core::DriverOperationResult Sps30Driver::begin_device_status_read(
    const core::MonotonicTimeMs now_ms, const DeviceStatusReadMode mode) noexcept {
  const bool recovery = mode == DeviceStatusReadMode::recovery;
  const core::OperationError error = core::map_io_error(write_command(kReadDeviceStatusCommand),
                                                        core::OperationContext::device_status);
  if (error.status == core::OperationStatus::ok) {
    phase_ = recovery ? Phase::recovery_status_response : Phase::normal_status_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  device_status_.checked_ms = now_ms;
  device_status_.available = false;
  device_status_.last_read_error = error;
  next_device_status_ms_ = core::monotonic_deadline_after(now_ms, kDeviceStatusIntervalMs);
  phase_ = recovery ? Phase::recovery_stop : Phase::normal_poll;
  next_action_ms_ = now_ms;
  core::DriverOperationResult result{.status = core::OperationStatus::pending,
                                     .next_action_ms = next_action_ms_};
  if (recovery || !device_status_read_failed_) {
    static_cast<void>(result.events.push_back(
        error_event(now_ms, core::DiagnosticEventId::device_status_read_failed, error)));
  }
  device_status_read_failed_ = true;
  return result;
}

core::DriverOperationResult Sps30Driver::complete_device_status_read(
    const core::MonotonicTimeMs now_ms, const DeviceStatusReadMode mode) noexcept {
  const bool recovery = mode == DeviceStatusReadMode::recovery;
  std::array<std::uint8_t, 6> frame{};
  const core::IoResult io_result = bus_->read(identity_.address, frame);
  std::uint32_t raw_status{};
  core::OperationError error = core::map_io_error(io_result, core::OperationContext::device_status);
  if (io_result.status == core::IoStatus::ok) {
    const core::OperationStatus status =
        decode_status(sps30::decode_device_status(frame, raw_status));
    error = core::operation_error(status, core::OperationContext::device_status);
  }

  device_status_.checked_ms = now_ms;
  device_status_.last_read_error = error;
  device_status_.available = error.status == core::OperationStatus::ok;
  device_status_.raw_status = error.status == core::OperationStatus::ok ? raw_status : 0U;
  device_status_.fault_mask =
      error.status == core::OperationStatus::ok ? raw_status & sps30::kKnownDeviceFaultMask : 0U;
  next_device_status_ms_ = core::monotonic_deadline_after(now_ms, kDeviceStatusIntervalMs);
  phase_ = recovery ? Phase::recovery_stop : Phase::normal_poll;
  next_action_ms_ = now_ms;

  core::DriverOperationResult result{.status = core::OperationStatus::pending,
                                     .next_action_ms = next_action_ms_};
  if (error.status != core::OperationStatus::ok) {
    if (recovery || !device_status_read_failed_) {
      static_cast<void>(result.events.push_back(
          error_event(now_ms, core::DiagnosticEventId::device_status_read_failed, error)));
    }
    device_status_read_failed_ = true;
    return result;
  }

  device_status_read_failed_ = false;
  if (device_status_.fault_mask == 0U) {
    reported_device_fault_mask_ = 0U;
  } else if (device_status_.fault_mask != reported_device_fault_mask_) {
    reported_device_fault_mask_ = device_status_.fault_mask;
    static_cast<void>(
        result.events.push_back(diagnostic_event(now_ms, core::DiagnosticEventId::device_fault,
                                                 core::OperationStatus::device_fault, raw_status)));
  }
  return result;
}

// Device commands remain concrete; only retry policy is shared.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::DriverOperationResult Sps30Driver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::failed_wait) {
    reprobe_mode_ = true;
    phase_ = Phase::reprobe_product_command;
  }
  if (phase_ == Phase::reprobe_product_command) {
    const core::OperationError error = core::map_io_error(write_command(kReadProductTypeCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_product_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_product_response) {
    std::array<std::uint8_t, 12> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    const sps30::IdentityDecodeStatus decode = sps30::decode_product_type(frame);
    if (decode != sps30::IdentityDecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(identity_status(decode), core::OperationContext::recovery), now_ms);
    }
    phase_ = Phase::reprobe_serial_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_command) {
    const core::OperationError error = core::map_io_error(write_command(kReadSerialNumberCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_serial_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_response) {
    std::array<std::uint8_t, 48> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    std::uint64_t serial{};
    const sps30::IdentityDecodeStatus decode = sps30::decode_serial_number(frame, serial);
    if (decode != sps30::IdentityDecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(identity_status(decode), core::OperationContext::recovery), now_ms);
    }
    if (core::ManufacturerSerial::from_numeric(serial) != identity_.manufacturer_serial) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
    }
    reprobe_mode_ = false;
    phase_ = Phase::recovery_wait;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_wait) {
    return begin_device_status_read(now_ms, DeviceStatusReadMode::recovery);
  }
  if (phase_ == Phase::recovery_status_response) {
    return complete_device_status_read(now_ms, DeviceStatusReadMode::recovery);
  }
  if (phase_ == Phase::recovery_stop) {
    const core::OperationError error = core::map_io_error(write_command(kStopMeasurementCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_start;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start) {
    const core::OperationError error =
        core::map_io_error(write_start_measurement(), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    measurement_started_ms_ = now_ms;
    measurement_progress_ms_ = now_ms;
    accuracy_not_guaranteed_mask_ = 0;
    phase_ = Phase::recovery_complete;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_complete) {
    lifecycle_.recovery_succeeded();
    phase_ = Phase::normal_poll;
    next_action_ms_ =
        core::monotonic_deadline_after(measurement_started_ms_, kMeasurementIntervalMs);
    core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sps30Driver::accepted_measurement(
    const std::span<const std::uint8_t> frame, const core::MonotonicTimeMs now_ms) noexcept {
  sps30::Measurement measurement{};
  const sps30::DecodeStatus decode = sps30::decode_measurement(frame, measurement);
  if (decode != sps30::DecodeStatus::ok) {
    return acquisition_error(
        core::operation_error(decode_status(decode), core::OperationContext::measurement), now_ms);
  }
  const sps30::MeasurementValidationResult validation = sps30::validate_measurement(measurement);
  if (validation.status != sps30::MeasurementValidationStatus::ok) {
    return acquisition_error(
        core::operation_error(validation_status(validation.status),
                              core::OperationContext::measurement, validation.value_index),
        now_ms, core::DiagnosticEventId::measurement_rejected, validation.value_bits);
  }

  const bool initializing = now_ms < measurement_started_ms_ ||
                            core::monotonic_elapsed(now_ms, measurement_started_ms_) < kWarmupMs;
  if (initializing) {
    lifecycle_.initialization_measurement_accepted(now_ms);
  } else {
    lifecycle_.measurement_accepted(now_ms);
  }
  measurement_progress_ms_ = now_ms;
  phase_ = Phase::normal_poll;
  maintenance_needs_fresh_measurement_ = false;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);

  const std::uint16_t accuracy_mask = sps30::accuracy_not_guaranteed_mask(measurement);
  metrics_.clear();
  for (std::size_t index = 0; index < measurement.values.size(); ++index) {
    const bool accuracy_not_guaranteed = (accuracy_mask & (1U << index)) != 0U;
    const core::MetricQuality quality = initializing || accuracy_not_guaranteed
                                            ? core::MetricQuality::degraded
                                            : core::MetricQuality::valid;
    core::QualityReason reason = core::QualityReason::none;
    if (initializing) {
      reason = core::QualityReason::warming_up;
    } else if (accuracy_not_guaranteed) {
      reason = core::QualityReason::accuracy_not_guaranteed;
    }
    static_cast<void>(
        metrics_.push_back(raw_metric(kCapabilities[index].capability, measurement.values[index],
                                      now_ms, quality, reason, identity_.instance_id)));
  }
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_,
                                     .metrics = metrics_.values()};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  if (accuracy_mask != 0U && accuracy_mask != accuracy_not_guaranteed_mask_) {
    std::size_t first_index{};
    while ((accuracy_mask & (1U << first_index)) == 0U) {
      ++first_index;
    }
    static_cast<void>(result.events.push_back(
        error_event(now_ms, core::DiagnosticEventId::measurement_accuracy_not_guaranteed,
                    core::operation_error(core::OperationStatus::accuracy_not_guaranteed,
                                          core::OperationContext::measurement,
                                          static_cast<std::uint32_t>(first_index)),
                    std::bit_cast<std::uint32_t>(measurement.values[first_index]))));
  }
  accuracy_not_guaranteed_mask_ = accuracy_mask;
  return result;
}

core::DriverOperationResult Sps30Driver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms,
    const core::DiagnosticEventId event_id, const std::uint32_t event_detail) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.acquisition_failed(error, now_ms);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(error_event(now_ms, event_id, error, event_detail)));
  if (recovery.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
    result.next_action_ms = next_action_ms_;
    return result;
  }
  if (maintenance_requested_ || maintenance_.state == core::MaintenanceState::accepted ||
      maintenance_.state == core::MaintenanceState::running) {
    maintenance_requested_ = false;
    maintenance_.state = core::MaintenanceState::failed;
    maintenance_.last_result = error;
    maintenance_.completed_ms = now_ms;
  }
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, recovery.recovery_cycle)));
  return result;
}

core::DriverOperationResult Sps30Driver::fail_recovery(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.recovery_failed(error, reprobe_mode_);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_failed, error, recovery.recovery_cycle)));
  if (recovery.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
    result.next_action_ms = next_action_ms_;
    static_cast<void>(result.events.push_back(
        error_event(now_ms, core::DiagnosticEventId::driver_failed, error)));
    return result;
  }
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::IoResult Sps30Driver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return bus_->write(identity_.address, bytes);
}

core::IoResult Sps30Driver::write_start_measurement() noexcept {
  const auto bytes = sensirion::command_with_word({kStartMeasurementCommand, kFloatOutputFormat});
  return bus_->write(identity_.address, bytes);
}

std::span<const core::ProbeEndpoint> Sps30Provider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Sps30Provider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.address != kSensorAddress) {
    return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
  }
  endpoint_ = endpoint;
  phase_ = Phase::product_command;
  result_ = pending(now_ms);
  return result_;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::ProbeResult Sps30Provider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::product_command) {
    const core::OperationStatus status = write_command(bus, kReadProductTypeCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::product_response;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::product_response) {
    std::array<std::uint8_t, 12> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    const sps30::IdentityDecodeStatus decode = sps30::decode_product_type(frame);
    if (decode != sps30::IdentityDecodeStatus::ok) {
      const core::OperationStatus status = identity_status(decode);
      return terminal(status == core::OperationStatus::no_match ? core::ProbeState::no_match
                                                                : core::ProbeState::failed,
                      status);
    }
    phase_ = Phase::serial_command;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::serial_command) {
    const core::OperationStatus status = write_command(bus, kReadSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::serial_response;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::serial_response) {
    std::array<std::uint8_t, 48> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    std::uint64_t serial{};
    const sps30::IdentityDecodeStatus decode = sps30::decode_serial_number(frame, serial);
    if (decode != sps30::IdentityDecodeStatus::ok) {
      return terminal(core::ProbeState::failed, identity_status(decode));
    }
    result_.identity = {
        .driver_type = "sps30",
        .manufacturer = "Sensirion",
        .model = "SPS30",
        .manufacturer_serial = core::ManufacturerSerial::from_numeric(serial),
        .bus_id = endpoint_.bus_id,
        .address = endpoint_.address,
        .instance_id = serial,
    };
    return terminal(core::ProbeState::matched, core::OperationStatus::ok);
  }
  return terminal(core::ProbeState::failed, core::OperationStatus::invalid_state);
}

core::ISensorDriver* Sps30Provider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Sps30Provider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  driver_.reset_instance();
}

core::ProbeResult Sps30Provider::pending(
    const core::MonotonicTimeMs next_action_ms) const noexcept {
  core::ProbeResult result = result_;
  result.state = core::ProbeState::pending;
  result.status = core::OperationStatus::pending;
  result.next_action_ms = next_action_ms;
  return result;
}

core::ProbeResult Sps30Provider::terminal(const core::ProbeState state,
                                          const core::OperationStatus status) noexcept {
  phase_ = Phase::terminal;
  result_.state = state;
  result_.status = status;
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

core::OperationStatus Sps30Provider::write_command(core::II2cBus& bus,
                                                   const std::uint16_t command) const noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return core::map_io_status(bus.write(endpoint_.address, bytes).status);
}

core::ProviderRegistryStatus register_sps30_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sps30Provider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
