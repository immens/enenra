#include "sgp4x_driver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"
#include "enenra/sensors/sgp4x_registration.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

namespace enenra::sensors {
namespace {

constexpr core::MonotonicTimeMs kConditioningMs = 9'000;
// With the selected 100 ms endpoint timeout, leave room for the transition and an emergency stop.
constexpr core::MonotonicTimeMs kLatestTransitionMs = 9'500;
constexpr core::MonotonicTimeMs kInputMaximumAgeMs = 5'000;
constexpr std::uint32_t kVocLearningSamples = 5'400;
constexpr std::uint32_t kNoxLearningSamples = 21'600;
constexpr core::DriverTimingProfile kTiming{.readiness_poll_ms = sgp4x::kSampleIntervalMs,
                                            .expected_update_ms = sgp4x::kSampleIntervalMs,
                                            .warmup_ms = kConditioningMs + 46'000,
                                            .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
                                            .recovery_delay_count = 3,
                                            .consecutive_errors_before_recovery = 3,
                                            .failed_reprobe_ms = 300'000};
constexpr auto kSgp40Timing = [] {
  auto profile = kTiming;
  profile.warmup_ms -= kConditioningMs;
  return profile;
}();
constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, sgp4x::kAddress}});
constexpr auto kSgp40Capabilities = std::to_array<core::SourceCapabilityDescriptor>(
    {{.capability = core::CapabilityId::voc_index,
      .source_id = "sgp40.voc_index",
      .value_type = core::ValueType::uint32,
      .freshness_ms = 4'000,
      .evidence_id = "sensirion_sgp40_gas_index_v3_2_0"}});
constexpr auto kSgp41Capabilities = std::to_array<core::SourceCapabilityDescriptor>(
    {{.capability = core::CapabilityId::voc_index,
      .source_id = "sgp41.voc_index",
      .value_type = core::ValueType::uint32,
      .freshness_ms = 4'000,
      .evidence_id = "sensirion_sgp41_gas_index_v3_2_0"},
     {.capability = core::CapabilityId::nox_index,
      .source_id = "sgp41.nox_index",
      .value_type = core::ValueType::uint32,
      .freshness_ms = 4'000,
      .evidence_id = "sensirion_sgp41_gas_index_v3_2_0"}});
constexpr auto kInputs = std::to_array<core::DriverInputDescriptor>(
    {{.capability = core::CapabilityId::temperature,
      .purpose = core::DriverInputPurpose::runtime_compensation,
      .requirement = core::DriverInputRequirement::optional,
      .quality_policy = core::DriverInputQualityPolicy::valid_only,
      .maximum_age_ms = kInputMaximumAgeMs,
      .minimum_value = -45.0F,
      .maximum_value = 130.0F},
     {.capability = core::CapabilityId::relative_humidity,
      .purpose = core::DriverInputPurpose::runtime_compensation,
      .requirement = core::DriverInputRequirement::optional,
      .quality_policy = core::DriverInputQualityPolicy::valid_only,
      .maximum_age_ms = kInputMaximumAgeMs,
      .minimum_value = 0.0F,
      .maximum_value = 100.0F}});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_SGP4X_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SGP4X_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_SGP4X_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_SGP4X_SOURCES == kSgp41Capabilities.size());
static_assert(CONFIG_ENENRA_CAPACITY_SGP4X_INPUTS == kInputs.size());
#endif

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationError error = {},
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, error, detail};
}

struct SamplePhase {
  core::MonotonicTimeMs previous_slot_ms;
  core::MonotonicTimeMs now_ms;
};

/// Returns the first phase-aligned sample slot at or after now without replaying missed slots.
[[nodiscard]] core::MonotonicTimeMs next_sample_slot(const SamplePhase phase) noexcept {
  constexpr auto maximum = std::numeric_limits<core::MonotonicTimeMs>::max();
  const auto next_slot_ms =
      core::monotonic_deadline_after(phase.previous_slot_ms, sgp4x::kSampleIntervalMs);
  if (next_slot_ms >= phase.now_ms || next_slot_ms == maximum) {
    return next_slot_ms;
  }

  const auto late_ms = phase.now_ms - next_slot_ms;
  const auto skipped_slots =
      (late_ms / sgp4x::kSampleIntervalMs) + (late_ms % sgp4x::kSampleIntervalMs == 0U ? 0U : 1U);
  if (skipped_slots > (maximum - next_slot_ms) / sgp4x::kSampleIntervalMs) {
    return maximum;
  }
  return core::monotonic_deadline_after(next_slot_ms, skipped_slots * sgp4x::kSampleIntervalMs);
}

}  // namespace

const core::DriverIdentity& Sgp4xDriver::identity() const noexcept { return identity_; }
std::span<const core::SourceCapabilityDescriptor> Sgp4xDriver::capabilities() const noexcept {
  return model_ == sgp4x::Model::sgp41
             ? std::span<const core::SourceCapabilityDescriptor>{kSgp41Capabilities}
             : std::span<const core::SourceCapabilityDescriptor>{kSgp40Capabilities};
}
const core::DriverTimingProfile& Sgp4xDriver::timing_profile() const noexcept {
  return model_ == sgp4x::Model::sgp41 ? kTiming : kSgp40Timing;
}
std::span<const core::DriverInputDescriptor> Sgp4xDriver::input_descriptors() const noexcept {
  return kInputs;
}
std::span<const core::DriverInputDiagnostic> Sgp4xDriver::input_diagnostics() const noexcept {
  return input_diagnostics_;
}
core::DriverState Sgp4xDriver::state() const noexcept { return lifecycle_.state(); }
core::DriverDiagnosticSnapshot Sgp4xDriver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}
std::span<const core::MaintenanceOperation> Sgp4xDriver::maintenance_operations() const noexcept {
  return {};
}
core::OperationStatus Sgp4xDriver::maintain(
    const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms,
    const core::MaintenanceParameters /*parameters*/) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

void Sgp4xDriver::configure(core::II2cBus& bus, const core::DriverIdentity identity,
                            const sgp4x::Model model) noexcept {
  bus_ = &bus;
  identity_ = identity;
  model_ = model;
  lifecycle_.configure(timing_profile());
  lifecycle_.detected();
  phase_ = Phase::inactive;
  recovering_ = false;
  reprobe_attempt_ = false;
  inputs_ = {};
  for (std::size_t index = 0; index < kInputs.size(); ++index) {
    input_diagnostics_[index] = {.capability = kInputs[index].capability};
  }
}

void Sgp4xDriver::reset() noexcept {
  // Do not assign a temporary complete driver: its estimator/input storage exceeds the target
  // stack-frame budget. The owning provider is quiesced and configure()/initialize() overwrite
  // the remaining private buffers before they can be used again.
  bus_ = nullptr;
  identity_ = {};
  phase_ = Phase::inactive;
  lifecycle_.unavailable();
  metrics_.clear();
  inputs_ = {};
  input_diagnostics_ = {};
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  measurement_slot_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
}

core::DriverInputResult Sgp4xDriver::update_input(const core::DriverInputUpdate& update,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  if (update.contract_version != core::kDriverInputContractVersion ||
      (update.capability != core::CapabilityId::temperature &&
       update.capability != core::CapabilityId::relative_humidity)) {
    return {.status = core::OperationStatus::unsupported,
            .state = core::DriverInputState::rejected};
  }
  const std::size_t index = update.capability == core::CapabilityId::temperature ? 0U : 1U;
  auto& diagnostic = input_diagnostics_[index];
  inputs_[index] = {};
  diagnostic.last_application = core::DriverInputApplication::none;
  diagnostic.last_observed_ms = update.metric.has_value ? update.metric.timestamp_ms : now_ms;
  diagnostic.last_result =
      core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
  if (update.state != core::DriverInputState::pending) {
    diagnostic.state = update.state;
    return {.state = update.state};
  }
  inputs_[index] = update.metric;
  if (!input_usable(index, now_ms) || bus_ == nullptr || phase_ == Phase::inactive) {
    inputs_[index] = {};
    diagnostic.state = core::DriverInputState::rejected;
    diagnostic.last_result.status = core::OperationStatus::invalid_argument;
    return {.status = core::OperationStatus::invalid_argument, .state = diagnostic.state};
  }
  diagnostic.state = core::DriverInputState::pending;
  diagnostic.last_application = core::DriverInputApplication::staged;
  // Active acknowledges ownership to the dispatcher; driver diagnostics stay pending until a
  // command carries both inputs.
  return {.state = core::DriverInputState::active,
          .application = core::DriverInputApplication::staged};
}

bool Sgp4xDriver::input_usable(const std::size_t index,
                               const core::MonotonicTimeMs now_ms) const noexcept {
  const auto& metric = inputs_[index];
  return metric.has_value && metric.capability == kInputs[index].capability &&
         metric.kind == core::MetricKind::canonical &&
         metric.quality == core::MetricQuality::valid &&
         metric.value.type == core::ValueType::float32 &&
         core::monotonic_elapsed(now_ms, metric.timestamp_ms) <= kInputMaximumAgeMs &&
         std::isfinite(metric.value.float32_value) &&
         metric.value.float32_value >= kInputs[index].minimum_value &&
         metric.value.float32_value <= kInputs[index].maximum_value;
}

core::DriverOperationResult Sgp4xDriver::pending() const noexcept {
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::IoResult Sgp4xDriver::stop_heater() noexcept {
  return bus_->write(sgp4x::kAddress, sensirion::command_bytes(sgp4x::kHeaterOffCommand));
}

core::DriverOperationResult Sgp4xDriver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ != Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state};
  }
  lifecycle_.initializing();
  recovering_ = false;
  reprobe_attempt_ = false;
  return initialize(now_ms);
}

core::DriverOperationResult Sgp4xDriver::initialize(const core::MonotonicTimeMs now_ms) noexcept {
  const auto io = stop_heater();
  if (io.status != core::IoStatus::ok) {
    return restart_failure(core::map_io_error(io, core::OperationContext::initialization), now_ms);
  }
  algorithm_.reset(model_);
  accepted_samples_ = 0;
  metrics_.clear();
  for (auto& diagnostic : input_diagnostics_) {
    diagnostic.state = core::DriverInputState::missing;
    diagnostic.last_application = core::DriverInputApplication::none;
  }
  inputs_ = {};
  phase_ = Phase::off_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, sgp4x::kShortCommandDelayMs);
  return pending();
}

core::DriverOperationResult Sgp4xDriver::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive) {
    return {.status = core::OperationStatus::invalid_state};
  }
  if (now_ms < next_action_ms_) {
    return pending();
  }
  if (phase_ == Phase::recovery_wait || phase_ == Phase::reprobe) {
    return recover(now_ms);
  }
  if (phase_ == Phase::off_wait && model_ == sgp4x::Model::sgp41) {
    const auto io =
        bus_->write(sgp4x::kAddress, sgp4x::measurement_command(sgp4x::kConditioningCommand));
    if (io.status != core::IoStatus::ok) {
      return restart_failure(core::map_io_error(io, core::OperationContext::initialization),
                             now_ms);
    }
    phase_ = Phase::conditioning_wait;
    conditioning_started_ms_ = now_ms;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kConditioningMs);
    return pending();
  }
  if (phase_ == Phase::conditioning_wait &&
      core::monotonic_elapsed(now_ms, conditioning_started_ms_) >= kLatestTransitionMs) {
    return restart_failure(core::operation_error(core::OperationStatus::timeout,
                                                 core::OperationContext::initialization),
                           now_ms);
  }
  return phase_ == Phase::response ? read_measurement(now_ms) : measure(now_ms);
}

void Sgp4xDriver::record_inputs(const bool canonical_pair, const core::IoResult result,
                                const core::MonotonicTimeMs now_ms) noexcept {
  for (std::size_t index = 0; index < inputs_.size(); ++index) {
    auto& diagnostic = input_diagnostics_[index];
    diagnostic.last_application = core::DriverInputApplication::none;
    diagnostic.last_result = core::map_io_error(result, core::OperationContext::runtime_input);
    if (!canonical_pair) {
      diagnostic.state = inputs_[index].has_value ? core::DriverInputState::stale
                                                  : core::DriverInputState::missing;
      if (input_usable(index, now_ms)) {
        diagnostic.state = core::DriverInputState::pending;
      }
    } else if (result.status != core::IoStatus::ok) {
      diagnostic.state = core::DriverInputState::apply_failed;
    } else {
      diagnostic.state = core::DriverInputState::active;
      diagnostic.last_application = core::DriverInputApplication::applied;
      diagnostic.last_applied_ms = now_ms;
      diagnostic.last_applied_provenance = inputs_[index].provenance;
      diagnostic.has_last_applied = true;
    }
  }
}

core::DriverOperationResult Sgp4xDriver::measure(const core::MonotonicTimeMs now_ms) noexcept {
  // The first ordinary sample establishes the one-second phase. Later calls retain the
  // previously advertised slot even when common orchestration dispatches it late.
  measurement_slot_ms_ = phase_ == Phase::measurement_wait ? next_action_ms_ : now_ms;
  sgp4x::Compensation compensation{};
  const bool canonical_pair =
      input_usable(0, now_ms) && input_usable(1, now_ms) &&
      sgp4x::encode_compensation(inputs_[0].value.float32_value, inputs_[1].value.float32_value,
                                 compensation);
  const auto command = model_ == sgp4x::Model::sgp41 ? sgp4x::kSgp41MeasurementCommand
                                                     : sgp4x::kSgp40MeasurementCommand;
  const auto io = bus_->write(sgp4x::kAddress, sgp4x::measurement_command(command, compensation));
  record_inputs(canonical_pair, io, now_ms);
  if (io.status != core::IoStatus::ok) {
    const auto error = core::map_io_error(io, core::OperationContext::measurement);
    return phase_ == Phase::conditioning_wait || recovering_ ? restart_failure(error, now_ms)
                                                             : acquisition_failure(error, now_ms);
  }
  phase_ = Phase::response;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, model_ == sgp4x::Model::sgp41
                                                               ? sgp4x::kSgp41ResponseDelayMs
                                                               : sgp4x::kSgp40ResponseDelayMs);
  return pending();
}

void Sgp4xDriver::append_index(const core::CapabilityId capability, const std::uint32_t value,
                               const core::MonotonicTimeMs now_ms) noexcept {
  if (value == 0U) {
    return;
  }
  const bool learning =
      accepted_samples_ <
      (capability == core::CapabilityId::voc_index ? kVocLearningSamples : kNoxLearningSamples);
  static_cast<void>(metrics_.push_back(
      {.capability = capability,
       .value = core::MetricValue::from_uint32(value),
       .timestamp_ms = now_ms,
       .quality = learning ? core::MetricQuality::degraded : core::MetricQuality::valid,
       .reason =
           learning ? core::QualityReason::accuracy_not_guaranteed : core::QualityReason::none,
       .kind = core::MetricKind::raw,
       .provenance = {"sgp4x", identity_.instance_id, core::capability_bit(capability)},
       .has_value = true}));
}

core::DriverOperationResult Sgp4xDriver::read_measurement(
    const core::MonotonicTimeMs now_ms) noexcept {
  std::array<std::uint8_t, 6> frame{};
  const auto response =
      std::span<std::uint8_t>{frame}.first(model_ == sgp4x::Model::sgp41 ? 6U : 3U);
  const auto io = bus_->read(sgp4x::kAddress, response);
  sgp4x::RawSignals raw{};
  const auto status = io.status == core::IoStatus::ok ? sgp4x::decode_signals(response, model_, raw)
                                                      : core::map_io_status(io.status);
  sgp4x::Indices indices{};
  if (status != core::OperationStatus::ok || !algorithm_.process(raw, indices)) {
    const auto error = io.status != core::IoStatus::ok
                           ? core::map_io_error(io, core::OperationContext::measurement)
                           : core::operation_error(status == core::OperationStatus::ok
                                                       ? core::OperationStatus::invalid_measurement
                                                       : status,
                                                   core::OperationContext::measurement);
    return recovering_ ? restart_failure(error, now_ms) : acquisition_failure(error, now_ms);
  }
  accepted_samples_ = std::min(accepted_samples_ + 1U, kNoxLearningSamples);
  metrics_.clear();
  append_index(core::CapabilityId::voc_index, indices.voc, now_ms);
  if (model_ == sgp4x::Model::sgp41) {
    append_index(core::CapabilityId::nox_index, indices.nox, now_ms);
  }
  core::DriverOperationResult result{.status = core::OperationStatus::ok};
  if (recovering_) {
    lifecycle_.recovery_succeeded();
    recovering_ = false;
    reprobe_attempt_ = false;
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::recovery_succeeded)));
  }
  if (indices.voc == 0U) {
    lifecycle_.initialization_measurement_accepted(now_ms);
  } else {
    lifecycle_.measurement_accepted(now_ms);
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::measurement_accepted)));
  }
  phase_ = Phase::measurement_wait;
  // Response processing time never shifts the physical sampling phase. A complete overrun
  // skips expired slots rather than replaying raw samples or advancing the estimator in a burst.
  next_action_ms_ = next_sample_slot({.previous_slot_ms = measurement_slot_ms_, .now_ms = now_ms});
  result.next_action_ms = next_action_ms_;
  result.metrics = metrics_.values();
  return result;
}

core::DriverOperationResult Sgp4xDriver::acquisition_failure(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const auto directive = lifecycle_.acquisition_failed(error, now_ms);
  if (directive.action != core::RecoveryAction::continue_acquisition) {
    return restart_failure(error, now_ms);
  }
  phase_ = Phase::measurement_wait;
  next_action_ms_ = next_sample_slot({.previous_slot_ms = measurement_slot_ms_, .now_ms = now_ms});
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::acquisition_error, error,
                                    lifecycle_.diagnostics().consecutive_errors)));
  return result;
}

core::DriverOperationResult Sgp4xDriver::restart_failure(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const auto off = stop_heater();
  const bool already_recovering = recovering_;
  const auto directive = already_recovering ? lifecycle_.recovery_failed(error, reprobe_attempt_)
                                            : lifecycle_.begin_recovery(error);
  recovering_ = true;
  reprobe_attempt_ = directive.action == core::RecoveryAction::wait_for_reprobe;
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(event(now_ms,
                                    already_recovering ? core::DiagnosticEventId::recovery_failed
                                                       : core::DiagnosticEventId::recovery_started,
                                    error, directive.recovery_cycle)));
  if (off.status != core::IoStatus::ok) {
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::device_fault,
                                      core::map_io_error(off, core::OperationContext::shutdown))));
  } else if (reprobe_attempt_) {
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::driver_failed, error)));
  }
  return result;
}

core::DriverOperationResult Sgp4xDriver::recover(const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::recovery_wait) {
    recovery_probe_.begin({identity_.bus_id, identity_.address}, now_ms);
    phase_ = Phase::reprobe;
  }
  const auto probe = recovery_probe_.step(*bus_, now_ms);
  if (probe.state == core::ProbeState::pending) {
    next_action_ms_ = probe.next_action_ms;
    return pending();
  }
  if (probe.state != core::ProbeState::matched ||
      probe.identity.instance_id != identity_.instance_id || recovery_probe_.model() != model_) {
    return restart_failure(probe.state == core::ProbeState::matched
                               ? core::operation_error(core::OperationStatus::no_match,
                                                       core::OperationContext::identity)
                               : recovery_probe_.error(),
                           now_ms);
  }
  return initialize(now_ms);
}

core::DriverOperationResult Sgp4xDriver::shutdown(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr) {
    return {.status = core::OperationStatus::invalid_state};
  }
  const auto error = core::map_io_error(stop_heater(), core::OperationContext::shutdown);
  phase_ = Phase::inactive;
  lifecycle_.unavailable();
  inputs_ = {};
  for (auto& diagnostic : input_diagnostics_) {
    diagnostic.state = core::DriverInputState::missing;
    diagnostic.last_application = core::DriverInputApplication::none;
  }
  next_action_ms_ = std::numeric_limits<core::MonotonicTimeMs>::max();
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::shutdown, error)));
  return result;
}

std::span<const core::ProbeEndpoint> Sgp4xProvider::endpoints() const noexcept {
  return kEndpoints;
}
core::ProbeResult Sgp4xProvider::begin_probe(const core::ProbeEndpoint endpoint,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  probe_.begin(endpoint, now_ms);
  return probe_.result();
}
core::ProbeResult Sgp4xProvider::step_probe(core::II2cBus& bus,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  return probe_.step(bus, now_ms);
}
core::ISensorDriver* Sgp4xProvider::create(core::II2cBus& bus) noexcept {
  if (probe_.result().state != core::ProbeState::matched) {
    return nullptr;
  }
  driver_.configure(bus, probe_.result().identity, probe_.model());
  return &driver_;
}
void Sgp4xProvider::reset() noexcept {
  probe_ = {};
  driver_.reset();
}

core::ProviderRegistryStatus register_sgp4x_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Sgp4xProvider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
