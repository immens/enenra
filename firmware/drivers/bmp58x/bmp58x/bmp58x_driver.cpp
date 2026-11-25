#include "bmp58x_driver.h"

#include <algorithm>

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kChipIdRegister = 0x01;
constexpr std::uint8_t kChipId = 0x50;
constexpr std::uint8_t kInterruptSource = 0x15;
constexpr std::uint8_t kDataRegister = 0x1D;
constexpr std::uint8_t kInterruptStatus = 0x27;
constexpr std::uint8_t kOversampling = 0x36;
constexpr std::uint8_t kMode = 0x37;
constexpr std::uint8_t kCommand = 0x7E;
constexpr std::uint8_t kSoftReset = 0xB6;
constexpr std::uint8_t kPressureEnabledOsr1 = 0x40;
constexpr std::uint8_t kStandbyMode = 0xF0;  // Deep standby disabled, ODR 1 Hz field.
constexpr std::uint8_t kForcedMode = kStandbyMode | 0x02U;
constexpr std::uint8_t kDataReady = 0x01;
constexpr std::uint8_t kResetComplete = 0x10;
constexpr std::uint8_t kNvmReady = 0x02;
constexpr std::uint8_t kNvmError = 0x04;
constexpr core::MonotonicTimeMs kResetWaitMs = 5;
constexpr core::MonotonicTimeMs kStandbyWaitMs = 4;
constexpr core::MonotonicTimeMs kConversionWaitMs = 8;
constexpr core::MonotonicTimeMs kReadinessPollMs = 5;
constexpr core::MonotonicTimeMs kReadinessLimitMs = 30;
constexpr core::MonotonicTimeMs kCadenceMs = 1'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 3'000;
constexpr core::DriverTimingProfile kTiming{
    .readiness_poll_ms = kReadinessPollMs,
    .expected_update_ms = kCadenceMs,
    .warmup_ms = 0,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300'000,
};
constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, 0x46}, {0, 0x47}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::atmospheric_pressure, "bmp58x.atmospheric_pressure",
     core::ValueType::float32, kFreshnessMs, "bosch_bmp58x_datasheet"},
    {core::CapabilityId::temperature, "bmp58x.temperature", core::ValueType::float32, kFreshnessMs,
     "bosch_bmp58x_datasheet"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_INPUTS == 0);
static_assert(CONFIG_ENENRA_CAPACITY_BMP58X_INVENTORY_DEVICES == 1);
#endif

[[nodiscard]] constexpr std::uint32_t read_le24(
    const std::span<const std::uint8_t, 3> bytes) noexcept {
  return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8U) |
         (std::uint32_t{bytes[2]} << 16U);
}

struct MeasurementRange {
  float lower;
  float upper;
};

[[nodiscard]] constexpr core::OperationStatus check_range(const float value,
                                                          const MeasurementRange range) noexcept {
  if (value < range.lower) {
    return core::OperationStatus::measurement_below_range;
  }
  return value > range.upper ? core::OperationStatus::measurement_above_range
                             : core::OperationStatus::ok;
}

[[nodiscard]] core::Metric metric(const core::CapabilityId capability, const float value,
                                  const core::MonotonicTimeMs now_ms,
                                  const core::DriverIdentity& identity,
                                  const bool caveat) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = caveat ? core::MetricQuality::degraded : core::MetricQuality::valid,
      .reason = caveat ? core::QualityReason::accuracy_not_guaranteed : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {identity.model, identity.instance_id, core::capability_bit(capability)},
      .has_value = true};
}

void add_event(core::DriverOperationResult& result, const core::DiagnosticEventId id,
               const core::MonotonicTimeMs now_ms, core::OperationError error = {},
               const std::uint32_t detail = 0) noexcept {
  error.context = core::event_context(id);
  static_cast<void>(result.events.push_back({now_ms, id, error, detail}));
}

}  // namespace

void Bmp58xDriver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  *this = Bmp58xDriver{};
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.configure(kTiming);
  lifecycle_.detected();
  device_status_.supported = true;
  device_status_.last_read_error = core::operation_error(core::OperationStatus::not_ready,
                                                         core::OperationContext::device_status);
}

std::span<const core::SourceCapabilityDescriptor> Bmp58xDriver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Bmp58xDriver::timing_profile() const noexcept { return kTiming; }

core::DriverDiagnosticSnapshot Bmp58xDriver::diagnostics() const noexcept {
  auto snapshot = lifecycle_.diagnostics();
  snapshot.device_status = device_status_;
  return snapshot;
}

core::DriverOperationResult Bmp58xDriver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state};
  }
  lifecycle_.initializing();
  return pending(Phase::reset, now_ms);
}

core::DriverOperationResult Bmp58xDriver::pending(const Phase phase,
                                                  const core::MonotonicTimeMs deadline) noexcept {
  phase_ = phase;
  next_action_ms_ = deadline;
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Bmp58xDriver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  switch (phase_) {
    case Phase::reset:
      return write_step(kCommand, kSoftReset, core::OperationContext::initialization,
                        Phase::reset_status, core::monotonic_deadline_after(now_ms, kResetWaitMs),
                        now_ms);
    case Phase::reset_status:
    case Phase::wait_ready:
    case Phase::clear_ready:
      return read_status(now_ms);
    case Phase::configure_standby:
      return write_step(kMode, kStandbyMode, core::OperationContext::configuration,
                        Phase::configure_channels,
                        core::monotonic_deadline_after(now_ms, kStandbyWaitMs), now_ms);
    case Phase::configure_channels:
      return write_step(kOversampling, kPressureEnabledOsr1, core::OperationContext::configuration,
                        Phase::configure_ready, now_ms, now_ms);
    case Phase::configure_ready:
      return write_step(kInterruptSource, kDataReady, core::OperationContext::configuration,
                        Phase::trigger, now_ms, now_ms);
    case Phase::trigger:
      triggered_ms_ = now_ms;
      return write_step(kMode, kForcedMode, core::OperationContext::measurement, Phase::wait_ready,
                        core::monotonic_deadline_after(now_ms, kConversionWaitMs), now_ms);
    case Phase::read_measurement:
      return read_measurement(now_ms);
    case Phase::reprobe:
      return reprobe(now_ms);
    case Phase::inactive:
      break;
  }
  return {.status = core::OperationStatus::invalid_state};
}

core::OperationError Bmp58xDriver::read(const std::uint8_t reg, const std::span<std::uint8_t> bytes,
                                        const core::OperationContext context) noexcept {
  return core::map_io_error(bus_->write_read(identity_.address, std::array{reg}, bytes), context);
}

core::DriverOperationResult Bmp58xDriver::write_step(const std::uint8_t reg,
                                                     const std::uint8_t value,
                                                     const core::OperationContext context,
                                                     const Phase next,
                                                     const core::MonotonicTimeMs deadline,
                                                     const core::MonotonicTimeMs now_ms) noexcept {
  const auto error =
      core::map_io_error(bus_->write(identity_.address, std::array{reg, value}), context);
  return error.status == core::OperationStatus::ok ? pending(next, deadline) : fail(error, now_ms);
}

core::DriverOperationResult Bmp58xDriver::read_status(const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint8_t, 2> status{};
  const auto context = phase_ == Phase::reset_status ? core::OperationContext::initialization
                                                     : core::OperationContext::readiness;
  const auto error = read(kInterruptStatus, status, context);
  device_status_.checked_ms = now_ms;
  device_status_.available = error.status == core::OperationStatus::ok;
  device_status_.last_read_error = error;
  device_status_.last_read_error.context = core::OperationContext::device_status;
  if (error.status != core::OperationStatus::ok) {
    return fail(error, now_ms);
  }

  const auto previous_fault = device_status_.fault_mask;
  device_status_.raw_status = status[1];
  device_status_.fault_mask = status[1] & kNvmError;
  if (device_status_.fault_mask != 0U) {
    const auto fault = core::operation_error(core::OperationStatus::device_fault,
                                             core::OperationContext::device_status, status[1]);
    auto result = fail(fault, now_ms);
    if (previous_fault != device_status_.fault_mask) {
      add_event(result, core::DiagnosticEventId::device_fault, now_ms, fault,
                device_status_.fault_mask);
    }
    return result;
  }
  if (phase_ == Phase::reset_status) {
    if ((status[0] & kResetComplete) == 0U || (status[1] & kNvmReady) == 0U) {
      return fail(core::operation_error(core::OperationStatus::not_ready, context,
                                        (std::uint32_t{status[0]} << 8U) | status[1]),
                  now_ms);
    }
    return pending(Phase::configure_standby, now_ms);
  }
  if ((status[0] & kResetComplete) != 0U) {
    return fail(core::operation_error(core::OperationStatus::configuration_mismatch,
                                      core::OperationContext::configuration, status[0]),
                now_ms);
  }
  if (phase_ == Phase::clear_ready) {
    return pending(Phase::trigger, now_ms);
  }
  if ((status[0] & kDataReady) != 0U) {
    return pending(Phase::read_measurement, now_ms);
  }
  const auto limit = core::monotonic_deadline_after(triggered_ms_, kReadinessLimitMs);
  if (now_ms >= limit) {
    return fail(core::operation_error(core::OperationStatus::not_ready, context, status[0]),
                now_ms);
  }
  return pending(Phase::wait_ready,
                 std::min(limit, core::monotonic_deadline_after(now_ms, kReadinessPollMs)));
}

core::DriverOperationResult Bmp58xDriver::read_measurement(
    const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint8_t, 6> bytes{};
  const auto error = read(kDataRegister, bytes, core::OperationContext::measurement);
  if (error.status != core::OperationStatus::ok) {
    return fail(error, now_ms);
  }

  const auto frame = std::span{bytes};
  const auto raw_temperature = read_le24(frame.first<3>());
  const auto temperature_code =
      static_cast<std::int32_t>(raw_temperature ^ 0x0080'0000U) - 0x0080'0000;
  const float temperature = static_cast<float>(temperature_code) / 65'536.0F;
  const auto raw_pressure = read_le24(frame.last<3>());
  const float pressure = static_cast<float>(raw_pressure) / 6'400.0F;
  const auto temperature_status = check_range(temperature, {-40.0F, 85.0F});
  if (temperature_status != core::OperationStatus::ok) {
    return fail(core::operation_error(temperature_status, core::OperationContext::measurement,
                                      raw_temperature),
                now_ms);
  }
  const auto pressure_status = check_range(pressure, {300.0F, 1'250.0F});
  if (pressure_status != core::OperationStatus::ok) {
    return fail(
        core::operation_error(pressure_status, core::OperationContext::measurement, raw_pressure),
        now_ms);
  }

  const bool caveat = pressure > 1'100.0F || temperature < -5.0F || temperature > 65.0F;
  metrics_[0] =
      metric(core::CapabilityId::atmospheric_pressure, pressure, now_ms, identity_, caveat);
  metrics_[1] = metric(core::CapabilityId::temperature, temperature, now_ms, identity_, false);
  static_cast<void>(
      pending(Phase::trigger, core::monotonic_deadline_after(triggered_ms_, kCadenceMs)));
  core::DriverOperationResult result{.next_action_ms = next_action_ms_, .metrics = metrics_};
  if (recovering_) {
    lifecycle_.recovery_succeeded();
    add_event(result, core::DiagnosticEventId::recovery_succeeded, now_ms);
  }
  recovering_ = false;
  reprobe_attempt_ = false;
  lifecycle_.measurement_accepted(now_ms);
  add_event(result, core::DiagnosticEventId::measurement_accepted, now_ms);
  if (caveat && !pressure_caveat_) {
    add_event(result, core::DiagnosticEventId::measurement_accuracy_not_guaranteed, now_ms,
              core::operation_error(core::OperationStatus::accuracy_not_guaranteed), raw_pressure);
  }
  pressure_caveat_ = caveat;
  return result;
}

core::DriverOperationResult Bmp58xDriver::reprobe(const core::MonotonicTimeMs now_ms) noexcept {
  reprobe_attempt_ = true;
  std::array<std::uint8_t, 1> id{};
  const auto error = read(kChipIdRegister, id, core::OperationContext::recovery);
  if (error.status != core::OperationStatus::ok) {
    return fail(error, now_ms);
  }
  if (id[0] != kChipId) {
    return fail(core::operation_error(core::OperationStatus::no_match,
                                      core::OperationContext::recovery, id[0]),
                now_ms);
  }
  return pending(Phase::reset, now_ms);
}

core::DriverOperationResult Bmp58xDriver::fail(const core::OperationError error,
                                               const core::MonotonicTimeMs now_ms) noexcept {
  core::DriverOperationResult result{.status = error.status};
  core::RecoveryDirective directive{};
  if (recovering_) {
    directive = lifecycle_.recovery_failed(error, reprobe_attempt_);
    add_event(result, core::DiagnosticEventId::recovery_failed, now_ms, error,
              directive.recovery_cycle);
  } else if (error.context == core::OperationContext::initialization ||
             error.context == core::OperationContext::configuration ||
             phase_ == Phase::reset_status) {
    directive = lifecycle_.begin_recovery(error);
  } else {
    directive = lifecycle_.acquisition_failed(error, now_ms);
    add_event(result, core::DiagnosticEventId::acquisition_error, now_ms, error,
              lifecycle_.diagnostics().consecutive_errors);
  }

  if (directive.action == core::RecoveryAction::continue_acquisition) {
    static_cast<void>(
        pending(Phase::clear_ready, core::monotonic_deadline_after(now_ms, kCadenceMs)));
  } else {
    recovering_ = true;
    const bool waiting_for_reprobe = directive.action == core::RecoveryAction::wait_for_reprobe;
    static_cast<void>(pending(waiting_for_reprobe ? Phase::reprobe : Phase::reset,
                              core::monotonic_deadline_after(now_ms, directive.delay_ms)));
    if (waiting_for_reprobe && !reprobe_attempt_) {
      add_event(result, core::DiagnosticEventId::driver_failed, now_ms, error);
    } else if (directive.action == core::RecoveryAction::start_recovery) {
      add_event(result, core::DiagnosticEventId::recovery_started, now_ms, error);
    }
  }
  result.next_action_ms = next_action_ms_;
  return result;
}

core::DriverOperationResult Bmp58xDriver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  lifecycle_.unavailable();
  core::DriverOperationResult result{};
  add_event(result, core::DiagnosticEventId::shutdown, now_ms);
  return result;
}

std::span<const core::ProbeEndpoint> Bmp58xProvider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Bmp58xProvider::begin_probe(const core::ProbeEndpoint endpoint,
                                              const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.bus_id != kEndpoints[0].bus_id ||
      (endpoint.address != kEndpoints[0].address && endpoint.address != kEndpoints[1].address)) {
    result_ = {.state = core::ProbeState::no_match, .status = core::OperationStatus::no_match};
    return result_;
  }
  endpoint_ = endpoint;
  result_ = {.state = core::ProbeState::pending,
             .status = core::OperationStatus::pending,
             .next_action_ms = now_ms};
  return result_;
}

core::ProbeResult Bmp58xProvider::step_probe(core::II2cBus& bus,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  std::array<std::uint8_t, 1> id{};
  const auto io = bus.write_read(endpoint_.address, std::array{kChipIdRegister}, id);
  if (io.status != core::IoStatus::ok) {
    result_ = {.state = core::ProbeState::failed, .status = core::map_io_status(io.status)};
    return result_;
  }
  if (id[0] != kChipId) {
    result_ = {.state = core::ProbeState::no_match, .status = core::OperationStatus::no_match};
    return result_;
  }
  result_ = {.state = core::ProbeState::matched,
             .status = core::OperationStatus::ok,
             .identity = {.driver_type = "bmp58x",
                          .manufacturer = "Bosch Sensortec",
                          .model = "BMP58x",
                          .bus_id = endpoint_.bus_id,
                          .address = endpoint_.address,
                          .instance_id = 0xB500'0000ULL | (std::uint64_t{endpoint_.bus_id} << 16U) |
                                         (std::uint64_t{endpoint_.address} << 8U) | id[0]}};
  return result_;
}

core::ISensorDriver* Bmp58xProvider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Bmp58xProvider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
}

core::ProviderRegistryStatus register_bmp58x_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Bmp58xProvider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
