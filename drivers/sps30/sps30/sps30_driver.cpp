#include "sps30_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "aqi/sensors/sensirion_i2c.h"
#include "sps30_protocol.h"

namespace aqi::sensors {
namespace {

constexpr std::uint8_t kSensorAddress = 0x69;
constexpr std::uint16_t kStartMeasurementCommand = 0x0010;
constexpr std::uint16_t kStopMeasurementCommand = 0x0104;
constexpr std::uint16_t kReadDataReadyCommand = 0x0202;
constexpr std::uint16_t kReadMeasurementCommand = 0x0300;
constexpr std::uint16_t kReadProductTypeCommand = 0xD002;
constexpr std::uint16_t kReadSerialNumberCommand = 0xD033;
constexpr std::uint16_t kFloatOutputFormat = 0x0300;
constexpr core::MonotonicTimeMs kCommandDelayMs = 20;
constexpr core::MonotonicTimeMs kMeasurementIntervalMs = 1'000;
constexpr core::MonotonicTimeMs kWarmupMs = 30'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 3'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;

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
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::pm_mass_concentration_1_0, "sps30.pm_mass_concentration_1_0",
     core::ValueType::float32, 0.0F, 1'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_2_5, "sps30.pm_mass_concentration_2_5",
     core::ValueType::float32, 0.0F, 1'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_4_0, "sps30.pm_mass_concentration_4_0",
     core::ValueType::float32, 0.0F, 1'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_mass_concentration_10, "sps30.pm_mass_concentration_10",
     core::ValueType::float32, 0.0F, 1'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_0_5, "sps30.pm_number_concentration_0_5",
     core::ValueType::float32, 0.0F, 3'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_1_0, "sps30.pm_number_concentration_1_0",
     core::ValueType::float32, 0.0F, 3'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_2_5, "sps30.pm_number_concentration_2_5",
     core::ValueType::float32, 0.0F, 3'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_4_0, "sps30.pm_number_concentration_4_0",
     core::ValueType::float32, 0.0F, 3'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::pm_number_concentration_10, "sps30.pm_number_concentration_10",
     core::ValueType::float32, 0.0F, 3'000.0F, kFreshnessMs, 30'000,
     "sensirion_sps30_datasheet_v2"},
    {core::CapabilityId::typical_particle_size, "sps30.typical_particle_size",
     core::ValueType::float32, 0.0F, 10.0F, kFreshnessMs, 30'000, "sensirion_sps30_datasheet_v2"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_AQI_CAPACITY_SPS30_PROVIDERS == 1);
static_assert(CONFIG_AQI_CAPACITY_SPS30_INSTANCES == 1);
static_assert(CONFIG_AQI_CAPACITY_SPS30_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_AQI_CAPACITY_SPS30_SOURCES == kCapabilities.size());
static_assert(CONFIG_AQI_CAPACITY_SPS30_INPUTS == 0);
#endif

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::MetricQuality quality,
                                      const std::uint64_t instance_id) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = quality,
      .reason = quality == core::MetricQuality::degraded ? core::QualityReason::warming_up
                                                         : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {"sps30", instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, status, detail};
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
  const core::OperationStatus status = write_start_measurement();
  if (status != core::OperationStatus::ok) {
    const core::RecoveryDirective recovery = lifecycle_.begin_recovery(status);
    phase_ = Phase::recovery_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
    core::DriverOperationResult result{.status = status, .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_started, status, recovery.recovery_cycle)));
    return result;
  }
  lifecycle_.initializing();
  measurement_started_ms_ = now_ms;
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
  if (phase_ == Phase::normal_poll || phase_ == Phase::normal_ready_response ||
      phase_ == Phase::normal_measurement_response) {
    return service_normal(now_ms);
  }
  return service_recovery(now_ms);
}

core::DriverDiagnosticSnapshot Sps30Driver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}

std::span<const core::MaintenanceOperation> Sps30Driver::maintenance_operations() const noexcept {
  return {};
}

core::OperationStatus Sps30Driver::maintain(const core::MaintenanceOperation operation,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Sps30Driver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state};
  }
  const core::OperationStatus status = write_command(kStopMeasurementCommand);
  lifecycle_.unavailable();
  phase_ = Phase::inactive;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::shutdown, status)));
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
  reprobe_mode_ = false;
  metrics_.clear();
}

core::DriverOperationResult Sps30Driver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_poll) {
    const core::OperationStatus status = write_command(kReadDataReadyCommand);
    if (status != core::OperationStatus::ok) {
      return acquisition_error(status, now_ms);
    }
    phase_ = Phase::normal_ready_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::normal_ready_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return acquisition_error(core::map_io_status(io_status), now_ms);
    }
    bool data_ready{};
    if (sps30::decode_data_ready(frame, data_ready) != sensirion::DecodeStatus::ok) {
      return acquisition_error(core::OperationStatus::invalid_response, now_ms);
    }
    if (!data_ready) {
      phase_ = Phase::normal_poll;
      next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
      return {.status = core::OperationStatus::not_ready, .next_action_ms = next_action_ms_};
    }
    const core::OperationStatus status = write_command(kReadMeasurementCommand);
    if (status != core::OperationStatus::ok) {
      return acquisition_error(status, now_ms);
    }
    phase_ = Phase::normal_measurement_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 60> frame{};
  const core::IoStatus io_status = bus_->read(identity_.address, frame);
  if (io_status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_status(io_status), now_ms);
  }
  return accepted_measurement(frame, now_ms);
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
    const core::OperationStatus status = write_command(kReadProductTypeCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = Phase::reprobe_product_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_product_response) {
    std::array<std::uint8_t, 12> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_status(io_status), now_ms);
    }
    if (sps30::decode_product_type(frame) != sps30::IdentityDecodeStatus::ok) {
      return fail_recovery(core::OperationStatus::invalid_response, now_ms);
    }
    phase_ = Phase::reprobe_serial_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_command) {
    const core::OperationStatus status = write_command(kReadSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = Phase::reprobe_serial_response;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_response) {
    std::array<std::uint8_t, 48> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_status(io_status), now_ms);
    }
    std::uint64_t serial{};
    if (sps30::decode_serial_number(frame, serial) != sps30::IdentityDecodeStatus::ok ||
        core::ManufacturerSerial::from_numeric(serial) != identity_.manufacturer_serial) {
      return fail_recovery(core::OperationStatus::invalid_response, now_ms);
    }
    reprobe_mode_ = false;
    phase_ = Phase::recovery_wait;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_wait) {
    const core::OperationStatus status = write_command(kStopMeasurementCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = Phase::recovery_start;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kCommandDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start) {
    const core::OperationStatus status = write_start_measurement();
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    measurement_started_ms_ = now_ms;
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
  if (sps30::decode_measurement(frame, measurement) != sensirion::DecodeStatus::ok ||
      !sps30::valid_measurement(measurement)) {
    return acquisition_error(core::OperationStatus::invalid_response, now_ms);
  }

  const bool initializing = now_ms < measurement_started_ms_ ||
                            core::monotonic_elapsed(now_ms, measurement_started_ms_) < kWarmupMs;
  if (initializing) {
    lifecycle_.initialization_measurement_accepted(now_ms);
  } else {
    lifecycle_.measurement_accepted(now_ms);
  }
  phase_ = Phase::normal_poll;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);

  const core::MetricQuality quality =
      initializing ? core::MetricQuality::degraded : core::MetricQuality::valid;
  metrics_.clear();
  for (std::size_t index = 0; index < measurement.values.size(); ++index) {
    static_cast<void>(
        metrics_.push_back(raw_metric(kCapabilities[index].capability, measurement.values[index],
                                      now_ms, quality, identity_.instance_id)));
  }
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_,
                                     .metrics = metrics_.values()};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  return result;
}

core::DriverOperationResult Sps30Driver::acquisition_error(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.acquisition_failed(status);
  core::DriverOperationResult result{.status = status};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::acquisition_error, status,
                                    lifecycle_.diagnostics().consecutive_errors)));
  if (recovery.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::normal_poll;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
    result.next_action_ms = next_action_ms_;
    return result;
  }
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_started, status, recovery.recovery_cycle)));
  return result;
}

core::DriverOperationResult Sps30Driver::fail_recovery(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.recovery_failed(status, reprobe_mode_);
  core::DriverOperationResult result{.status = status};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_failed, status, recovery.recovery_cycle)));
  if (recovery.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
    result.next_action_ms = next_action_ms_;
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::driver_failed, status)));
    return result;
  }
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, recovery.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::OperationStatus Sps30Driver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return core::map_io_status(bus_->write(identity_.address, bytes));
}

core::OperationStatus Sps30Driver::write_start_measurement() noexcept {
  const auto bytes = sensirion::command_with_word({kStartMeasurementCommand, kFloatOutputFormat});
  return core::map_io_status(bus_->write(identity_.address, bytes));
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
    const core::IoStatus io_status = bus.read(endpoint_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_status));
    }
    if (sps30::decode_product_type(frame) != sps30::IdentityDecodeStatus::ok) {
      return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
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
    const core::IoStatus io_status = bus.read(endpoint_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_status));
    }
    std::uint64_t serial{};
    if (sps30::decode_serial_number(frame, serial) != sps30::IdentityDecodeStatus::ok) {
      return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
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
  return core::map_io_status(bus.write(endpoint_.address, bytes));
}

core::ProviderRegistryStatus register_sps30_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sps30Provider provider;
  return registry.register_provider(provider);
}

}  // namespace aqi::sensors
