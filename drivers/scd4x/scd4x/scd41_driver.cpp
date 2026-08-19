#include "scd41_driver.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "scd4x_protocol.h"

namespace aqi::sensors {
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
constexpr std::uint16_t kSensorVariantMask = 0xF000;
constexpr std::uint16_t kScd41Variant = 0x1000;
constexpr std::uint16_t kDataReadyMask = 0x07FF;
constexpr core::MonotonicTimeMs kCommandDelayMs = 1;
constexpr core::MonotonicTimeMs kWakeUpDelayMs = 30;
constexpr core::MonotonicTimeMs kStopDelayMs = 500;
constexpr core::MonotonicTimeMs kReinitDelayMs = 30;
constexpr core::MonotonicTimeMs kPollIntervalMs = 1'000;
constexpr core::MonotonicTimeMs kWarmupMs = 120'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;
constexpr std::array<core::MonotonicTimeMs, 3> kRecoveryDelaysMs{1'000, 5'000, 30'000};
constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kPollIntervalMs,
    .expected_update_ms = 5'000,
    .warmup_ms = kWarmupMs,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = kFailedReprobeMs,
};

constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, kSensorAddress}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {
        .capability = core::CapabilityId::carbon_dioxide,
        .source_id = "scd41.carbon_dioxide",
        .value_type = core::ValueType::float32,
        .minimum_value = 0.0F,
        .maximum_value = 40'000.0F,
        .freshness_ms = 15'000,
        .priority = 30'000,
        .evidence_id = "sensirion_scd4x_datasheet_d1",
    },
    {
        .capability = core::CapabilityId::temperature,
        .source_id = "scd41.temperature",
        .value_type = core::ValueType::float32,
        .minimum_value = -10.0F,
        .maximum_value = 60.0F,
        .freshness_ms = 15'000,
        .priority = 10'000,
        .evidence_id = "sensirion_scd4x_datasheet_d1",
    },
    {
        .capability = core::CapabilityId::relative_humidity,
        .source_id = "scd41.relative_humidity",
        .value_type = core::ValueType::float32,
        .minimum_value = 0.0F,
        .maximum_value = 100.0F,
        .freshness_ms = 15'000,
        .priority = 10'000,
        .evidence_id = "sensirion_scd4x_datasheet_d1",
    },
});

[[nodiscard]] std::array<std::uint8_t, 2> command_bytes(const std::uint16_t command) noexcept {
  return {
      static_cast<std::uint8_t>(command >> 8U),
      static_cast<std::uint8_t>(command & 0xFFU),
  };
}

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::MetricQuality quality,
                                      const std::uint64_t instance_id) noexcept {
  return core::Metric{
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = quality,
      .reason = quality == core::MetricQuality::degraded ? core::QualityReason::warming_up
                                                         : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {"scd41", instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return core::DiagnosticEvent{now_ms, id, status, detail};
}

[[nodiscard]] bool valid_measurement(const scd4x::Measurement& measurement) noexcept {
  return measurement.co2_ppm <= 40'000U && measurement.temperature_milli_celsius >= -10'000 &&
         measurement.temperature_milli_celsius <= 60'000 &&
         measurement.relative_humidity_milli_percent >= 0 &&
         measurement.relative_humidity_milli_percent <= 100'000;
}

[[nodiscard]] core::OperationStatus decode_status(const scd4x::DecodeStatus status) noexcept {
  return status == scd4x::DecodeStatus::ok ? core::OperationStatus::ok
                                           : core::OperationStatus::invalid_response;
}

}  // namespace

const core::DriverIdentity& Scd41Driver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Scd41Driver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Scd41Driver::timing_profile() const noexcept {
  return kTimingProfile;
}

core::DriverState Scd41Driver::state() const noexcept { return state_; }

core::DriverOperationResult Scd41Driver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || state_ != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  const core::OperationStatus status = write_command(kStartPeriodicMeasurementCommand);
  if (status != core::OperationStatus::ok) {
    state_ = core::DriverState::degraded;
    phase_ = Phase::recovery_wait;
    recovery_cycle_ = 0;
    next_action_ms_ = now_ms + kRecoveryDelaysMs[0];
    last_error_ = status;
    core::DriverOperationResult result{.status = status, .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_started, status, recovery_cycle_)));
    return result;
  }

  state_ = core::DriverState::initializing;
  phase_ = Phase::normal_poll;
  next_action_ms_ = now_ms + kPollIntervalMs;
  has_warmup_start_ = false;
  consecutive_errors_ = 0;
  recovery_cycle_ = 0;
  last_error_ = core::OperationStatus::ok;
  return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd41Driver::service(const core::MonotonicTimeMs now_ms) noexcept {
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

core::DriverDiagnosticSnapshot Scd41Driver::diagnostics() const noexcept {
  return {
      .state = state_,
      .last_success_ms = last_success_ms_,
      .last_error = last_error_,
      .consecutive_errors = consecutive_errors_,
      .recovery_cycle = recovery_cycle_,
      .automatic_self_calibration_enabled = automatic_self_calibration_enabled_,
  };
}

std::span<const core::MaintenanceOperation> Scd41Driver::maintenance_operations() const noexcept {
  return {};
}

core::OperationStatus Scd41Driver::maintain(const core::MaintenanceOperation operation,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Scd41Driver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr) {
    return {.status = core::OperationStatus::invalid_state};
  }
  const core::OperationStatus status = write_command(kStopPeriodicMeasurementCommand);
  state_ = core::DriverState::unavailable;
  phase_ = Phase::inactive;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::shutdown, status)));
  return result;
}

void Scd41Driver::configure(core::II2cBus& bus, const core::DriverIdentity identity,
                            const bool automatic_self_calibration_enabled) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  automatic_self_calibration_enabled_ = automatic_self_calibration_enabled;
  state_ = core::DriverState::detected;
}

void Scd41Driver::reset_instance() noexcept {
  bus_ = nullptr;
  identity_ = {};
  state_ = core::DriverState::unavailable;
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  warmup_started_ms_ = 0;
  last_success_ms_ = 0;
  last_error_ = core::OperationStatus::ok;
  consecutive_errors_ = 0;
  recovery_cycle_ = 0;
  has_warmup_start_ = false;
  automatic_self_calibration_enabled_ = false;
  reprobe_mode_ = false;
}

core::DriverOperationResult Scd41Driver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_poll) {
    const core::OperationStatus status = write_command(kGetDataReadyStatusCommand);
    if (status != core::OperationStatus::ok) {
      return acquisition_error(status, now_ms);
    }
    phase_ = Phase::normal_ready_response;
    next_action_ms_ = now_ms + kCommandDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  if (phase_ == Phase::normal_ready_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return acquisition_error(core::map_io_status(io_status), now_ms);
    }
    std::array<std::uint16_t, 1> words{};
    const core::OperationStatus decode = decode_status(scd4x::decode_words(frame, words));
    if (decode != core::OperationStatus::ok) {
      return acquisition_error(decode, now_ms);
    }
    consecutive_errors_ = 0;
    if ((words[0] & kDataReadyMask) == 0U) {
      phase_ = Phase::normal_poll;
      next_action_ms_ = now_ms + kPollIntervalMs;
      return {.status = core::OperationStatus::not_ready, .next_action_ms = next_action_ms_};
    }

    const core::OperationStatus status = write_command(kReadMeasurementCommand);
    if (status != core::OperationStatus::ok) {
      return acquisition_error(status, now_ms);
    }
    phase_ = Phase::normal_measurement_response;
    next_action_ms_ = now_ms + kCommandDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 9> frame{};
  const core::IoStatus io_status = bus_->read(identity_.address, frame);
  if (io_status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_status(io_status), now_ms);
  }
  return accepted_measurement(frame, now_ms);
}

// The recovery sequence is deliberately split into bounded scheduler steps.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::DriverOperationResult Scd41Driver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::failed_wait) {
    reprobe_mode_ = true;
    recovery_cycle_ = 0;
    phase_ = Phase::recovery_wait;
  }
  if (phase_ == Phase::recovery_wait) {
    static_cast<void>(write_command(kWakeUpCommand));
    phase_ = Phase::recovery_stop;
    next_action_ms_ = now_ms + kWakeUpDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_stop) {
    static_cast<void>(write_command(kStopPeriodicMeasurementCommand));
    phase_ = Phase::recovery_reinit;
    next_action_ms_ = now_ms + kStopDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_reinit) {
    const core::OperationStatus status = write_command(kReinitCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = reprobe_mode_ ? Phase::reprobe_variant_command : Phase::recovery_start;
    next_action_ms_ = now_ms + kReinitDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_variant_command) {
    const core::OperationStatus status = write_command(kGetSensorVariantCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = Phase::reprobe_variant_response;
    next_action_ms_ = now_ms + kCommandDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_variant_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_status(io_status), now_ms);
    }
    std::array<std::uint16_t, 1> words{};
    if (scd4x::decode_words(frame, words) != scd4x::DecodeStatus::ok ||
        (words[0] & kSensorVariantMask) != kScd41Variant) {
      return fail_recovery(core::OperationStatus::invalid_response, now_ms);
    }
    phase_ = Phase::reprobe_serial_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_command) {
    const core::OperationStatus status = write_command(kGetSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    phase_ = Phase::reprobe_serial_response;
    next_action_ms_ = now_ms + kCommandDelayMs;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_serial_response) {
    std::array<std::uint8_t, 9> frame{};
    const core::IoStatus io_status = bus_->read(identity_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return fail_recovery(core::map_io_status(io_status), now_ms);
    }
    std::array<std::uint16_t, 3> words{};
    if (scd4x::decode_words(frame, words) != scd4x::DecodeStatus::ok) {
      return fail_recovery(core::OperationStatus::invalid_response, now_ms);
    }
    const std::uint64_t serial = static_cast<std::uint64_t>(words[0]) << 32U |
                                 static_cast<std::uint64_t>(words[1]) << 16U | words[2];
    if (serial != identity_.serial_number) {
      return fail_recovery(core::OperationStatus::invalid_response, now_ms);
    }
    phase_ = Phase::recovery_start;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_start) {
    const core::OperationStatus status = write_command(kStartPeriodicMeasurementCommand);
    if (status != core::OperationStatus::ok) {
      return fail_recovery(status, now_ms);
    }
    state_ = core::DriverState::initializing;
    phase_ = Phase::normal_poll;
    next_action_ms_ = now_ms + kPollIntervalMs;
    has_warmup_start_ = false;
    consecutive_errors_ = 0;
    recovery_cycle_ = 0;
    reprobe_mode_ = false;
    last_error_ = core::OperationStatus::ok;
    core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Scd41Driver::acquisition_error(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  ++consecutive_errors_;
  last_error_ = status;
  core::DriverOperationResult result{.status = status};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::acquisition_error, status, consecutive_errors_)));
  if (consecutive_errors_ < 3U) {
    phase_ = Phase::normal_poll;
    next_action_ms_ = now_ms + kPollIntervalMs;
    result.next_action_ms = next_action_ms_;
    return result;
  }

  state_ = core::DriverState::degraded;
  recovery_cycle_ = 0;
  reprobe_mode_ = false;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = now_ms + kRecoveryDelaysMs[0];
  result.next_action_ms = next_action_ms_;
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_started, status, recovery_cycle_)));
  return result;
}

core::DriverOperationResult Scd41Driver::fail_recovery(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  last_error_ = status;
  core::DriverOperationResult result{.status = status};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_failed, status, recovery_cycle_)));
  if (reprobe_mode_) {
    state_ = core::DriverState::failed;
    phase_ = Phase::failed_wait;
    next_action_ms_ = now_ms + kFailedReprobeMs;
    result.next_action_ms = next_action_ms_;
    return result;
  }

  ++recovery_cycle_;
  if (recovery_cycle_ >= kRecoveryDelaysMs.size()) {
    state_ = core::DriverState::failed;
    phase_ = Phase::failed_wait;
    next_action_ms_ = now_ms + kFailedReprobeMs;
    result.next_action_ms = next_action_ms_;
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::driver_failed, status)));
    return result;
  }

  phase_ = Phase::recovery_wait;
  next_action_ms_ = now_ms + kRecoveryDelaysMs[recovery_cycle_];
  result.next_action_ms = next_action_ms_;
  return result;
}

core::DriverOperationResult Scd41Driver::accepted_measurement(
    const std::span<const std::uint8_t> frame, const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint16_t, 3> words{};
  const scd4x::DecodeStatus decode = scd4x::decode_words(frame, words);
  if (decode != scd4x::DecodeStatus::ok) {
    return acquisition_error(core::OperationStatus::invalid_response, now_ms);
  }

  const scd4x::Measurement measurement = scd4x::convert_measurement({
      .co2_ppm = words[0],
      .temperature = words[1],
      .relative_humidity = words[2],
  });
  if (!valid_measurement(measurement)) {
    return acquisition_error(core::OperationStatus::invalid_response, now_ms);
  }

  if (!has_warmup_start_) {
    warmup_started_ms_ = now_ms;
    has_warmup_start_ = true;
  }
  const core::MetricQuality quality = now_ms - warmup_started_ms_ < kWarmupMs
                                          ? core::MetricQuality::degraded
                                          : core::MetricQuality::valid;
  state_ = core::DriverState::operational;
  last_success_ms_ = now_ms;
  last_error_ = core::OperationStatus::ok;
  consecutive_errors_ = 0;
  phase_ = Phase::normal_poll;
  next_action_ms_ = now_ms + kPollIntervalMs;

  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_};
  static_cast<void>(result.metrics.push_back(raw_metric(core::CapabilityId::carbon_dioxide,
                                                        static_cast<float>(measurement.co2_ppm),
                                                        now_ms, quality, identity_.instance_id)));
  static_cast<void>(result.metrics.push_back(
      raw_metric(core::CapabilityId::temperature,
                 static_cast<float>(measurement.temperature_milli_celsius) / 1'000.0F, now_ms,
                 quality, identity_.instance_id)));
  static_cast<void>(result.metrics.push_back(
      raw_metric(core::CapabilityId::relative_humidity,
                 static_cast<float>(measurement.relative_humidity_milli_percent) / 1'000.0F, now_ms,
                 quality, identity_.instance_id)));
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  return result;
}

core::OperationStatus Scd41Driver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = command_bytes(command);
  return core::map_io_status(bus_->write(identity_.address, bytes));
}

std::span<const core::ProbeEndpoint> Scd41Provider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Scd41Provider::begin_probe(const core::ProbeEndpoint endpoint,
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
core::ProbeResult Scd41Provider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::wake) {
    static_cast<void>(write_command(bus, kWakeUpCommand));
    phase_ = Phase::stop;
    return result_ = pending(now_ms + kWakeUpDelayMs);
  }
  if (phase_ == Phase::stop) {
    static_cast<void>(write_command(bus, kStopPeriodicMeasurementCommand));
    phase_ = Phase::reinit;
    return result_ = pending(now_ms + kStopDelayMs);
  }
  if (phase_ == Phase::reinit) {
    const core::OperationStatus status = write_command(bus, kReinitCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::variant_command;
    return result_ = pending(now_ms + kReinitDelayMs);
  }
  if (phase_ == Phase::variant_command) {
    const core::OperationStatus status = write_command(bus, kGetSensorVariantCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::variant_response;
    return result_ = pending(now_ms + kCommandDelayMs);
  }
  if (phase_ == Phase::variant_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoStatus io_status = bus.read(endpoint_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_status));
    }
    std::array<std::uint16_t, 1> words{};
    if (scd4x::decode_words(frame, words) != scd4x::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, core::OperationStatus::invalid_response);
    }
    variant_ = words[0];
    if ((variant_ & kSensorVariantMask) != kScd41Variant) {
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
    return result_ = pending(now_ms + kCommandDelayMs);
  }
  if (phase_ == Phase::serial_response) {
    std::array<std::uint8_t, 9> frame{};
    const core::IoStatus io_status = bus.read(endpoint_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_status));
    }
    std::array<std::uint16_t, 3> words{};
    if (scd4x::decode_words(frame, words) != scd4x::DecodeStatus::ok) {
      return terminal(core::ProbeState::failed, core::OperationStatus::invalid_response);
    }
    const std::uint64_t serial = static_cast<std::uint64_t>(words[0]) << 32U |
                                 static_cast<std::uint64_t>(words[1]) << 16U | words[2];
    result_.identity = {
        .driver_type = "scd41",
        .manufacturer = "Sensirion",
        .model = "SCD41",
        .serial_number = serial,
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
    return result_ = pending(now_ms + kCommandDelayMs);
  }
  if (phase_ == Phase::asc_response) {
    std::array<std::uint8_t, 3> frame{};
    const core::IoStatus io_status = bus.read(endpoint_.address, frame);
    if (io_status != core::IoStatus::ok) {
      return terminal(core::ProbeState::failed, core::map_io_status(io_status));
    }
    std::array<std::uint16_t, 1> words{};
    if (scd4x::decode_words(frame, words) != scd4x::DecodeStatus::ok || words[0] > 1U) {
      return terminal(core::ProbeState::failed, core::OperationStatus::invalid_response);
    }
    result_.automatic_self_calibration_enabled = words[0] != 0U;
    return terminal(core::ProbeState::matched, core::OperationStatus::ok);
  }
  return terminal(core::ProbeState::failed, core::OperationStatus::invalid_state);
}

core::ISensorDriver* Scd41Provider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity, result_.automatic_self_calibration_enabled);
  return &driver_;
}

void Scd41Provider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  variant_ = 0;
  driver_.reset_instance();
}

core::ProbeResult Scd41Provider::pending(
    const core::MonotonicTimeMs next_action_ms) const noexcept {
  core::ProbeResult result = result_;
  result.state = core::ProbeState::pending;
  result.status = core::OperationStatus::pending;
  result.next_action_ms = next_action_ms;
  return result;
}

core::ProbeResult Scd41Provider::terminal(const core::ProbeState state,
                                          const core::OperationStatus status) noexcept {
  phase_ = Phase::terminal;
  result_.state = state;
  result_.status = status;
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

core::OperationStatus Scd41Provider::write_command(core::II2cBus& bus,
                                                   const std::uint16_t command) const noexcept {
  const auto bytes = command_bytes(command);
  return core::map_io_status(bus.write(endpoint_.address, bytes));
}

core::ProviderRegistryStatus register_scd41_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Scd41Provider provider;
  return registry.register_provider(provider);
}

}  // namespace aqi::sensors
