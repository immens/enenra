#include "scd4x_driver.h"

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
#include "scd4x_protocol.h"

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kSensorAddress = 0x62;
constexpr std::uint16_t kWakeUpCommand = 0x36F6;
constexpr std::uint16_t kStopPeriodicMeasurementCommand = 0x3F86;
constexpr std::uint16_t kReinitCommand = 0x3646;
constexpr std::uint16_t kGetSerialNumberCommand = 0x3682;
constexpr std::uint16_t kGetSensorVariantCommand = 0x202F;
constexpr std::uint16_t kGetAutomaticSelfCalibrationCommand = 0x2313;
constexpr std::uint16_t kStartPeriodicMeasurementCommand = 0x21B1;
constexpr std::uint16_t kGetDataReadyStatusCommand = 0xE4B8;
constexpr std::uint16_t kReadMeasurementCommand = 0xEC05;
constexpr std::uint16_t kSetAmbientPressureCommand = 0xE000;
constexpr std::uint16_t kDataReadyMask = 0x07FF;
constexpr core::MonotonicTimeMs kCommandDelayMs = 1;
constexpr core::MonotonicTimeMs kWakeUpDelayMs = 30;
constexpr core::MonotonicTimeMs kStopDelayMs = 500;
constexpr core::MonotonicTimeMs kReinitDelayMs = 30;
constexpr core::MonotonicTimeMs kPollIntervalMs = 1'000;
constexpr core::MonotonicTimeMs kReadinessProgressTimeoutMs = 15'000;
constexpr core::MonotonicTimeMs kWarmupMs = 120'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;
constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kPollIntervalMs,
    .expected_update_ms = 5'000,
    .warmup_ms = kWarmupMs,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = kFailedReprobeMs,
};
constexpr core::MonotonicTimeMs kPressureMaximumAgeMs = 3'000;
constexpr core::MonotonicTimeMs kPressureApplicationIntervalMs = 60'000;
constexpr auto kInputDescriptors = std::to_array<core::DriverInputDescriptor>({{
    .capability = core::CapabilityId::atmospheric_pressure,
    .purpose = core::DriverInputPurpose::runtime_compensation,
    .requirement = core::DriverInputRequirement::optional,
    .quality_policy = core::DriverInputQualityPolicy::valid_only,
    .maximum_age_ms = kPressureMaximumAgeMs,
    .minimum_application_interval_ms = kPressureApplicationIntervalMs,
    .minimum_value = 700.0F,
    .maximum_value = 1'200.0F,
}});

constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, kSensorAddress}});

[[nodiscard]] constexpr std::array<core::SourceCapabilityDescriptor, 3> make_capabilities(
    const std::string_view co2_source_id, const std::string_view temperature_source_id,
    const std::string_view humidity_source_id, const std::string_view evidence_id) noexcept {
  return {{
      {
          .capability = core::CapabilityId::carbon_dioxide,
          .source_id = co2_source_id,
          .value_type = core::ValueType::float32,
          .freshness_ms = 15'000,
          .evidence_id = evidence_id,
      },
      {
          .capability = core::CapabilityId::temperature,
          .source_id = temperature_source_id,
          .value_type = core::ValueType::float32,
          .freshness_ms = 15'000,
          .evidence_id = evidence_id,
      },
      {
          .capability = core::CapabilityId::relative_humidity,
          .source_id = humidity_source_id,
          .value_type = core::ValueType::float32,
          .freshness_ms = 15'000,
          .evidence_id = evidence_id,
      },
  }};
}

constexpr auto kScd40Capabilities =
    make_capabilities("scd40.carbon_dioxide", "scd40.temperature", "scd40.relative_humidity",
                      "sensirion_scd4x_datasheet_d1");
constexpr auto kScd41Capabilities =
    make_capabilities("scd41.carbon_dioxide", "scd41.temperature", "scd41.relative_humidity",
                      "sensirion_scd4x_datasheet_d1");
constexpr auto kScd42Capabilities =
    make_capabilities("scd42.carbon_dioxide", "scd42.temperature", "scd42.relative_humidity",
                      "sensirion_scd42_datasheet_d1_2022");
constexpr auto kScd43Capabilities =
    make_capabilities("scd43.carbon_dioxide", "scd43.temperature", "scd43.relative_humidity",
                      "sensirion_scd4x_datasheet_d1");

[[nodiscard]] std::span<const core::SourceCapabilityDescriptor> capabilities_for(
    const scd4x::Variant variant) noexcept {
  switch (variant) {
    case scd4x::Variant::scd40:
      return kScd40Capabilities;
    case scd4x::Variant::scd41:
      return kScd41Capabilities;
    case scd4x::Variant::scd42:
      return kScd42Capabilities;
    case scd4x::Variant::scd43:
      return kScd43Capabilities;
    case scd4x::Variant::unknown:
      return {};
  }
  return {};
}

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SCD4X_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SCD4X_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SCD4X_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SCD4X_SOURCES == kScd41Capabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SCD4X_INPUTS == kInputDescriptors.size());
#endif

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::MetricQuality quality,
                                      const std::string_view producer_id,
                                      const std::uint64_t instance_id) noexcept {
  return core::Metric{
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = quality,
      .reason = quality == core::MetricQuality::degraded ? core::QualityReason::warming_up
                                                         : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {producer_id, instance_id, core::capability_bit(capability)},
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

[[nodiscard]] bool valid_measurement(const scd4x::Measurement& measurement) noexcept {
  return measurement.co2_ppm <= 40'000U && measurement.temperature_milli_celsius >= -10'000 &&
         measurement.temperature_milli_celsius <= 60'000 &&
         measurement.relative_humidity_milli_percent >= 0 &&
         measurement.relative_humidity_milli_percent <= 100'000;
}

[[nodiscard]] core::OperationStatus decode_status(const sensirion::DecodeStatus status) noexcept {
  switch (status) {
    case sensirion::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case sensirion::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case sensirion::DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
  }
  return core::OperationStatus::malformed_response;
}

}  // namespace

const core::DriverIdentity& Scd4xDriver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Scd4xDriver::capabilities() const noexcept {
  return capabilities_for(variant_);
}

const core::DriverTimingProfile& Scd4xDriver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Scd4xDriver::input_descriptors() const noexcept {
  return kInputDescriptors;
}

core::DriverInputResult Scd4xDriver::update_input(const core::DriverInputUpdate& update,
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
      update.metric.value.float32_value >= 700.0F && update.metric.value.float32_value <= 1'200.0F;
  if (!valid_metric) {
    pressure_input_.state = core::DriverInputState::rejected;
    pressure_input_.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                        core::OperationContext::runtime_input);
    return {
        .status = pressure_input_.last_result.status,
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
  pressure_input_.last_result = core::map_io_error(write_ambient_pressure(pressure_hpa),
                                                   core::OperationContext::runtime_input);
  if (pressure_input_.last_result.status != core::OperationStatus::ok) {
    pressure_input_.state = core::DriverInputState::apply_failed;
    return {
        .status = pressure_input_.last_result.status,
        .state = core::DriverInputState::apply_failed,
        .next_action_ms = core::monotonic_deadline_after(now_ms, kPressureApplicationIntervalMs)};
  }
  pressure_input_.state = core::DriverInputState::active;
  next_action_ms_ =
      std::max(next_action_ms_, core::monotonic_deadline_after(now_ms, kCommandDelayMs));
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

std::span<const core::DriverInputDiagnostic> Scd4xDriver::input_diagnostics() const noexcept {
  return {&pressure_input_, 1};
}

core::DriverState Scd4xDriver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Scd4xDriver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  const core::OperationError error = core::map_io_error(
      write_command(kStartPeriodicMeasurementCommand), core::OperationContext::initialization);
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
  phase_ = Phase::normal_poll;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kPollIntervalMs);
  measurement_progress_ms_ = now_ms;
  has_warmup_start_ = false;
  return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd4xDriver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start && !calibration_.active()) {
    calibration_.read_asc(now_ms);
    asc_read_pending_ = true;
    phase_ = Phase::calibration;
  }
  if (calibration_.active() && (phase_ == Phase::normal_poll || phase_ == Phase::calibration)) {
    const auto previous = calibration_.diagnostic().state;
    const bool operation_active =
        previous == core::MaintenanceState::accepted || previous == core::MaintenanceState::running;
    const bool released = calibration_.service(*bus_, identity_.address, now_ms);
    if (released) {
      if (operation_active && calibration_.diagnostic().state == core::MaintenanceState::failed) {
        static_cast<void>(lifecycle_.begin_recovery(calibration_.diagnostic().last_result));
        phase_ = Phase::recovery_wait;
        next_action_ms_ = now_ms;
        return {.status = calibration_.diagnostic().last_result.status,
                .next_action_ms = next_action_ms_};
      }
      if (asc_read_pending_) {
        asc_read_pending_ = false;
        phase_ = Phase::recovery_start;
        return service_recovery(now_ms);
      }
      phase_ = Phase::normal_poll;
      measurement_progress_ms_ = now_ms;
      next_action_ms_ =
          core::monotonic_deadline_after(now_ms, kTimingProfile.expected_update_ms + 6U);
      if (operation_active) {
        has_applied_pressure_ = false;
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

core::DriverDiagnosticSnapshot Scd4xDriver::diagnostics() const noexcept {
  auto result = lifecycle_.diagnostics();
  result.automatic_calibration = calibration_.asc();
  result.maintenance = calibration_.diagnostic();
  result.maintenance.available =
      calibration_.ready_for_request() && lifecycle_.state() == core::DriverState::operational;
  return result;
}

std::span<const core::MaintenanceOperation> Scd4xDriver::maintenance_operations() const noexcept {
  static constexpr std::array operations{core::MaintenanceOperation::set_automatic_self_calibration,
                                         core::MaintenanceOperation::forced_recalibration,
                                         core::MaintenanceOperation::factory_reset};
  return operations;
}

core::OperationStatus Scd4xDriver::maintain(const core::MaintenanceOperation operation,
                                            const core::MonotonicTimeMs now_ms,
                                            const core::MaintenanceParameters parameters) noexcept {
  if (operation != core::MaintenanceOperation::set_automatic_self_calibration &&
      operation != core::MaintenanceOperation::forced_recalibration &&
      operation != core::MaintenanceOperation::factory_reset) {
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

core::DriverOperationResult Scd4xDriver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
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

void Scd4xDriver::configure(
    core::II2cBus& bus, const core::DriverIdentity identity, const scd4x::Variant variant,
    const core::AutomaticCalibrationDiagnostic automatic_calibration) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  variant_ = variant;
  calibration_.seed_asc(automatic_calibration.enabled, automatic_calibration.checked_ms);
  lifecycle_.detected();
}

void Scd4xDriver::reset_instance() noexcept {
  calibration_.reset();
  asc_read_pending_ = false;
  lifecycle_.configure(kTimingProfile);
  bus_ = nullptr;
  identity_ = {};
  variant_ = scd4x::Variant::unknown;
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_progress_ms_ = 0;
  warmup_started_ms_ = 0;
  has_warmup_start_ = false;
  reprobe_mode_ = false;
  applied_pressure_hpa_ = 0;
  has_applied_pressure_ = false;
  pressure_input_ = {.capability = core::CapabilityId::atmospheric_pressure};
}

core::DriverOperationResult Scd4xDriver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_poll) {
    const core::OperationError error = core::map_io_error(write_command(kGetDataReadyStatusCommand),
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
    std::array<std::uint16_t, 1> words{};
    const core::OperationStatus decode = decode_status(sensirion::decode_words(frame, words));
    if (decode != core::OperationStatus::ok) {
      return acquisition_error(core::operation_error(decode, core::OperationContext::measurement),
                               now_ms);
    }
    if ((words[0] & kDataReadyMask) == 0U) {
      if (core::monotonic_elapsed(now_ms, measurement_progress_ms_) > kReadinessProgressTimeoutMs) {
        return acquisition_error(core::operation_error(core::OperationStatus::timeout,
                                                       core::OperationContext::readiness),
                                 now_ms);
      }
      lifecycle_.communication_succeeded();
      phase_ = Phase::normal_poll;
      next_action_ms_ = core::monotonic_deadline_after(now_ms, kPollIntervalMs);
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

  std::array<std::uint8_t, 9> frame{};
  const core::IoResult io_result = bus_->read(identity_.address, frame);
  if (io_result.status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                             now_ms);
  }
  return accepted_measurement(frame, now_ms);
}

// The recovery sequence is deliberately split into bounded scheduler steps.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::DriverOperationResult Scd4xDriver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::failed_wait) {
    reprobe_mode_ = true;
    phase_ = Phase::recovery_wait;
  }
  if (phase_ == Phase::recovery_wait) {
    static_cast<void>(write_command(kWakeUpCommand));
    phase_ = Phase::recovery_stop;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kWakeUpDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_stop) {
    static_cast<void>(write_command(kStopPeriodicMeasurementCommand));
    phase_ = Phase::recovery_reinit;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kStopDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_reinit) {
    calibration_.invalidate_asc();
    const core::OperationError error =
        core::map_io_error(write_command(kReinitCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = reprobe_mode_ ? Phase::reprobe_variant_command : Phase::recovery_start;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kReinitDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_variant_command) {
    const core::OperationError error = core::map_io_error(write_command(kGetSensorVariantCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_variant_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_variant_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    std::array<std::uint16_t, 1> words{};
    const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
    if (decode != sensirion::DecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::recovery), now_ms);
    }
    if (scd4x::variant_from_raw(words[0]) != variant_) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
    }
    phase_ = Phase::reprobe_serial_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_command) {
    const core::OperationError error = core::map_io_error(write_command(kGetSerialNumberCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_serial_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_response) {
    std::array<std::uint8_t, 9> frame{};
    const core::IoResult io_result = bus_->read(identity_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_error(io_result, core::OperationContext::recovery), now_ms);
    }
    std::array<std::uint16_t, 3> words{};
    const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
    if (decode != sensirion::DecodeStatus::ok) {
      return fail_recovery(
          core::operation_error(decode_status(decode), core::OperationContext::recovery), now_ms);
    }
    const std::uint64_t serial = static_cast<std::uint64_t>(words[0]) << 32U |
                                 static_cast<std::uint64_t>(words[1]) << 16U | words[2];
    if (core::ManufacturerSerial::from_numeric(serial) != identity_.manufacturer_serial) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
    }
    phase_ = Phase::recovery_start;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start) {
    has_applied_pressure_ = false;
    const core::OperationError error = core::map_io_error(
        write_command(kStartPeriodicMeasurementCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    lifecycle_.recovery_succeeded();
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kPollIntervalMs);
    measurement_progress_ms_ = now_ms;
    has_warmup_start_ = false;
    reprobe_mode_ = false;
    core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd4xDriver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  calibration_.abort(error, now_ms);
  const core::RecoveryDirective recovery = lifecycle_.acquisition_failed(error, now_ms);
  const std::uint32_t error_count = lifecycle_.diagnostics().consecutive_errors;
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(
      error_event(now_ms, core::DiagnosticEventId::acquisition_error, error, error_count)));
  if (recovery.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kPollIntervalMs);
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

core::DriverOperationResult Scd4xDriver::fail_recovery(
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

core::DriverOperationResult Scd4xDriver::accepted_measurement(
    const std::span<const std::uint8_t> frame, const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint16_t, 3> words{};
  const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
  if (decode != sensirion::DecodeStatus::ok) {
    return acquisition_error(
        core::operation_error(decode_status(decode), core::OperationContext::measurement), now_ms);
  }

  const scd4x::Measurement measurement = scd4x::convert_measurement({
      .co2_ppm = words[0],
      .temperature = words[1],
      .relative_humidity = words[2],
  });
  if (!valid_measurement(measurement)) {
    return acquisition_error(core::operation_error(core::OperationStatus::invalid_measurement,
                                                   core::OperationContext::measurement),
                             now_ms);
  }

  if (!has_warmup_start_) {
    warmup_started_ms_ = now_ms;
    has_warmup_start_ = true;
  }
  const core::MetricQuality quality =
      (now_ms < warmup_started_ms_ ||
       core::monotonic_elapsed(now_ms, warmup_started_ms_) < kWarmupMs)
          ? core::MetricQuality::degraded
          : core::MetricQuality::valid;
  lifecycle_.measurement_accepted(now_ms);
  calibration_.sample_accepted(now_ms);
  measurement_progress_ms_ = now_ms;
  phase_ = Phase::normal_poll;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kPollIntervalMs);

  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_};
  metrics_.clear();
  const std::string_view producer_id = scd4x::producer_id(variant_);
  static_cast<void>(metrics_.push_back(raw_metric(core::CapabilityId::carbon_dioxide,
                                                  static_cast<float>(measurement.co2_ppm), now_ms,
                                                  quality, producer_id, identity_.instance_id)));
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::temperature,
                 static_cast<float>(measurement.temperature_milli_celsius) / 1'000.0F, now_ms,
                 quality, producer_id, identity_.instance_id)));
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::relative_humidity,
                 static_cast<float>(measurement.relative_humidity_milli_percent) / 1'000.0F, now_ms,
                 quality, producer_id, identity_.instance_id)));
  result.metrics = metrics_.values();
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  return result;
}

core::IoResult Scd4xDriver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return bus_->write(identity_.address, bytes);
}

core::IoResult Scd4xDriver::write_ambient_pressure(const std::uint16_t pressure_hpa) noexcept {
  const auto bytes = sensirion::command_with_word({kSetAmbientPressureCommand, pressure_hpa});
  return bus_->write(identity_.address, bytes);
}

bool Scd4xDriver::accepts_runtime_input() const noexcept {
  return !calibration_.active() && bus_ != nullptr && phase_ == Phase::normal_poll &&
         (lifecycle_.state() == core::DriverState::initializing ||
          lifecycle_.state() == core::DriverState::operational ||
          lifecycle_.state() == core::DriverState::degraded);
}

std::span<const core::ProbeEndpoint> Scd4xProvider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Scd4xProvider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.address != kSensorAddress) {
    return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
  }
  endpoint_ = endpoint;
  phase_ = Phase::wake;
  result_ = pending(now_ms);
  return result_;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::ProbeResult Scd4xProvider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::wake) {
    static_cast<void>(write_command(bus, kWakeUpCommand));
    phase_ = Phase::stop;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kWakeUpDelayMs));
  }
  if (phase_ == Phase::stop) {
    static_cast<void>(write_command(bus, kStopPeriodicMeasurementCommand));
    phase_ = Phase::reinit;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kStopDelayMs));
  }
  if (phase_ == Phase::reinit) {
    const core::OperationStatus status = write_command(bus, kReinitCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::variant_command;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kReinitDelayMs));
  }
  if (phase_ == Phase::variant_command) {
    const core::OperationStatus status = write_command(bus, kGetSensorVariantCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::variant_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  }
  if (phase_ == Phase::variant_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    std::array<std::uint16_t, 1> words{};
    const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
    if (decode != sensirion::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, decode_status(decode));
    }
    variant_ = scd4x::variant_from_raw(words[0]);
    if (variant_ == scd4x::Variant::unknown) {
      return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
    }
    phase_ = Phase::serial_command;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::serial_command) {
    const core::OperationStatus status = write_command(bus, kGetSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::serial_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  }
  if (phase_ == Phase::serial_response) {
    std::array<std::uint8_t, 9> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    std::array<std::uint16_t, 3> words{};
    const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
    if (decode != sensirion::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, decode_status(decode));
    }
    const std::uint64_t serial = static_cast<std::uint64_t>(words[0]) << 32U |
                                 static_cast<std::uint64_t>(words[1]) << 16U | words[2];
    result_.identity = {
        .driver_type = "scd4x",
        .manufacturer = "Sensirion",
        .model = scd4x::model_name(variant_),
        .manufacturer_serial = core::ManufacturerSerial::from_numeric(serial),
        .bus_id = endpoint_.bus_id,
        .address = endpoint_.address,
        .instance_id = serial,
    };
    phase_ = Phase::asc_command;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::asc_command) {
    const core::OperationStatus status = write_command(bus, kGetAutomaticSelfCalibrationCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::asc_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kCommandDelayMs));
  }
  if (phase_ == Phase::asc_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoResult io_result = bus.read(endpoint_.address, frame);
    if (io_result.status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_result.status));
    }
    std::array<std::uint16_t, 1> words{};
    const sensirion::DecodeStatus decode = sensirion::decode_words(frame, words);
    if (decode != sensirion::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, decode_status(decode));
    }
    if (words[0] > 1U) {
      return terminal(core::ProbeState::failed, core::OperationStatus::malformed_response);
    }
    result_.automatic_calibration = {.checked_ms = now_ms,
                                     .last_read_error = {},
                                     .supported = true,
                                     .available = true,
                                     .enabled = words[0] != 0U};
    return terminal(core::ProbeState::matched, core::OperationStatus::ok);
  }
  return terminal(core::ProbeState::failed, core::OperationStatus::invalid_state);
}

core::ISensorDriver* Scd4xProvider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity, variant_, result_.automatic_calibration);
  return &driver_;
}

void Scd4xProvider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  variant_ = scd4x::Variant::unknown;
  driver_.reset_instance();
}

core::ProbeResult Scd4xProvider::pending(
    const core::MonotonicTimeMs next_action_ms) const noexcept {
  core::ProbeResult result = result_;
  result.state = core::ProbeState::pending;
  result.status = core::OperationStatus::pending;
  result.next_action_ms = next_action_ms;
  return result;
}

core::ProbeResult Scd4xProvider::terminal(const core::ProbeState state,
                                          const core::OperationStatus status) noexcept {
  phase_ = Phase::terminal;
  result_.state = state;
  result_.status = status;
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

core::OperationStatus Scd4xProvider::write_command(core::II2cBus& bus,
                                                   const std::uint16_t command) const noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return core::map_io_status(bus.write(endpoint_.address, bytes).status);
}

core::ProviderRegistryStatus register_scd4x_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Scd4xProvider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
