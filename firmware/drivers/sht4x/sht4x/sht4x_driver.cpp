#include "sht4x_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <algorithm>
#include <array>
#include <cstdint>

#include "sht4x_protocol.h"

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kReadSerialCommand = 0x89;
constexpr std::uint8_t kHighPrecisionMeasurementCommand = 0xFD;
constexpr std::uint8_t kSoftResetCommand = 0x94;
constexpr core::MonotonicTimeMs kCommandCompletionMs = 11;
constexpr core::MonotonicTimeMs kResetCompletionMs = 10;
constexpr core::MonotonicTimeMs kCadenceMs = 2'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 5'000;
constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kCommandCompletionMs,
    .expected_update_ms = kCadenceMs,
    .warmup_ms = 0,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300'000,
};
constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, 0x44}, {0, 0x45}, {0, 0x46}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::temperature, "sht4x.temperature", core::ValueType::float32, kFreshnessMs,
     "sensirion_sht4x_datasheet_v7_3"},
    {core::CapabilityId::relative_humidity, "sht4x.relative_humidity", core::ValueType::float32,
     kFreshnessMs, "sensirion_sht4x_datasheet_v7_3"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SHT4X_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SHT4X_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SHT4X_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SHT4X_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SHT4X_INPUTS == 0);
#endif

[[nodiscard]] core::OperationStatus decode_status(const sht4x::DecodeStatus status) noexcept {
  switch (status) {
    case sht4x::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case sht4x::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case sht4x::DecodeStatus::crc_mismatch:
      return core::OperationStatus::checksum_mismatch;
    case sht4x::DecodeStatus::zero_serial:
      return core::OperationStatus::no_match;
  }
  return core::OperationStatus::malformed_response;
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

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const bool accuracy_caveat,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::DriverIdentity& identity) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = accuracy_caveat ? core::MetricQuality::degraded : core::MetricQuality::valid,
      .reason = accuracy_caveat ? core::QualityReason::accuracy_not_guaranteed
                                : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {identity.model, identity.instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] bool supported_endpoint(const core::ProbeEndpoint endpoint) noexcept {
  return std::ranges::any_of(kEndpoints, [endpoint](const core::ProbeEndpoint candidate) {
    return candidate.bus_id == endpoint.bus_id && candidate.address == endpoint.address;
  });
}

}  // namespace

Sht4xDriver::Sht4xDriver() noexcept { reset_instance(); }

const core::DriverIdentity& Sht4xDriver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Sht4xDriver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Sht4xDriver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Sht4xDriver::input_descriptors() const noexcept {
  return {};
}

core::DriverInputResult Sht4xDriver::update_input(const core::DriverInputUpdate& update,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(update);
  static_cast<void>(now_ms);
  return {.status = core::OperationStatus::unsupported, .state = core::DriverInputState::rejected};
}

std::span<const core::DriverInputDiagnostic> Sht4xDriver::input_diagnostics() const noexcept {
  return {};
}

core::DriverState Sht4xDriver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Sht4xDriver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  lifecycle_.initializing();
  phase_ = Phase::trigger_measurement;
  next_action_ms_ = now_ms;
  previous_accuracy_caveats_ = 0;
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sht4xDriver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::trigger_measurement || phase_ == Phase::read_measurement) {
    return service_acquisition(now_ms);
  }
  return service_recovery(now_ms);
}

core::DriverDiagnosticSnapshot Sht4xDriver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}

std::span<const core::MaintenanceOperation> Sht4xDriver::maintenance_operations() const noexcept {
  return {};
}

core::OperationStatus Sht4xDriver::maintain(
    const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms,
    const core::MaintenanceParameters /*parameters*/) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Sht4xDriver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  lifecycle_.unavailable();
  core::DriverOperationResult result{};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::shutdown, core::OperationStatus::ok)));
  return result;
}

void Sht4xDriver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.detected();
}

void Sht4xDriver::reset_instance() noexcept {
  bus_ = nullptr;
  identity_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_started_ms_ = 0;
  previous_accuracy_caveats_ = 0;
  lifecycle_.configure(kTimingProfile);
  metrics_.clear();
}

core::DriverOperationResult Sht4xDriver::service_acquisition(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::trigger_measurement) {
    const core::OperationError error = core::map_io_error(
        write_command(kHighPrecisionMeasurementCommand), core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    measurement_started_ms_ = now_ms;
    phase_ = Phase::read_measurement;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandCompletionMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 6> frame{};
  core::OperationError error =
      core::map_io_error(bus_->read(identity_.address, frame), core::OperationContext::measurement);
  sht4x::Measurement measurement{};
  if (error.status == core::OperationStatus::ok) {
    error = core::operation_error(decode_status(sht4x::decode_measurement(frame, measurement)),
                                  core::OperationContext::measurement);
  }
  if (error.status != core::OperationStatus::ok) {
    return acquisition_error(error, now_ms);
  }

  lifecycle_.measurement_accepted(now_ms);
  phase_ = Phase::trigger_measurement;
  next_action_ms_ = core::monotonic_deadline_after(measurement_started_ms_, kCadenceMs);
  metrics_.clear();
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::temperature, measurement.temperature_celsius,
                 (measurement.accuracy_caveats & sht4x::temperature_outside_specified_range) != 0U,
                 now_ms, identity_)));
  static_cast<void>(metrics_.push_back(raw_metric(
      core::CapabilityId::relative_humidity, measurement.relative_humidity_percent,
      (measurement.accuracy_caveats & sht4x::humidity_cropped) != 0U, now_ms, identity_)));
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_,
                                     .metrics = metrics_.values()};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  if (measurement.accuracy_caveats != 0U &&
      measurement.accuracy_caveats != previous_accuracy_caveats_) {
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::measurement_accuracy_not_guaranteed,
              core::OperationStatus::accuracy_not_guaranteed, measurement.accuracy_caveats)));
  }
  previous_accuracy_caveats_ = measurement.accuracy_caveats;
  return result;
}

core::DriverOperationResult Sht4xDriver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::failed_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(kReadSerialCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::failed_serial_read;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandCompletionMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(kSoftResetCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_reset_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kResetCompletionMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_reset_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(kReadSerialCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_serial_read;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandCompletionMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  return complete_serial_check(now_ms);
}

core::DriverOperationResult Sht4xDriver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective directive = lifecycle_.acquisition_failed(error, now_ms);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(
      result.events.push_back(error_event(now_ms, core::DiagnosticEventId::acquisition_error, error,
                                          lifecycle_.diagnostics().consecutive_errors)));
  if (directive.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::trigger_measurement;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCadenceMs);
    result.next_action_ms = next_action_ms_;
    return result;
  }
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  result.next_action_ms = next_action_ms_;
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, directive.recovery_cycle)));
  return result;
}

core::DriverOperationResult Sht4xDriver::fail_recovery(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const bool reprobe = phase_ == Phase::failed_wait || phase_ == Phase::failed_serial_read;
  const core::RecoveryDirective directive = lifecycle_.recovery_failed(error, reprobe);
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_failed, error, directive.recovery_cycle)));
  if (directive.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
    result.next_action_ms = next_action_ms_;
    static_cast<void>(result.events.push_back(
        error_event(now_ms, core::DiagnosticEventId::driver_failed, error)));
    return result;
  }
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::DriverOperationResult Sht4xDriver::complete_serial_check(
    const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint8_t, 6> frame{};
  core::OperationError error =
      core::map_io_error(bus_->read(identity_.address, frame), core::OperationContext::recovery);
  std::uint32_t serial{};
  if (error.status == core::OperationStatus::ok) {
    error = core::operation_error(decode_status(sht4x::decode_serial(frame, serial)),
                                  core::OperationContext::recovery);
  }
  if (error.status == core::OperationStatus::ok &&
      serial != identity_.manufacturer_serial.numeric_value) {
    error =
        core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery);
  }
  if (error.status != core::OperationStatus::ok) {
    return fail_recovery(error, now_ms);
  }

  lifecycle_.recovery_succeeded();
  phase_ = Phase::trigger_measurement;
  next_action_ms_ = now_ms;
  previous_accuracy_caveats_ = 0;
  core::DriverOperationResult result{.status = core::OperationStatus::pending,
                                     .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
  return result;
}

core::IoResult Sht4xDriver::write_command(const std::uint8_t command) noexcept {
  const std::array<std::uint8_t, 1> bytes{command};
  return bus_->write(identity_.address, bytes);
}

std::span<const core::ProbeEndpoint> Sht4xProvider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Sht4xProvider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (!supported_endpoint(endpoint)) {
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

core::ProbeResult Sht4xProvider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::serial_command) {
    const std::array<std::uint8_t, 1> command{kReadSerialCommand};
    const core::IoResult io_result = bus.write(endpoint_.address, command);
    if (io_result.status != core::IoStatus::ok) {
      phase_ = Phase::terminal;
      result_.state = core::ProbeState::failed;
      result_.status = core::map_io_status(io_result.status);
      return result_;
    }
    phase_ = Phase::serial_read;
    result_.next_action_ms = core::monotonic_deadline_after(now_ms, kCommandCompletionMs);
    return result_;
  }

  std::array<std::uint8_t, 6> frame{};
  const core::IoResult io_result = bus.read(endpoint_.address, frame);
  if (io_result.status != core::IoStatus::ok) {
    phase_ = Phase::terminal;
    result_.state = core::ProbeState::failed;
    result_.status = core::map_io_status(io_result.status);
    return result_;
  }
  std::uint32_t serial{};
  const core::OperationStatus status = decode_status(sht4x::decode_serial(frame, serial));
  phase_ = Phase::terminal;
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
              .driver_type = "sht4x",
              .manufacturer = "Sensirion",
              .model = "SHT4x",
              .manufacturer_serial = core::ManufacturerSerial::from_numeric(serial),
              .bus_id = endpoint_.bus_id,
              .address = endpoint_.address,
              .instance_id = serial,
          },
  };
  return result_;
}

core::ISensorDriver* Sht4xProvider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Sht4xProvider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  driver_.reset_instance();
}

core::ProviderRegistryStatus register_sht4x_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sht4xProvider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
