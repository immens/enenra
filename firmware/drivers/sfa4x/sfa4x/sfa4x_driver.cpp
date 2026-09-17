#include "sfa4x_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <array>

#include "enenra/sensors/sensirion_i2c.h"
#include "sfa4x_protocol.h"

namespace enenra::sensors {
namespace {

constexpr core::MonotonicTimeMs kStopSettleMs = 700;
constexpr core::MonotonicTimeMs kFirstMeasurementMs = 700;
constexpr core::MonotonicTimeMs kResponseDelayMs = 1;
constexpr core::MonotonicTimeMs kCadenceMs = 1'000;
constexpr core::MonotonicTimeMs kNotReadyDeadlineMs = 120'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 4'000;
constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kCadenceMs,
    .expected_update_ms = kCadenceMs,
    .warmup_ms = 600'000,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300'000,
};
constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, sfa4x::kAddress}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::formaldehyde, "sfa40.formaldehyde", core::ValueType::float32, kFreshnessMs,
     "sensirion_sfa40_datasheet_v1_0"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SFA4X_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SFA4X_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SFA4X_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SFA4X_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SFA4X_INPUTS == 0);
#endif

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, core::operation_error(status, core::event_context(id)), detail};
}

[[nodiscard]] core::DiagnosticEvent error_event(const core::MonotonicTimeMs now_ms,
                                                const core::DiagnosticEventId id,
                                                const core::OperationError error,
                                                const std::uint32_t detail = 0) noexcept {
  return {
      now_ms, id,
      core::operation_error(error.status, core::event_context(id), error.detail, error.operation),
      detail};
}

[[nodiscard]] core::Metric formaldehyde_metric(const float value, const bool caveat,
                                               const core::MonotonicTimeMs now_ms,
                                               const core::DriverIdentity& identity) noexcept {
  return {
      .capability = core::CapabilityId::formaldehyde,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = caveat ? core::MetricQuality::degraded : core::MetricQuality::valid,
      .reason = caveat ? core::QualityReason::accuracy_not_guaranteed : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {identity.model, identity.instance_id,
                     core::capability_bit(core::CapabilityId::formaldehyde)},
      .has_value = true,
  };
}

}  // namespace

Sfa4xDriver::Sfa4xDriver() noexcept { reset_instance(); }

const core::DriverIdentity& Sfa4xDriver::identity() const noexcept { return identity_; }
std::span<const core::SourceCapabilityDescriptor> Sfa4xDriver::capabilities() const noexcept {
  return kCapabilities;
}
const core::DriverTimingProfile& Sfa4xDriver::timing_profile() const noexcept {
  return kTimingProfile;
}
std::span<const core::DriverInputDescriptor> Sfa4xDriver::input_descriptors() const noexcept {
  return {};
}
core::DriverInputResult Sfa4xDriver::update_input(const core::DriverInputUpdate& /*update*/,
                                                  const core::MonotonicTimeMs /*now_ms*/) noexcept {
  return {.status = core::OperationStatus::unsupported, .state = core::DriverInputState::rejected};
}
std::span<const core::DriverInputDiagnostic> Sfa4xDriver::input_diagnostics() const noexcept {
  return {};
}
core::DriverState Sfa4xDriver::state() const noexcept { return lifecycle_.state(); }
core::DriverDiagnosticSnapshot Sfa4xDriver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}
std::span<const core::MaintenanceOperation> Sfa4xDriver::maintenance_operations() const noexcept {
  return {};
}
core::OperationStatus Sfa4xDriver::maintain(
    const core::MaintenanceOperation /*operation*/, const core::MonotonicTimeMs /*now_ms*/,
    const core::MaintenanceParameters /*parameters*/) noexcept {
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Sfa4xDriver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  lifecycle_.initializing();
  phase_ = Phase::start_command;
  next_action_ms_ = now_ms;
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sfa4xDriver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::start_command) {
    const core::OperationError error = core::map_io_error(write_command(sfa4x::kStartCommand),
                                                          core::OperationContext::initialization);
    if (error.status != core::OperationStatus::ok) {
      const core::RecoveryDirective directive = lifecycle_.begin_recovery(error);
      phase_ = Phase::recovery_stop;
      next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
      core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
      static_cast<void>(result.events.push_back(
          error_event(now_ms, core::DiagnosticEventId::recovery_started, error)));
      return result;
    }
    continuous_started_ms_ = now_ms;
    previous_accuracy_caveat_ = false;
    phase_ = Phase::measure_command;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kFirstMeasurementMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::measure_command) {
    const core::OperationError error =
        core::map_io_error(write_command(sfa4x::kReadCommand), core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    read_command_ms_ = now_ms;
    phase_ = Phase::measure_read;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kResponseDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ != Phase::measure_read) {
    return service_recovery(now_ms);
  }

  std::array<std::uint8_t, 12> frame{};
  core::OperationError error =
      core::map_io_error(bus_->read(identity_.address, frame), core::OperationContext::measurement);
  sfa4x::Measurement measurement{};
  if (error.status == core::OperationStatus::ok) {
    error = core::operation_error(sfa4x::decode_measurement(frame, measurement),
                                  core::OperationContext::measurement);
  }
  if (error.status != core::OperationStatus::ok) {
    return acquisition_error(error, now_ms);
  }
  if (!measurement.ready) {
    if (lifecycle_.state() != core::DriverState::initializing ||
        core::monotonic_elapsed(now_ms, continuous_started_ms_) >= kNotReadyDeadlineMs) {
      return acquisition_error(
          core::operation_error(core::OperationStatus::not_ready, core::OperationContext::readiness,
                                measurement.status),
          now_ms);
    }
    lifecycle_.initialization_measurement_accepted(now_ms);
    phase_ = Phase::measure_command;
    next_action_ms_ = core::monotonic_deadline_after(read_command_ms_, kCadenceMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  lifecycle_.measurement_accepted(now_ms);
  const bool caveat = !measurement.accuracy_guaranteed;
  metrics_.clear();
  static_cast<void>(metrics_.push_back(
      formaldehyde_metric(measurement.formaldehyde_ppb, caveat, now_ms, identity_)));
  phase_ = Phase::measure_command;
  next_action_ms_ = core::monotonic_deadline_after(read_command_ms_, kCadenceMs);
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_,
                                     .metrics = metrics_.values()};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  if (caveat && !previous_accuracy_caveat_) {
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::measurement_accuracy_not_guaranteed,
              core::OperationStatus::accuracy_not_guaranteed, measurement.status)));
  }
  previous_accuracy_caveat_ = caveat;
  return result;
}

core::DriverOperationResult Sfa4xDriver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective directive = lifecycle_.acquisition_failed(error, now_ms);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(
      result.events.push_back(error_event(now_ms, core::DiagnosticEventId::acquisition_error, error,
                                          lifecycle_.diagnostics().consecutive_errors)));
  if (directive.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::measure_command;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCadenceMs);
  } else {
    phase_ = Phase::recovery_stop;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
    static_cast<void>(result.events.push_back(error_event(
        now_ms, core::DiagnosticEventId::recovery_started, error, directive.recovery_cycle)));
  }
  result.next_action_ms = next_action_ms_;
  return result;
}

core::DriverOperationResult Sfa4xDriver::recovery_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const bool reprobe = lifecycle_.state() == core::DriverState::failed;
  const core::RecoveryDirective directive = lifecycle_.recovery_failed(error, reprobe);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_failed, error, directive.recovery_cycle)));
  if (directive.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    static_cast<void>(result.events.push_back(
        error_event(now_ms, core::DiagnosticEventId::driver_failed, error)));
  } else {
    phase_ = Phase::recovery_stop;
  }
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::DriverOperationResult Sfa4xDriver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::recovery_stop || phase_ == Phase::failed_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(sfa4x::kStopCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return recovery_error(error, now_ms);
    }
    phase_ = Phase::recovery_serial_command;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kStopSettleMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_serial_command) {
    const core::OperationError error =
        core::map_io_error(write_command(sfa4x::kSerialCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return recovery_error(error, now_ms);
    }
    phase_ = Phase::recovery_serial_read;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kResponseDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  std::array<std::uint8_t, 9> frame{};
  core::OperationError error =
      core::map_io_error(bus_->read(identity_.address, frame), core::OperationContext::recovery);
  std::uint64_t serial{};
  if (error.status == core::OperationStatus::ok) {
    error = core::operation_error(sfa4x::decode_serial(frame, serial),
                                  core::OperationContext::recovery);
  }
  if (error.status == core::OperationStatus::ok &&
      serial != identity_.manufacturer_serial.numeric_value) {
    error =
        core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery);
  }
  if (error.status != core::OperationStatus::ok) {
    return recovery_error(error, now_ms);
  }
  lifecycle_.recovery_succeeded();
  phase_ = Phase::start_command;
  next_action_ms_ = now_ms;
  core::DriverOperationResult result{.status = core::OperationStatus::pending,
                                     .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
  return result;
}

core::DriverOperationResult Sfa4xDriver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  core::OperationError error{};
  if (bus_ != nullptr && phase_ != Phase::inactive) {
    error =
        core::map_io_error(write_command(sfa4x::kStopCommand), core::OperationContext::shutdown);
  }
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  lifecycle_.unavailable();
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(
      result.events.push_back(error_event(now_ms, core::DiagnosticEventId::shutdown, error)));
  return result;
}

void Sfa4xDriver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.detected();
}

void Sfa4xDriver::reset_instance() noexcept {
  bus_ = nullptr;
  identity_ = {};
  lifecycle_.configure(kTimingProfile);
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  continuous_started_ms_ = 0;
  read_command_ms_ = 0;
  previous_accuracy_caveat_ = false;
  metrics_.clear();
}

core::IoResult Sfa4xDriver::write_command(const std::uint16_t command) noexcept {
  return bus_->write(identity_.address, sensirion::command_bytes(command));
}

std::span<const core::ProbeEndpoint> Sfa4xProvider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Sfa4xProvider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.bus_id != kEndpoints[0].bus_id || endpoint.address != kEndpoints[0].address) {
    result_ = {.state = core::ProbeState::no_match, .status = core::OperationStatus::no_match};
    return result_;
  }
  endpoint_ = endpoint;
  phase_ = Phase::serial_command;
  result_ = {.state = core::ProbeState::pending,
             .status = core::OperationStatus::pending,
             .next_action_ms = now_ms};
  return result_;
}

core::ProbeResult Sfa4xProvider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::stop || phase_ == Phase::serial_command) {
    const auto command = phase_ == Phase::stop ? sfa4x::kStopCommand : sfa4x::kSerialCommand;
    const core::IoResult io = bus.write(endpoint_.address, sensirion::command_bytes(command));
    if (io.status != core::IoStatus::ok) {
      if (phase_ == Phase::serial_command && io.status == core::IoStatus::nack &&
          !stop_attempted_) {
        phase_ = Phase::stop;
        result_.next_action_ms = now_ms;
        return result_;
      }
      phase_ = Phase::terminal;
      result_.state = core::ProbeState::failed;
      result_.status = core::map_io_status(io.status);
      return result_;
    }
    const bool stopped = phase_ == Phase::stop;
    stop_attempted_ = stop_attempted_ || stopped;
    phase_ = stopped ? Phase::serial_command : Phase::serial_read;
    result_.next_action_ms =
        core::monotonic_deadline_after(now_ms, stopped ? kStopSettleMs : kResponseDelayMs);
    return result_;
  }
  std::array<std::uint8_t, 9> frame{};
  const core::IoResult io = bus.read(endpoint_.address, frame);
  if (io.status == core::IoStatus::nack && !stop_attempted_) {
    phase_ = Phase::stop;
    result_.next_action_ms = now_ms;
    return result_;
  }
  phase_ = Phase::terminal;
  if (io.status != core::IoStatus::ok) {
    result_.state = core::ProbeState::failed;
    result_.status = core::map_io_status(io.status);
    return result_;
  }
  std::uint64_t serial{};
  const core::OperationStatus status = sfa4x::decode_serial(frame, serial);
  if (status != core::OperationStatus::ok) {
    result_.state = status == core::OperationStatus::no_match ? core::ProbeState::no_match
                                                              : core::ProbeState::failed;
    result_.status = status;
    return result_;
  }
  result_ = {
      .state = core::ProbeState::matched,
      .status = core::OperationStatus::ok,
      .identity =
          {
              .driver_type = "sfa4x",
              .manufacturer = "Sensirion",
              .model = "SFA40",
              .manufacturer_serial = core::ManufacturerSerial::from_numeric(serial),
              .bus_id = endpoint_.bus_id,
              .address = endpoint_.address,
              .instance_id = serial,
          },
  };
  return result_;
}

core::ISensorDriver* Sfa4xProvider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Sfa4xProvider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  stop_attempted_ = false;
  driver_.reset_instance();
}

core::ProviderRegistryStatus register_sfa4x_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sfa4xProvider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
