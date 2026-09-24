#include "scd30_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "enenra/sensors/sensirion_i2c.h"
#include "scd30_protocol.h"

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kSensorAddress = 0x61;
constexpr std::uint16_t kStartPeriodicMeasurementCommand = 0x0010;
constexpr std::uint16_t kStopPeriodicMeasurementCommand = 0x0104;
constexpr std::uint16_t kGetDataReadyCommand = 0x0202;
constexpr std::uint16_t kReadMeasurementCommand = 0x0300;
constexpr std::uint16_t kGetMeasurementIntervalCommand = 0x4600;
constexpr std::uint16_t kReadFirmwareVersionCommand = 0xD100;
constexpr std::uint16_t kSoftResetCommand = 0xD304;
constexpr std::uint16_t kReadSerialNumberCommand = 0xD033;
constexpr std::uint16_t kRequiredMeasurementIntervalSeconds = 2;
constexpr core::MonotonicTimeMs kCommandDelayMs = 10;
constexpr core::MonotonicTimeMs kSoftResetDelayMs = 2'000;
constexpr core::MonotonicTimeMs kReadinessPollMs = 1'000;
constexpr core::MonotonicTimeMs kReadinessProgressTimeoutMs = 6'000;
constexpr core::MonotonicTimeMs kWarmupMs = 120'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 6'000;
constexpr core::MonotonicTimeMs kPressureMaximumAgeMs = 3'000;
constexpr core::MonotonicTimeMs kPressureApplicationIntervalMs = 60'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;

constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kReadinessPollMs,
    .expected_update_ms = 2'000,
    .warmup_ms = kWarmupMs,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = kFailedReprobeMs,
};

constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, kSensorAddress}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::carbon_dioxide, "scd30.carbon_dioxide", core::ValueType::float32,
     kFreshnessMs, "sensirion_scd30_datasheet_v1"},
    {core::CapabilityId::temperature, "scd30.temperature", core::ValueType::float32, kFreshnessMs,
     "sensirion_scd30_datasheet_v1"},
    {core::CapabilityId::relative_humidity, "scd30.relative_humidity", core::ValueType::float32,
     kFreshnessMs, "sensirion_scd30_datasheet_v1"},
});

constexpr auto kInputDescriptors = std::to_array<core::DriverInputDescriptor>({{
    .capability = core::CapabilityId::atmospheric_pressure,
    .purpose = core::DriverInputPurpose::runtime_compensation,
    .requirement = core::DriverInputRequirement::optional,
    .quality_policy = core::DriverInputQualityPolicy::valid_only,
    .maximum_age_ms = kPressureMaximumAgeMs,
    .minimum_application_interval_ms = kPressureApplicationIntervalMs,
    .minimum_value = 700.0F,
    .maximum_value = 1'400.0F,
}});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SCD30_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SCD30_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SCD30_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SCD30_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SCD30_INPUTS == kInputDescriptors.size());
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
      .provenance = {"scd30", instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, core::operation_error(status, core::event_context(id)), detail};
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

[[nodiscard]] core::OperationStatus decode_status(const scd30::DecodeStatus status) noexcept {
  switch (status) {
    case scd30::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case scd30::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case scd30::DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
    case scd30::DecodeStatus::invalid_value:
      return core::OperationStatus::malformed_response;
  }
  return core::OperationStatus::malformed_response;
}

[[nodiscard]] std::uint64_t instance_id_for(const core::ProbeEndpoint endpoint,
                                            const std::string_view serial) noexcept {
  constexpr std::uint64_t kOffsetBasis = 14'695'981'039'346'656'037ULL;
  constexpr std::uint64_t kPrime = 1'099'511'628'211ULL;
  std::uint64_t hash = kOffsetBasis;
  constexpr std::string_view family{"scd30"};
  for (const char byte : family) {
    hash = (hash ^ static_cast<std::uint8_t>(byte)) * kPrime;
  }
  hash = (hash ^ endpoint.bus_id) * kPrime;
  hash = (hash ^ endpoint.address) * kPrime;
  for (const char byte : serial) {
    hash = (hash ^ static_cast<std::uint8_t>(byte)) * kPrime;
  }
  return hash == 0U ? 1U : hash;
}

}  // namespace

const core::DriverIdentity& Scd30Driver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Scd30Driver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Scd30Driver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Scd30Driver::input_descriptors() const noexcept {
  return kInputDescriptors;
}

core::DriverInputResult Scd30Driver::update_input(const core::DriverInputUpdate& update,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  pressure_input_.last_observed_ms = update.metric.has_value ? update.metric.timestamp_ms : now_ms;
  pressure_input_.last_application = core::DriverInputApplication::none;
  if (update.contract_version != core::kDriverInputContractVersion ||
      update.capability != core::CapabilityId::atmospheric_pressure) {
    pressure_input_.state = core::DriverInputState::rejected;
    pressure_input_.last_result = core::operation_error(core::OperationStatus::unsupported,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::unsupported,
            .state = core::DriverInputState::rejected};
  }
  if (update.state != core::DriverInputState::pending) {
    pressure_input_.state = update.state;
    pressure_input_.last_result =
        core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::ok, .state = update.state};
  }

  const bool valid_metric =
      update.metric.has_value &&
      update.metric.capability == core::CapabilityId::atmospheric_pressure &&
      update.metric.value.type == core::ValueType::float32 &&
      update.metric.quality == core::MetricQuality::valid &&
      (update.metric.kind == core::MetricKind::canonical ||
       update.metric.kind == core::MetricKind::derived) &&
      update.metric.timestamp_ms <= now_ms &&
      core::monotonic_elapsed(now_ms, update.metric.timestamp_ms) <= kPressureMaximumAgeMs &&
      std::isfinite(update.metric.value.float32_value) &&
      update.metric.value.float32_value >= 700.0F && update.metric.value.float32_value <= 1'400.0F;
  if (!valid_metric) {
    pressure_input_.state = core::DriverInputState::rejected;
    pressure_input_.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                        core::OperationContext::runtime_input);
    return {
        .status = core::OperationStatus::invalid_argument,
        .state = core::DriverInputState::rejected,
        .next_action_ms = core::monotonic_deadline_after(now_ms, kPressureApplicationIntervalMs)};
  }
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    pressure_input_.state = core::DriverInputState::rejected;
    pressure_input_.last_result = core::operation_error(core::OperationStatus::invalid_state,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::invalid_state,
            .state = core::DriverInputState::rejected};
  }
  if (!accepts_runtime_input()) {
    pressure_input_.state = core::DriverInputState::pending;
    pressure_input_.last_result = core::operation_error(core::OperationStatus::pending,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::pending,
            .state = core::DriverInputState::pending,
            .next_action_ms = next_action_ms_};
  }

  const auto pressure_hpa =
      static_cast<std::uint16_t>(std::lround(update.metric.value.float32_value));
  if (has_applied_pressure_ && pressure_hpa == applied_pressure_hpa_) {
    pressure_input_.state = core::DriverInputState::active;
    pressure_input_.last_result =
        core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
    pressure_input_.last_application = core::DriverInputApplication::unchanged;
    return {.status = core::OperationStatus::ok,
            .state = core::DriverInputState::active,
            .application = core::DriverInputApplication::unchanged};
  }
  const core::IoResult io_result = write_start_measurement(pressure_hpa);
  pressure_input_.last_result =
      core::map_io_error(io_result, core::OperationContext::runtime_input);
  if (pressure_input_.last_result.status != core::OperationStatus::ok) {
    pressure_input_.state = core::DriverInputState::apply_failed;
    return {
        .status = pressure_input_.last_result.status,
        .state = core::DriverInputState::apply_failed,
        .next_action_ms = core::monotonic_deadline_after(now_ms, kPressureApplicationIntervalMs)};
  }
  next_action_ms_ =
      std::max(next_action_ms_, core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  pressure_input_.state = core::DriverInputState::active;
  pressure_input_.last_applied_ms = now_ms;
  pressure_input_.last_applied_provenance = update.metric.provenance;
  pressure_input_.last_application = core::DriverInputApplication::applied;
  pressure_input_.has_last_applied = true;
  applied_pressure_hpa_ = pressure_hpa;
  has_applied_pressure_ = true;
  return {.status = core::OperationStatus::ok,
          .state = core::DriverInputState::active,
          .next_action_ms = next_action_ms_,
          .application = core::DriverInputApplication::applied};
}

std::span<const core::DriverInputDiagnostic> Scd30Driver::input_diagnostics() const noexcept {
  return {&pressure_input_, 1};
}

core::DriverState Scd30Driver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Scd30Driver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  const core::OperationError error = core::map_io_error(
      write_command(kGetMeasurementIntervalCommand), core::OperationContext::initialization);
  if (error.status != core::OperationStatus::ok) {
    return start_recovery(error, now_ms);
  }
  lifecycle_.initializing();
  phase_ = Phase::startup_interval_response;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd30Driver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (calibration_.active() && (phase_ == Phase::normal_poll || phase_ == Phase::calibration)) {
    const auto previous = calibration_.diagnostic().state;
    const bool operation_active =
        previous == core::MaintenanceState::accepted || previous == core::MaintenanceState::running;
    const bool released = calibration_.service(*bus_, identity_.address, now_ms);
    if (released) {
      if (operation_active && calibration_.diagnostic().state == core::MaintenanceState::failed) {
        return start_recovery(calibration_.diagnostic().last_result, now_ms);
      }
      phase_ = Phase::normal_poll;
      measurement_progress_ms_ = now_ms;
      next_action_ms_ =
          core::monotonic_deadline_after(now_ms, kTimingProfile.expected_update_ms + 6U);
      if (!operation_active) {
        next_action_ms_ = core::monotonic_deadline_after(measurement_started_ms_, kReadinessPollMs);
      }
      return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
    }
    if (calibration_.blocks_acquisition()) {
      phase_ = Phase::calibration;
      next_action_ms_ = calibration_.next_action_ms();
      return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
    }
  }
  if (phase_ == Phase::normal_poll || phase_ == Phase::normal_ready_response ||
      phase_ == Phase::normal_measurement_response) {
    return service_normal(now_ms);
  }
  return service_recovery(now_ms);
}

core::DriverDiagnosticSnapshot Scd30Driver::diagnostics() const noexcept {
  auto result = lifecycle_.diagnostics();
  result.automatic_calibration = calibration_.asc();
  result.maintenance = calibration_.diagnostic();
  result.maintenance.available =
      calibration_.ready_for_request() && lifecycle_.state() == core::DriverState::operational;
  return result;
}

std::span<const core::MaintenanceOperation> Scd30Driver::maintenance_operations() const noexcept {
  static constexpr std::array operations{core::MaintenanceOperation::set_automatic_self_calibration,
                                         core::MaintenanceOperation::forced_recalibration};
  return operations;
}

core::OperationStatus Scd30Driver::maintain(const core::MaintenanceOperation operation,
                                            const core::MonotonicTimeMs now_ms,
                                            const core::MaintenanceParameters parameters) noexcept {
  if (operation != core::MaintenanceOperation::set_automatic_self_calibration &&
      operation != core::MaintenanceOperation::forced_recalibration) {
    return core::OperationStatus::unsupported;
  }
  if (calibration_.active()) {
    return core::OperationStatus::busy;
  }
  if (lifecycle_.state() != core::DriverState::operational) {
    return core::OperationStatus::not_ready;
  }
  return calibration_.begin(operation, parameters, now_ms);
}

core::DriverOperationResult Scd30Driver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  calibration_.abort(
      core::operation_error(core::OperationStatus::invalid_state, core::OperationContext::shutdown),
      now_ms);
  if (bus_ == nullptr) {
    return {.status = core::OperationStatus::invalid_state};
  }
  const core::OperationError error = core::map_io_error(
      write_command(kStopPeriodicMeasurementCommand), core::OperationContext::shutdown);
  lifecycle_.unavailable();
  phase_ = Phase::inactive;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(error_event(now_ms, core::DiagnosticEventId::shutdown, error)));
  return result;
}

void Scd30Driver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.detected();
}

void Scd30Driver::reset_instance() noexcept {
  calibration_.reset();
  lifecycle_.configure(kTimingProfile);
  bus_ = nullptr;
  identity_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_started_ms_ = 0;
  measurement_progress_ms_ = 0;
  reprobe_mode_ = false;
  applied_pressure_hpa_ = 0;
  has_applied_pressure_ = false;
  co2_accuracy_caveat_ = false;
  pressure_input_ = {.capability = core::CapabilityId::atmospheric_pressure};
}

void Scd30Driver::restart_measurement(const core::MonotonicTimeMs now_ms) noexcept {
  calibration_.invalidate_asc();
  calibration_.read_asc(now_ms);
  measurement_started_ms_ = now_ms;
  measurement_progress_ms_ = now_ms;
  phase_ = Phase::calibration;
  next_action_ms_ = now_ms;
  has_applied_pressure_ = false;
  co2_accuracy_caveat_ = false;
  pressure_input_.state = core::DriverInputState::missing;
  pressure_input_.last_result =
      core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
}

core::DriverOperationResult Scd30Driver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_poll) {
    const core::OperationError error = core::map_io_error(write_command(kGetDataReadyCommand),
                                                          core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    phase_ = Phase::normal_ready_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::normal_ready_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                               now_ms);
    }
    bool ready{};
    const core::OperationStatus decode = decode_status(scd30::decode_data_ready(frame, ready));
    if (decode != core::OperationStatus::ok) {
      return acquisition_error(core::operation_error(decode, core::OperationContext::measurement),
                               now_ms);
    }
    if (!ready) {
      if (core::monotonic_elapsed(now_ms, measurement_progress_ms_) > kReadinessProgressTimeoutMs) {
        return acquisition_error(core::operation_error(core::OperationStatus::timeout,
                                                       core::OperationContext::readiness),
                                 now_ms);
      }
      lifecycle_.communication_succeeded();
      phase_ = Phase::normal_poll;
      next_action_ms_ = core::monotonic_deadline_after(now_ms, kReadinessPollMs);
      return {.status = core::OperationStatus::not_ready, .next_action_ms = next_action_ms_};
    }
    const core::OperationError error = core::map_io_error(write_command(kReadMeasurementCommand),
                                                          core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    phase_ = Phase::normal_measurement_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 18> frame{};
  const core::IoResult io_result = bus_->read(identity_.address, frame);
  if (io_result.status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                             now_ms);
  }
  return accepted_measurement(frame, now_ms);
}

// Device-specific phases remain concrete; only retry policy is shared.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::DriverOperationResult Scd30Driver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::startup_interval_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    std::uint16_t interval{};
    if (io_result.status != core::IoStatus::ok) {
      return start_recovery(core::map_io_error(io_result, core::OperationContext::initialization),
                            now_ms);
    }
    const scd30::DecodeStatus decode = scd30::decode_word(frame, interval);
    if (decode != scd30::DecodeStatus::ok) {
      return start_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::initialization),
          now_ms);
    }
    if (interval != kRequiredMeasurementIntervalSeconds) {
      return start_recovery(core::operation_error(core::OperationStatus::configuration_mismatch,
                                                  core::OperationContext::initialization),
                            now_ms);
    }
    const core::OperationError error =
        core::map_io_error(write_start_measurement(0), core::OperationContext::initialization);
    if (error.status != core::OperationStatus::ok) {
      return start_recovery(error, now_ms);
    }
    restart_measurement(now_ms);
    return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::failed_wait) {
    reprobe_mode_ = true;
    phase_ = Phase::recovery_wait;
  }
  if (phase_ == Phase::recovery_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(kSoftResetCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_reset_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kSoftResetDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_reset_wait) {
    phase_ = reprobe_mode_ ? Phase::reprobe_firmware_command : Phase::recovery_interval_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_firmware_command) {
    const core::OperationError error = core::map_io_error(
        write_command(kReadFirmwareVersionCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_firmware_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_firmware_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    scd30::FirmwareVersion firmware{};
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    const scd30::DecodeStatus decode = scd30::decode_firmware(frame, firmware);
    if (decode != scd30::DecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::recovery), now_ms);
    }
    if (firmware.major != identity_.firmware_version.major ||
        firmware.minor != identity_.firmware_version.minor) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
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
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_response) {
    std::array<std::uint8_t, 48> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    scd30::SerialNumber serial{};
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    const scd30::DecodeStatus decode = scd30::decode_serial(frame, serial);
    if (decode != scd30::DecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::recovery), now_ms);
    }
    if (core::ManufacturerSerial::from_text(serial.view()) != identity_.manufacturer_serial) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
    }
    phase_ = Phase::recovery_interval_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_interval_command) {
    const core::OperationError error = core::map_io_error(
        write_command(kGetMeasurementIntervalCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_interval_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_interval_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    std::uint16_t interval{};
    const scd30::DecodeStatus decode = scd30::decode_word(frame, interval);
    if (decode != scd30::DecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::recovery), now_ms);
    }
    if (interval != kRequiredMeasurementIntervalSeconds) {
      return fail_recovery(core::operation_error(core::OperationStatus::configuration_mismatch,
                                                 core::OperationContext::recovery),
                           now_ms);
    }
    phase_ = Phase::recovery_start;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start) {
    const core::OperationError error =
        core::map_io_error(write_start_measurement(0), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    lifecycle_.recovery_succeeded();
    reprobe_mode_ = false;
    restart_measurement(now_ms);
    core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd30Driver::accepted_measurement(
    const std::span<const std::uint8_t> frame, const core::MonotonicTimeMs now_ms) noexcept {
  scd30::Measurement measurement{};
  const scd30::DecodeStatus decode = scd30::decode_measurement(frame, measurement);
  if (decode != scd30::DecodeStatus::ok || !scd30::valid_measurement(measurement)) {
    const core::OperationStatus decode_status_value = decode_status(decode);
    return acquisition_error(core::operation_error(decode_status_value == core::OperationStatus::ok
                                                       ? core::OperationStatus::invalid_measurement
                                                       : decode_status_value,
                                                   core::OperationContext::measurement),
                             now_ms);
  }

  const bool warming_up = core::monotonic_elapsed(now_ms, measurement_started_ms_) < kWarmupMs;
  if (warming_up) {
    lifecycle_.initialization_measurement_accepted(now_ms);
  } else {
    lifecycle_.measurement_accepted(now_ms);
  }
  calibration_.sample_accepted(now_ms);
  measurement_progress_ms_ = now_ms;
  phase_ = Phase::normal_poll;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kReadinessPollMs);
  const bool co2_accuracy_caveat =
      measurement.carbon_dioxide_ppm < 400.0F || measurement.carbon_dioxide_ppm > 10'000.0F;
  const core::MetricQuality common_quality =
      warming_up ? core::MetricQuality::degraded : core::MetricQuality::valid;
  const core::QualityReason common_reason =
      warming_up ? core::QualityReason::warming_up : core::QualityReason::none;
  core::MetricQuality co2_quality = common_quality;
  core::QualityReason co2_reason = common_reason;
  if (!warming_up && co2_accuracy_caveat) {
    co2_quality = core::MetricQuality::degraded;
    co2_reason = core::QualityReason::accuracy_not_guaranteed;
  }

  metrics_.clear();
  static_cast<void>(metrics_.push_back(raw_metric(core::CapabilityId::carbon_dioxide,
                                                  measurement.carbon_dioxide_ppm, now_ms,
                                                  co2_quality, co2_reason, identity_.instance_id)));
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::temperature, measurement.temperature_celsius, now_ms,
                 common_quality, common_reason, identity_.instance_id)));
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::relative_humidity, measurement.relative_humidity_percent,
                 now_ms, common_quality, common_reason, identity_.instance_id)));
  core::DriverOperationResult result{
      .status = core::OperationStatus::ok,
      .next_action_ms = next_action_ms_,
      .metrics = metrics_.values(),
  };
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  if (!warming_up && co2_accuracy_caveat && !co2_accuracy_caveat_) {
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::measurement_accuracy_not_guaranteed,
              core::OperationStatus::accuracy_not_guaranteed)));
  }
  co2_accuracy_caveat_ = !warming_up && co2_accuracy_caveat;
  return result;
}

core::DriverOperationResult Scd30Driver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  calibration_.abort(error, now_ms);
  const core::RecoveryDirective recovery = lifecycle_.acquisition_failed(error, now_ms);
  const std::uint32_t error_count = lifecycle_.diagnostics().consecutive_errors;
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(
      error_event(now_ms, core::DiagnosticEventId::acquisition_error, error, error_count)));
  if (recovery.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kReadinessPollMs);
    result.next_action_ms = next_action_ms_;
    return result;
  }
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, recovery.recovery_cycle)));
  return result;
}

core::DriverOperationResult Scd30Driver::start_recovery(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  calibration_.abort(error, now_ms);
  const core::RecoveryDirective recovery = lifecycle_.begin_recovery(error);
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, recovery.recovery_cycle)));
  return result;
}

core::DriverOperationResult Scd30Driver::fail_recovery(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.recovery_failed(error, reprobe_mode_);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_failed, error, recovery.recovery_cycle)));
  if (recovery.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
    result.next_action_ms = next_action_ms_;
    if (!reprobe_mode_) {
      static_cast<void>(result.events.push_back(
          error_event(now_ms, core::DiagnosticEventId::driver_failed, error)));
    }
    return result;
  }
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::IoResult Scd30Driver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return bus_->write(identity_.address, bytes);
}

core::IoResult Scd30Driver::write_start_measurement(const std::uint16_t pressure_hpa) noexcept {
  const auto bytes = sensirion::command_with_word({kStartPeriodicMeasurementCommand, pressure_hpa});
  return bus_->write(identity_.address, bytes);
}

bool Scd30Driver::accepts_runtime_input() const noexcept {
  return !calibration_.active() && bus_ != nullptr && phase_ == Phase::normal_poll &&
         (lifecycle_.state() == core::DriverState::initializing ||
          lifecycle_.state() == core::DriverState::operational ||
          lifecycle_.state() == core::DriverState::degraded);
}

std::span<const core::ProbeEndpoint> Scd30Provider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Scd30Provider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.address != kSensorAddress) {
    return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
  }
  endpoint_ = endpoint;
  phase_ = Phase::firmware_command;
  result_ = pending(now_ms);
  return result_;
}

core::ProbeResult Scd30Provider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::firmware_command) {
    const core::OperationStatus status = write_command(bus, kReadFirmwareVersionCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::firmware_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  }
  if (phase_ == Phase::firmware_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    scd30::FirmwareVersion firmware{};
    const scd30::DecodeStatus decode = scd30::decode_firmware(frame, firmware);
    if (decode != scd30::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, decode_status(decode));
    }
    result_.identity.firmware_version = {
        .major = firmware.major,
        .minor = firmware.minor,
        .available = true,
    };
    phase_ = Phase::serial_command;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::serial_command) {
    const core::OperationStatus status = write_command(bus, kReadSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::serial_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  }
  if (phase_ == Phase::serial_response) {
    std::array<std::uint8_t, 48> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    scd30::SerialNumber serial{};
    const scd30::DecodeStatus decode = scd30::decode_serial(frame, serial);
    if (decode != scd30::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, decode_status(decode));
    }
    result_.identity.driver_type = "scd30";
    result_.identity.manufacturer = "Sensirion";
    result_.identity.model = "SCD30";
    result_.identity.manufacturer_serial = core::ManufacturerSerial::from_text(serial.view());
    result_.identity.bus_id = endpoint_.bus_id;
    result_.identity.address = endpoint_.address;
    result_.identity.instance_id = instance_id_for(endpoint_, serial.view());
    return terminal(core::ProbeState::matched, core::OperationStatus::ok);
  }
  return terminal(core::ProbeState::failed, core::OperationStatus::invalid_state);
}

core::ISensorDriver* Scd30Provider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Scd30Provider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  driver_.reset_instance();
}

core::ProbeResult Scd30Provider::pending(
    const core::MonotonicTimeMs next_action_ms) const noexcept {
  core::ProbeResult result = result_;
  result.state = core::ProbeState::pending;
  result.status = core::OperationStatus::pending;
  result.next_action_ms = next_action_ms;
  return result;
}

core::ProbeResult Scd30Provider::terminal(const core::ProbeState state,
                                          const core::OperationStatus status) noexcept {
  phase_ = Phase::terminal;
  result_.state = state;
  result_.status = status;
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

core::OperationStatus Scd30Provider::write_command(core::II2cBus& bus,
                                                   const std::uint16_t command) const noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return core::map_io_status(bus.write(endpoint_.address, bytes).status);
}

core::ProviderRegistryStatus register_scd30_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Scd30Provider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
