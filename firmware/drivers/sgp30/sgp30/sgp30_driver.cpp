#include "sgp30_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"
#include "sgp30_protocol.h"

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kSensorAddress = 0x58;
constexpr std::uint16_t kGetSerialNumberCommand = 0x3682;
constexpr std::uint16_t kGetFeatureSetCommand = 0x202F;
constexpr std::uint16_t kIaqInitCommand = 0x2003;
constexpr std::uint16_t kMeasureIaqCommand = 0x2008;
constexpr std::uint16_t kSetAbsoluteHumidityCommand = 0x2061;
constexpr std::uint16_t kProductTypeMask = 0xF000;
constexpr std::uint16_t kFeatureSetVersionMask = 0x00FF;
constexpr std::uint16_t kMinimumFeatureSetVersion = 0x0020;
constexpr core::MonotonicTimeMs kSerialDelayMs = 1;
constexpr core::MonotonicTimeMs kFeatureDelayMs = 10;
constexpr core::MonotonicTimeMs kIaqInitDelayMs = 10;
constexpr core::MonotonicTimeMs kMeasurementIntervalMs = 1'000;
// The service timestamp precedes the command transfer. Cover the documented 12 ms processing
// maximum, the complete two-byte command at the supported 10 kHz minimum, and whole-millisecond
// truncation.
constexpr core::MonotonicTimeMs kMeasurementDelayMs = 16;
constexpr core::MonotonicTimeMs kHumidityCommandDelayMs = 10;
constexpr core::MonotonicTimeMs kSourceFreshnessMs = 4'000;
constexpr core::MonotonicTimeMs kHumidityMaximumAgeMs = 3'000;
constexpr core::MonotonicTimeMs kFailedReprobeMs = 300'000;
constexpr core::MonotonicTimeMs kHumidityApplicationIntervalMs = 60'000;
constexpr std::uint8_t kInitializationSampleCount = 15;
constexpr float kMinimumAbsoluteHumidity = 1.0F / 256.0F;
constexpr float kMaximumAbsoluteHumidity = 65'535.0F / 256.0F;

constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kMeasurementIntervalMs,
    .expected_update_ms = kMeasurementIntervalMs,
    .warmup_ms = kInitializationSampleCount * kMeasurementIntervalMs,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = kFailedReprobeMs,
};

constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, kSensorAddress}});
constexpr auto kCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {
        .capability = core::CapabilityId::total_volatile_organic_compounds,
        .source_id = "sgp30.total_volatile_organic_compounds",
        .value_type = core::ValueType::uint32,
        .freshness_ms = kSourceFreshnessMs,
        .evidence_id = "sensirion_sgp30_datasheet_v1",
    },
    {
        .capability = core::CapabilityId::equivalent_carbon_dioxide,
        .source_id = "sgp30.equivalent_carbon_dioxide",
        .value_type = core::ValueType::uint32,
        .freshness_ms = kSourceFreshnessMs,
        .evidence_id = "sensirion_sgp30_datasheet_v1",
    },
});
constexpr auto kInputDescriptors = std::to_array<core::DriverInputDescriptor>({{
    .capability = core::CapabilityId::absolute_humidity,
    .purpose = core::DriverInputPurpose::runtime_compensation,
    .requirement = core::DriverInputRequirement::optional,
    .quality_policy = core::DriverInputQualityPolicy::valid_only,
    .maximum_age_ms = kHumidityMaximumAgeMs,
    .minimum_application_interval_ms = kHumidityApplicationIntervalMs,
    .minimum_value = kMinimumAbsoluteHumidity,
    .maximum_value = kMaximumAbsoluteHumidity,
}});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SGP30_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SGP30_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SGP30_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SGP30_SOURCES == kCapabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SGP30_INPUTS == kInputDescriptors.size());
#endif

[[nodiscard]] bool feature_set_matches(const std::uint16_t feature_set) noexcept {
  return (feature_set & kProductTypeMask) == 0U &&
         (feature_set & kFeatureSetVersionMask) >= kMinimumFeatureSetVersion;
}

[[nodiscard]] std::uint64_t serial_number(const std::array<std::uint16_t, 3>& words) noexcept {
  return static_cast<std::uint64_t>(words[0]) << 32U | static_cast<std::uint64_t>(words[1]) << 16U |
         words[2];
}

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability,
                                      const std::uint32_t value, const core::MonotonicTimeMs now_ms,
                                      const core::MetricQuality quality,
                                      const std::uint64_t instance_id) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_uint32(value),
      .timestamp_ms = now_ms,
      .quality = quality,
      .reason = quality == core::MetricQuality::degraded ? core::QualityReason::warming_up
                                                         : core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {"sgp30", instance_id, core::capability_bit(capability)},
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

const core::DriverIdentity& Sgp30Driver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Sgp30Driver::capabilities() const noexcept {
  return kCapabilities;
}

const core::DriverTimingProfile& Sgp30Driver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Sgp30Driver::input_descriptors() const noexcept {
  return kInputDescriptors;
}

core::DriverInputResult Sgp30Driver::update_input(const core::DriverInputUpdate& update,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  humidity_input_.last_application = core::DriverInputApplication::none;
  humidity_input_.last_observed_ms = update.metric.has_value ? update.metric.timestamp_ms : now_ms;
  if (update.contract_version != core::kDriverInputContractVersion ||
      update.capability != core::CapabilityId::absolute_humidity) {
    humidity_input_.state = core::DriverInputState::rejected;
    humidity_input_.last_result = core::operation_error(core::OperationStatus::unsupported,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::unsupported,
            .state = core::DriverInputState::rejected};
  }
  if (update.state != core::DriverInputState::pending) {
    humidity_input_.state = update.state;
    humidity_input_.last_result =
        core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::ok, .state = update.state};
  }

  const bool valid_metric =
      update.metric.has_value &&
      update.metric.capability == core::CapabilityId::absolute_humidity &&
      update.metric.value.type == core::ValueType::float32 &&
      update.metric.quality == core::MetricQuality::valid &&
      update.metric.kind == core::MetricKind::derived && update.metric.timestamp_ms <= now_ms &&
      core::monotonic_elapsed(now_ms, update.metric.timestamp_ms) <= kHumidityMaximumAgeMs &&
      std::isfinite(update.metric.value.float32_value) &&
      update.metric.value.float32_value >= kMinimumAbsoluteHumidity &&
      update.metric.value.float32_value <= kMaximumAbsoluteHumidity;
  if (!valid_metric) {
    humidity_input_.state = core::DriverInputState::rejected;
    humidity_input_.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                        core::OperationContext::runtime_input);
    return {
        .status = core::OperationStatus::invalid_argument,
        .state = core::DriverInputState::rejected,
        .next_action_ms = core::monotonic_deadline_after(now_ms, kHumidityApplicationIntervalMs)};
  }
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    humidity_input_.state = core::DriverInputState::rejected;
    humidity_input_.last_result = core::operation_error(core::OperationStatus::invalid_state,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::invalid_state,
            .state = core::DriverInputState::rejected};
  }
  if (!accepts_runtime_input()) {
    humidity_input_.state = core::DriverInputState::pending;
    humidity_input_.last_result = core::operation_error(core::OperationStatus::pending,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::pending,
            .state = core::DriverInputState::pending,
            .next_action_ms = next_action_ms_};
  }

  std::uint16_t humidity_word{};
  if (sgp30::encode_absolute_humidity(update.metric.value.float32_value, humidity_word) !=
      sgp30::HumidityEncodingStatus::ok) {
    humidity_input_.state = core::DriverInputState::rejected;
    humidity_input_.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                        core::OperationContext::runtime_input);
    return {.status = core::OperationStatus::invalid_argument,
            .state = core::DriverInputState::rejected};
  }
  if (has_applied_humidity_ && humidity_word == applied_humidity_word_) {
    humidity_input_.state = core::DriverInputState::active;
    humidity_input_.last_result =
        core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
    humidity_input_.last_application = core::DriverInputApplication::unchanged;
    return {.status = core::OperationStatus::ok,
            .state = core::DriverInputState::active,
            .application = core::DriverInputApplication::unchanged};
  }
  humidity_input_.last_result = core::map_io_error(write_absolute_humidity(humidity_word),
                                                   core::OperationContext::runtime_input);
  if (humidity_input_.last_result.status != core::OperationStatus::ok) {
    humidity_input_.state = core::DriverInputState::apply_failed;
    return {
        .status = humidity_input_.last_result.status,
        .state = core::DriverInputState::apply_failed,
        .next_action_ms = core::monotonic_deadline_after(now_ms, kHumidityApplicationIntervalMs)};
  }
  humidity_input_.state = core::DriverInputState::active;
  next_action_ms_ =
      std::max(next_action_ms_, core::monotonic_deadline_after(now_ms, kHumidityCommandDelayMs));
  humidity_input_.last_applied_ms = now_ms;
  humidity_input_.last_applied_provenance = update.metric.provenance;
  humidity_input_.has_last_applied = true;
  humidity_input_.last_application = core::DriverInputApplication::applied;
  applied_humidity_word_ = humidity_word;
  has_applied_humidity_ = true;
  return {.status = core::OperationStatus::ok,
          .state = core::DriverInputState::active,
          .next_action_ms = next_action_ms_,
          .application = core::DriverInputApplication::applied};
}

std::span<const core::DriverInputDiagnostic> Sgp30Driver::input_diagnostics() const noexcept {
  return {&humidity_input_, 1};
}

core::DriverState Sgp30Driver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Sgp30Driver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  const core::OperationError error =
      core::map_io_error(write_command(kIaqInitCommand), core::OperationContext::initialization);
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
  restart_initialization(now_ms);
  return {.status = core::OperationStatus::ok, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sgp30Driver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  if (now_ms < next_action_ms_) {
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::normal_wait || phase_ == Phase::normal_measurement_response) {
    return service_normal(now_ms);
  }
  return service_recovery(now_ms);
}

core::DriverDiagnosticSnapshot Sgp30Driver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}

std::span<const core::MaintenanceOperation> Sgp30Driver::maintenance_operations() const noexcept {
  return {};
}

core::OperationStatus Sgp30Driver::maintain(
    const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms,
    const core::MaintenanceParameters /*parameters*/) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Sgp30Driver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr) {
    return {.status = core::OperationStatus::invalid_state};
  }
  lifecycle_.unavailable();
  phase_ = Phase::inactive;
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::shutdown, core::OperationStatus::ok)));
  return result;
}

void Sgp30Driver::configure(core::II2cBus& bus, const core::DriverIdentity identity) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  lifecycle_.detected();
}

void Sgp30Driver::reset_instance() noexcept {
  lifecycle_.configure(kTimingProfile);
  bus_ = nullptr;
  identity_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  last_measurement_command_ms_ = 0;
  initialization_samples_ = 0;
  reprobe_mode_ = false;
  applied_humidity_word_ = 0;
  has_applied_humidity_ = false;
  humidity_input_ = {.capability = core::CapabilityId::absolute_humidity};
}

core::DriverOperationResult Sgp30Driver::service_normal(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::normal_wait) {
    const core::OperationError error =
        core::map_io_error(write_command(kMeasureIaqCommand), core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return acquisition_error(error, now_ms);
    }
    last_measurement_command_ms_ = now_ms;
    phase_ = Phase::normal_measurement_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 6> frame{};
  const core::IoResult io_result = bus_->read(identity_.address, frame);
  if (io_result.status != core::IoStatus::ok) {
    return acquisition_error(core::map_io_error(io_result, core::OperationContext::measurement),
                             now_ms);
  }
  return accepted_measurement(frame, now_ms);
}

// The device-specific command phases remain concrete; only retry policy is shared.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::DriverOperationResult Sgp30Driver::service_recovery(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::failed_wait) {
    reprobe_mode_ = true;
    phase_ = Phase::reprobe_serial_command;
  }
  if (phase_ == Phase::reprobe_serial_command) {
    const core::OperationError error = core::map_io_error(write_command(kGetSerialNumberCommand),
                                                          core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_serial_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kSerialDelayMs);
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
    if (core::ManufacturerSerial::from_numeric(serial_number(words)) !=
        identity_.manufacturer_serial) {
      return fail_recovery(
          core::operation_error(core::OperationStatus::no_match, core::OperationContext::recovery),
          now_ms);
    }
    phase_ = Phase::reprobe_feature_command;
    next_action_ms_ = now_ms;
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_feature_command) {
    const core::OperationError error =
        core::map_io_error(write_command(kGetFeatureSetCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::reprobe_feature_response;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kFeatureDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::reprobe_feature_response) {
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
    if (!feature_set_matches(words[0])) {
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
    const core::OperationError error =
        core::map_io_error(write_command(kIaqInitCommand), core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok) {
      return fail_recovery(error, now_ms);
    }
    phase_ = Phase::recovery_complete;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kIaqInitDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::recovery_complete) {
    lifecycle_.recovery_succeeded();
    restart_initialization(now_ms);
    core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Sgp30Driver::accepted_measurement(
    const std::span<const std::uint8_t> frame, const core::MonotonicTimeMs now_ms) noexcept {
  sgp30::Measurement measurement{};
  const sensirion::DecodeStatus decode = sgp30::decode_measurement(frame, measurement);
  if (decode != sensirion::DecodeStatus::ok || measurement.equivalent_co2_ppm < 400U ||
      measurement.equivalent_co2_ppm > 60'000U || measurement.total_voc_ppb > 60'000U) {
    return acquisition_error(core::operation_error(decode == sensirion::DecodeStatus::ok
                                                       ? core::OperationStatus::invalid_measurement
                                                       : decode_status(decode),
                                                   core::OperationContext::measurement),
                             now_ms);
  }

  const bool initializing = initialization_samples_ < kInitializationSampleCount;
  if (initializing) {
    ++initialization_samples_;
    lifecycle_.initialization_measurement_accepted(now_ms);
  } else {
    lifecycle_.measurement_accepted(now_ms);
  }
  phase_ = Phase::normal_wait;
  next_action_ms_ =
      core::monotonic_deadline_after(last_measurement_command_ms_, kMeasurementIntervalMs);

  const core::MetricQuality quality =
      initializing ? core::MetricQuality::degraded : core::MetricQuality::valid;
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_};
  metrics_.clear();
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::total_volatile_organic_compounds, measurement.total_voc_ppb,
                 now_ms, quality, identity_.instance_id)));
  static_cast<void>(metrics_.push_back(raw_metric(core::CapabilityId::equivalent_carbon_dioxide,
                                                  measurement.equivalent_co2_ppm, now_ms, quality,
                                                  identity_.instance_id)));
  result.metrics = metrics_.values();
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  return result;
}

core::DriverOperationResult Sgp30Driver::acquisition_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective recovery = lifecycle_.acquisition_failed(error, now_ms);
  const std::uint32_t error_count = lifecycle_.diagnostics().consecutive_errors;
  core::DriverOperationResult result{.status = error.status};
  static_cast<void>(result.events.push_back(
      error_event(now_ms, core::DiagnosticEventId::acquisition_error, error, error_count)));
  if (recovery.action == core::RecoveryAction::continue_acquisition) {
    phase_ = Phase::normal_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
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

core::DriverOperationResult Sgp30Driver::fail_recovery(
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

core::IoResult Sgp30Driver::write_command(const std::uint16_t command) noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return bus_->write(identity_.address, bytes);
}

core::IoResult Sgp30Driver::write_absolute_humidity(const std::uint16_t word) noexcept {
  const auto bytes = sensirion::command_with_word({kSetAbsoluteHumidityCommand, word});
  return bus_->write(identity_.address, bytes);
}

bool Sgp30Driver::accepts_runtime_input() const noexcept {
  return bus_ != nullptr && phase_ == Phase::normal_wait &&
         (lifecycle_.state() == core::DriverState::initializing ||
          lifecycle_.state() == core::DriverState::operational ||
          lifecycle_.state() == core::DriverState::degraded);
}

void Sgp30Driver::restart_initialization(const core::MonotonicTimeMs now_ms) noexcept {
  phase_ = Phase::normal_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementIntervalMs);
  last_measurement_command_ms_ = 0;
  initialization_samples_ = 0;
  reprobe_mode_ = false;
  has_applied_humidity_ = false;
  humidity_input_.state = core::DriverInputState::missing;
  humidity_input_.last_result =
      core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
}

std::span<const core::ProbeEndpoint> Sgp30Provider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Sgp30Provider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if (endpoint.address != kSensorAddress) {
    return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
  }
  endpoint_ = endpoint;
  phase_ = Phase::serial_command;
  result_ = pending(now_ms);
  return result_;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
core::ProbeResult Sgp30Provider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::serial_command) {
    const core::OperationStatus status = write_command(bus, kGetSerialNumberCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::serial_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kSerialDelayMs));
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
    const std::uint64_t serial = serial_number(words);
    if (serial == 0U) {
      return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
    }
    result_.identity = {
        .driver_type = "sgp30",
        .manufacturer = "Sensirion",
        .model = "SGP30",
        .manufacturer_serial = core::ManufacturerSerial::from_numeric(serial),
        .bus_id = endpoint_.bus_id,
        .address = endpoint_.address,
        .instance_id = serial,
    };
    phase_ = Phase::feature_command;
    return result_ = pending(now_ms);
  }
  if (phase_ == Phase::feature_command) {
    const core::OperationStatus status = write_command(bus, kGetFeatureSetCommand);
    if (status != core::OperationStatus::ok) {
      return terminal(core::ProbeState::failed, status);
    }
    phase_ = Phase::feature_response;
    return result_ = pending(core::monotonic_deadline_after(now_ms, kFeatureDelayMs));
  }
  if (phase_ == Phase::feature_response) {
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
    if (!feature_set_matches(words[0])) {
      return terminal(core::ProbeState::no_match, core::OperationStatus::no_match);
    }
    return terminal(core::ProbeState::matched, core::OperationStatus::ok);
  }
  return terminal(core::ProbeState::failed, core::OperationStatus::invalid_state);
}

core::ISensorDriver* Sgp30Provider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity);
  return &driver_;
}

void Sgp30Provider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  phase_ = Phase::idle;
  driver_.reset_instance();
}

core::ProbeResult Sgp30Provider::pending(
    const core::MonotonicTimeMs next_action_ms) const noexcept {
  core::ProbeResult result = result_;
  result.state = core::ProbeState::pending;
  result.status = core::OperationStatus::pending;
  result.next_action_ms = next_action_ms;
  return result;
}

core::ProbeResult Sgp30Provider::terminal(const core::ProbeState state,
                                          const core::OperationStatus status) noexcept {
  phase_ = Phase::terminal;
  result_.state = state;
  result_.status = status;
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

core::OperationStatus Sgp30Provider::write_command(core::II2cBus& bus,
                                                   const std::uint16_t command) const noexcept {
  const auto bytes = sensirion::command_bytes(command);
  return core::map_io_status(bus.write(endpoint_.address, bytes).status);
}

core::ProviderRegistryStatus register_sgp30_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sgp30Provider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
