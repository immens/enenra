#include "bme280_bmp280_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace enenra::sensors {
namespace {

constexpr std::uint8_t kChipIdRegister = 0xD0;
constexpr std::uint8_t kResetRegister = 0xE0;
constexpr std::uint8_t kResetCommand = 0xB6;
constexpr std::uint8_t kTemperaturePressureCalibrationRegister = 0x88;
constexpr std::uint8_t kHumidityCalibrationRegister = 0xE1;
constexpr std::uint8_t kControlHumidityRegister = 0xF2;
constexpr std::uint8_t kStatusRegister = 0xF3;
constexpr std::uint8_t kControlMeasurementRegister = 0xF4;
constexpr std::uint8_t kConfigurationRegister = 0xF5;
constexpr std::uint8_t kMeasurementRegister = 0xF7;
static_assert(kStatusRegister == kControlHumidityRegister + 1U);
static_assert(kControlMeasurementRegister == kStatusRegister + 1U);
constexpr std::uint8_t kHumidityOversampling1 = 0x01;
constexpr std::uint8_t kFilterOff = 0x00;
constexpr std::uint8_t kForcedTemperaturePressureOversampling1 = 0x25;
constexpr core::MonotonicTimeMs kStartupDelayMs = 2;
// Bosch calculates 9.3 ms for the selected x1/x1/x1 conversion. Twelve scheduler
// milliseconds guarantee at least 11 ms after millisecond timestamp truncation.
constexpr core::MonotonicTimeMs kMeasurementDelayMs = 12;
constexpr core::MonotonicTimeMs kCadenceMs = 1'000;
constexpr core::MonotonicTimeMs kFreshnessMs = 3'000;
constexpr core::DriverTimingProfile kTimingProfile{
    .readiness_poll_ms = kMeasurementDelayMs,
    .expected_update_ms = kCadenceMs,
    .warmup_ms = 0,
    .recovery_delays_ms = {1'000, 5'000, 30'000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300'000,
};
constexpr auto kEndpoints = std::to_array<core::ProbeEndpoint>({{0, 0x76}, {0, 0x77}});
constexpr auto kBmeCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::temperature, "bme280.temperature", core::ValueType::float32, kFreshnessMs,
     "bosch_bme280_datasheet"},
    {core::CapabilityId::relative_humidity, "bme280.relative_humidity", core::ValueType::float32,
     kFreshnessMs, "bosch_bme280_datasheet"},
    {core::CapabilityId::atmospheric_pressure, "bme280.atmospheric_pressure",
     core::ValueType::float32, kFreshnessMs, "bosch_bme280_datasheet"},
});
constexpr auto kBmpCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::temperature, "bmp280.temperature", core::ValueType::float32, kFreshnessMs,
     "bosch_bmp280_datasheet"},
    {core::CapabilityId::atmospheric_pressure, "bmp280.atmospheric_pressure",
     core::ValueType::float32, kFreshnessMs, "bosch_bmp280_datasheet"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_ENENRA_CAPACITY_BME280_BMP280_PROVIDERS == 1);
static_assert(CONFIG_ENENRA_CAPACITY_BME280_BMP280_INSTANCES == 1);
static_assert(CONFIG_ENENRA_CAPACITY_BME280_BMP280_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_ENENRA_CAPACITY_BME280_BMP280_SOURCES == kBmeCapabilities.size());
static_assert(kBmpCapabilities.size() <= CONFIG_ENENRA_CAPACITY_BME280_BMP280_SOURCES);
static_assert(CONFIG_ENENRA_CAPACITY_BME280_BMP280_INPUTS == 0);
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
                                                const std::uint32_t event_detail = 0) noexcept {
  return {
      now_ms, id,
      core::operation_error(error.status, core::event_context(id), error.detail, error.operation),
      event_detail};
}

[[nodiscard]] core::Metric raw_metric(const core::CapabilityId capability, const float value,
                                      const core::MonotonicTimeMs now_ms,
                                      const core::DriverIdentity& identity) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = now_ms,
      .quality = core::MetricQuality::valid,
      .reason = core::QualityReason::none,
      .kind = core::MetricKind::raw,
      .provenance = {identity.model, identity.instance_id, core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] constexpr std::uint64_t fallback_instance_id(const core::ProbeEndpoint endpoint,
                                                           const std::uint8_t chip_id) noexcept {
  return 0xB000'0000ULL | static_cast<std::uint64_t>(endpoint.bus_id) << 16U |
         static_cast<std::uint64_t>(endpoint.address) << 8U | chip_id;
}

[[nodiscard]] constexpr std::string_view model_name(const bme280_bmp280::Variant variant) noexcept {
  return variant == bme280_bmp280::Variant::bme280 ? "BME280" : "BMP280";
}

[[nodiscard]] core::OperationStatus decode_status(
    const bme280_bmp280::DecodeStatus status) noexcept {
  switch (status) {
    case bme280_bmp280::DecodeStatus::ok:
      return core::OperationStatus::ok;
    case bme280_bmp280::DecodeStatus::size_mismatch:
      return core::OperationStatus::response_size_mismatch;
    case bme280_bmp280::DecodeStatus::invalid_calibration:
      return core::OperationStatus::configuration_mismatch;
    case bme280_bmp280::DecodeStatus::raw_measurement_unavailable:
      return core::OperationStatus::not_ready;
    case bme280_bmp280::DecodeStatus::invalid_measurement:
      return core::OperationStatus::invalid_measurement;
  }
  return core::OperationStatus::malformed_response;
}

[[nodiscard]] constexpr std::uint8_t unavailable_mask(
    const bme280_bmp280::RawMeasurement& raw, const bme280_bmp280::Variant variant) noexcept {
  return static_cast<std::uint8_t>(
      (raw.pressure == 0x80000U ? 0x01U : 0U) | (raw.temperature == 0x80000U ? 0x02U : 0U) |
      (variant == bme280_bmp280::Variant::bme280 && raw.humidity == 0x8000U ? 0x04U : 0U));
}

void saturating_increment(std::uint32_t& value) noexcept {
  if (value != std::numeric_limits<std::uint32_t>::max()) {
    ++value;
  }
}

}  // namespace

Bme280Bmp280Driver::Bme280Bmp280Driver() noexcept { reset_instance(); }

const core::DriverIdentity& Bme280Bmp280Driver::identity() const noexcept { return identity_; }

std::span<const core::SourceCapabilityDescriptor> Bme280Bmp280Driver::capabilities()
    const noexcept {
  if (variant_ == bme280_bmp280::Variant::bme280) {
    return kBmeCapabilities;
  }
  if (variant_ == bme280_bmp280::Variant::bmp280) {
    return kBmpCapabilities;
  }
  return {};
}

const core::DriverTimingProfile& Bme280Bmp280Driver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> Bme280Bmp280Driver::input_descriptors()
    const noexcept {
  return {};
}

core::DriverInputResult Bme280Bmp280Driver::update_input(
    const core::DriverInputUpdate& update, const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(update);
  static_cast<void>(now_ms);
  return {.status = core::OperationStatus::unsupported, .state = core::DriverInputState::rejected};
}

std::span<const core::DriverInputDiagnostic> Bme280Bmp280Driver::input_diagnostics()
    const noexcept {
  return {};
}

core::DriverState Bme280Bmp280Driver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult Bme280Bmp280Driver::start(const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  lifecycle_.initializing();
  return start_initialization(now_ms, false);
}

core::DriverOperationResult Bme280Bmp280Driver::service(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || phase_ == Phase::inactive || now_ms < next_action_ms_) {
    return {.status = phase_ == Phase::inactive ? core::OperationStatus::invalid_state
                                                : core::OperationStatus::pending,
            .next_action_ms = next_action_ms_};
  }
  if (phase_ == Phase::failed_wait) {
    phase_ = Phase::reprobe;
  }
  if (phase_ == Phase::reprobe) {
    std::array<std::uint8_t, 1> chip_id{};
    core::OperationError error = core::map_io_error(read_registers(kChipIdRegister, chip_id),
                                                    core::OperationContext::recovery);
    if (error.status != core::OperationStatus::ok ||
        bme280_bmp280::variant_from_chip_id(chip_id[0]) != variant_) {
      if (error.status == core::OperationStatus::ok) {
        error = core::operation_error(core::OperationStatus::no_match,
                                      core::OperationContext::recovery);
      }
      return fail_recovery(error, now_ms);
    }
    return start_initialization(now_ms, true);
  }
  if (phase_ == Phase::recovery_wait) {
    return start_initialization(now_ms, true);
  }
  if (phase_ <= Phase::configure_filter) {
    return initialize_step(now_ms);
  }
  return acquire_step(now_ms);
}

core::DriverDiagnosticSnapshot Bme280Bmp280Driver::diagnostics() const noexcept {
  core::DriverDiagnosticSnapshot result = lifecycle_.diagnostics();
  result.first_raw_unavailable = raw_unavailable_trace_.first.original;
  return result;
}

const core::RawUnavailableTrace* Bme280Bmp280Driver::raw_unavailable_trace() const noexcept {
  return &raw_unavailable_trace_;
}

std::span<const core::MaintenanceOperation> Bme280Bmp280Driver::maintenance_operations()
    const noexcept {
  return {};
}

core::OperationStatus Bme280Bmp280Driver::maintain(
    const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms,
    const core::MaintenanceParameters /*parameters*/) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult Bme280Bmp280Driver::shutdown(
    const core::MonotonicTimeMs now_ms) noexcept {
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  lifecycle_.unavailable();
  core::DriverOperationResult result{};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::shutdown, core::OperationStatus::ok)));
  return result;
}

void Bme280Bmp280Driver::configure(core::II2cBus& bus, const core::DriverIdentity identity,
                                   const bme280_bmp280::Variant variant) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  variant_ = variant;
  raw_unavailable_trace_.instance_id = identity.instance_id;
  lifecycle_.detected();
}

void Bme280Bmp280Driver::reset_instance() noexcept {
  bus_ = nullptr;
  identity_ = {};
  variant_ = bme280_bmp280::Variant::unknown;
  calibration_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_started_ms_ = 0;
  recovering_ = false;
  raw_unavailable_trace_ = {};
  previous_accepted_frame_ = {};
  previous_accepted_ms_ = 0U;
  previous_accepted_present_ = false;
  lifecycle_.configure(kTimingProfile);
}

void Bme280Bmp280Driver::capture_raw_unavailable(const bme280_bmp280::RawMeasurement& raw,
                                                 const std::span<const std::uint8_t> frame,
                                                 const core::MonotonicTimeMs now_ms) noexcept {
  core::RawUnavailableTrace::Capture capture{};
  auto& original = capture.original;
  original.present = true;
  original.occurred_ms = now_ms;
  original.raw_pressure = raw.pressure;
  original.raw_temperature = raw.temperature;
  original.raw_humidity = raw.humidity;
  original.unavailable_mask = unavailable_mask(raw, variant_);
  capture.frame_size = static_cast<std::uint8_t>(frame.size());
  for (std::size_t index = 0U; index < frame.size(); ++index) {
    capture.raw_frame[index] = frame[index];
  }
  capture.previous_accepted_present = previous_accepted_present_;
  capture.previous_accepted_ms = previous_accepted_ms_;
  capture.previous_accepted_frame = previous_accepted_frame_;
  const core::MonotonicTimeMs elapsed = core::monotonic_elapsed(now_ms, measurement_started_ms_);
  original.trigger_to_read_ms =
      static_cast<std::uint16_t>(elapsed > std::numeric_limits<std::uint16_t>::max()
                                     ? std::numeric_limits<std::uint16_t>::max()
                                     : elapsed);
  original.register_start = kControlHumidityRegister;
  std::array<std::uint8_t, 4> register_values{};
  const core::IoResult io = read_registers(kControlHumidityRegister, register_values);
  original.register_read_status = io.status;
  original.register_read_detail = io.detail;
  if (io.status == core::IoStatus::ok) {
    for (std::size_t index = 0U; index < original.register_values.size(); ++index) {
      original.register_values[index] = register_values[index];
    }
    capture.config_reg = register_values[3];
  }
  const core::IoResult repeat_io =
      read_registers(kMeasurementRegister, {capture.repeated_frame.data(), frame.size()});
  capture.repeat_read_status = repeat_io.status;
  capture.repeat_read_detail = repeat_io.detail;
  if (repeat_io.status == core::IoStatus::ok) {
    bme280_bmp280::RawMeasurement repeated{};
    static_cast<void>(bme280_bmp280::parse_measurement(
        {capture.repeated_frame.data(), frame.size()}, variant_, repeated));
    capture.repeat_unavailable_mask = unavailable_mask(repeated, variant_);
  }
  bool repeated_frame_equal = repeat_io.status == core::IoStatus::ok;
  for (std::size_t index = 0U; index < frame.size() && repeated_frame_equal; ++index) {
    repeated_frame_equal = capture.raw_frame[index] == capture.repeated_frame[index];
  }
  if (!raw_unavailable_trace_.first.original.present) {
    raw_unavailable_trace_.first = capture;
  }
  raw_unavailable_trace_.last = capture;
  saturating_increment(raw_unavailable_trace_.raw_unavailable_count);
  for (std::size_t index = 0U; index < raw_unavailable_trace_.raw_unavailable_field_counts.size();
       ++index) {
    if ((original.unavailable_mask & (1U << index)) != 0U) {
      saturating_increment(raw_unavailable_trace_.raw_unavailable_field_counts[index]);
    }
  }
  auto& trace = raw_unavailable_trace_;
  if (trace.recent_raw_unavailable_count == trace.recent_raw_unavailable.size()) {
    for (std::size_t index = 1U; index < trace.recent_raw_unavailable.size(); ++index) {
      trace.recent_raw_unavailable[index - 1U] = trace.recent_raw_unavailable[index];
    }
    saturating_increment(trace.raw_unavailable_overwrite_count);
  } else {
    ++trace.recent_raw_unavailable_count;
  }
  auto& signature = trace.recent_raw_unavailable[trace.recent_raw_unavailable_count - 1U];
  signature = {
      .occurred_ms = original.occurred_ms,
      .trigger_to_read_ms = original.trigger_to_read_ms,
      .unavailable_mask = original.unavailable_mask,
      .repeat_unavailable_mask = capture.repeat_unavailable_mask,
      .status_reg = original.register_values[1],
      .ctrl_meas = original.register_values[2],
      .register_read_status = original.register_read_status,
      .repeat_read_status = capture.repeat_read_status,
      .repeated_frame_equal = repeated_frame_equal,
  };
}

core::DriverOperationResult Bme280Bmp280Driver::start_initialization(
    const core::MonotonicTimeMs now_ms, const bool recovery) noexcept {
  const core::OperationContext context =
      recovery ? core::OperationContext::recovery : core::OperationContext::initialization;
  const core::OperationError error =
      core::map_io_error(write_register(kResetRegister, kResetCommand), context);
  if (error.status != core::OperationStatus::ok) {
    return recovery ? fail_recovery(error, now_ms) : initialization_error(error, now_ms);
  }
  recovering_ = recovery;
  if (!recovery) {
    lifecycle_.initializing();
  }
  calibration_ = {};
  phase_ = Phase::initialization_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kStartupDelayMs);
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Bme280Bmp280Driver::initialize_step(
    const core::MonotonicTimeMs now_ms) noexcept {
  const core::OperationContext context =
      recovering_ ? core::OperationContext::recovery : core::OperationContext::initialization;
  core::OperationError error = core::operation_error(core::OperationStatus::ok, context);
  if (phase_ == Phase::initialization_wait) {
    phase_ = Phase::calibration_temperature_pressure;
  }
  if (phase_ == Phase::calibration_temperature_pressure) {
    std::array<std::uint8_t, 26> bytes{};
    error =
        core::map_io_error(read_registers(kTemperaturePressureCalibrationRegister, bytes), context);
    if (error.status == core::OperationStatus::ok) {
      error = core::operation_error(
          decode_status(bme280_bmp280::parse_temperature_pressure_calibration(bytes, calibration_)),
          context);
    }
    phase_ = variant_ == bme280_bmp280::Variant::bme280 ? Phase::calibration_humidity
                                                        : Phase::configure_filter;
  } else if (phase_ == Phase::calibration_humidity) {
    std::array<std::uint8_t, 7> bytes{};
    error = core::map_io_error(read_registers(kHumidityCalibrationRegister, bytes), context);
    if (error.status == core::OperationStatus::ok) {
      error = core::operation_error(
          decode_status(bme280_bmp280::parse_humidity_calibration(bytes, calibration_)), context);
    }
    phase_ = Phase::configure_humidity;
  } else if (phase_ == Phase::configure_humidity) {
    error = core::map_io_error(write_register(kControlHumidityRegister, kHumidityOversampling1),
                               context);
    phase_ = Phase::configure_filter;
  } else if (phase_ == Phase::configure_filter) {
    error = core::map_io_error(write_register(kConfigurationRegister, kFilterOff), context);
    phase_ = Phase::trigger_measurement;
  }
  if (error.status != core::OperationStatus::ok) {
    return recovering_ ? fail_recovery(error, now_ms) : initialization_error(error, now_ms);
  }
  next_action_ms_ = now_ms;
  if (phase_ == Phase::trigger_measurement && recovering_) {
    recovering_ = false;
    lifecycle_.recovery_succeeded();
    core::DriverOperationResult result{.status = core::OperationStatus::pending,
                                       .next_action_ms = next_action_ms_};
    static_cast<void>(result.events.push_back(
        event(now_ms, core::DiagnosticEventId::recovery_succeeded, core::OperationStatus::ok)));
    return result;
  }
  return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
}

core::DriverOperationResult Bme280Bmp280Driver::acquire_step(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::trigger_measurement) {
    const core::OperationError error = core::map_io_error(
        write_register(kControlMeasurementRegister, kForcedTemperaturePressureOversampling1),
        core::OperationContext::measurement);
    if (error.status != core::OperationStatus::ok) {
      return handle_error(error, now_ms);
    }
    measurement_started_ms_ = now_ms;
    phase_ = Phase::read_measurement;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 8> bytes{};
  const std::size_t size = variant_ == bme280_bmp280::Variant::bme280 ? 8U : 6U;
  core::OperationError error =
      core::map_io_error(read_registers(kMeasurementRegister, {bytes.data(), size}),
                         core::OperationContext::measurement);
  bme280_bmp280::RawMeasurement raw{};
  bme280_bmp280::Measurement measurement{};
  if (error.status == core::OperationStatus::ok) {
    const bme280_bmp280::DecodeStatus decoded =
        bme280_bmp280::parse_measurement({bytes.data(), size}, variant_, raw);
    if (decoded == bme280_bmp280::DecodeStatus::raw_measurement_unavailable) {
      capture_raw_unavailable(raw, {bytes.data(), size}, now_ms);
    }
    error = core::operation_error(decode_status(decoded), core::OperationContext::measurement);
  }
  if (error.status == core::OperationStatus::ok) {
    error = core::operation_error(
        decode_status(bme280_bmp280::compensate(raw, calibration_, variant_, measurement)),
        core::OperationContext::measurement);
  }
  const float temperature = static_cast<float>(measurement.temperature_centi_celsius) / 100.0F;
  const float pressure = static_cast<float>(measurement.pressure_pa_x100) / 10'000.0F;
  const float humidity = static_cast<float>(measurement.humidity_percent_x1024) / 1'024.0F;
  if (error.status != core::OperationStatus::ok || !std::isfinite(temperature) ||
      !std::isfinite(pressure) || temperature < -40.0F || temperature > 85.0F ||
      pressure < 300.0F || pressure > 1'100.0F ||
      (measurement.has_humidity &&
       (!std::isfinite(humidity) || humidity < 0.0F || humidity > 100.0F))) {
    if (error.status == core::OperationStatus::ok) {
      error = core::operation_error(core::OperationStatus::invalid_measurement,
                                    core::OperationContext::measurement);
    }
    return handle_error(error, now_ms);
  }

  lifecycle_.measurement_accepted(now_ms);
  previous_accepted_frame_ = bytes;
  previous_accepted_ms_ = now_ms;
  previous_accepted_present_ = true;
  phase_ = Phase::trigger_measurement;
  next_action_ms_ = core::monotonic_deadline_after(measurement_started_ms_, kCadenceMs);
  core::DriverOperationResult result{.status = core::OperationStatus::ok,
                                     .next_action_ms = next_action_ms_};
  metrics_.clear();
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::temperature, temperature, now_ms, identity_)));
  if (measurement.has_humidity) {
    static_cast<void>(metrics_.push_back(
        raw_metric(core::CapabilityId::relative_humidity, humidity, now_ms, identity_)));
  }
  static_cast<void>(metrics_.push_back(
      raw_metric(core::CapabilityId::atmospheric_pressure, pressure, now_ms, identity_)));
  result.metrics = metrics_.values();
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::measurement_accepted, core::OperationStatus::ok)));
  return result;
}

core::DriverOperationResult Bme280Bmp280Driver::handle_error(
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

core::DriverOperationResult Bme280Bmp280Driver::initialization_error(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective directive = lifecycle_.begin_recovery(error);
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  core::DriverOperationResult result{.status = error.status, .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(error_event(
      now_ms, core::DiagnosticEventId::recovery_started, error, directive.recovery_cycle)));
  return result;
}

core::DriverOperationResult Bme280Bmp280Driver::fail_recovery(
    const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  const bool reprobe = phase_ == Phase::reprobe;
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

core::IoResult Bme280Bmp280Driver::write_register(const std::uint8_t reg,
                                                  const std::uint8_t value) noexcept {
  const std::array<std::uint8_t, 2> bytes{reg, value};
  return bus_->write(identity_.address, bytes);
}

core::IoResult Bme280Bmp280Driver::read_registers(const std::uint8_t reg,
                                                  const std::span<std::uint8_t> bytes) noexcept {
  const std::array<std::uint8_t, 1> request{reg};
  return bus_->write_read(identity_.address, request, bytes);
}

std::span<const core::ProbeEndpoint> Bme280Bmp280Provider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult Bme280Bmp280Provider::begin_probe(const core::ProbeEndpoint endpoint,
                                                    const core::MonotonicTimeMs now_ms) noexcept {
  reset();
  if ((endpoint.address != 0x76U && endpoint.address != 0x77U) || endpoint.bus_id != 0U) {
    result_ = {.state = core::ProbeState::no_match, .status = core::OperationStatus::no_match};
    return result_;
  }
  endpoint_ = endpoint;
  result_ = {.state = core::ProbeState::pending,
             .status = core::OperationStatus::pending,
             .next_action_ms = now_ms};
  return result_;
}

core::ProbeResult Bme280Bmp280Provider::step_probe(core::II2cBus& bus,
                                                   const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  const std::array<std::uint8_t, 1> request{kChipIdRegister};
  std::array<std::uint8_t, 1> response{};
  const core::IoResult io_result = bus.write_read(endpoint_.address, request, response);
  if (io_result.status != core::IoStatus::ok) {
    result_.state = core::ProbeState::failed;
    result_.status = core::map_io_status(io_result.status);
    return result_;
  }
  variant_ = bme280_bmp280::variant_from_chip_id(response[0]);
  if (variant_ == bme280_bmp280::Variant::unknown) {
    result_.state = core::ProbeState::no_match;
    result_.status = core::OperationStatus::no_match;
    return result_;
  }
  result_.state = core::ProbeState::matched;
  result_.status = core::OperationStatus::ok;
  result_.identity = {
      .driver_type = "bme280_bmp280",
      .manufacturer = "Bosch Sensortec",
      .model = model_name(variant_),
      .manufacturer_serial = {},
      .bus_id = endpoint_.bus_id,
      .address = endpoint_.address,
      .instance_id = fallback_instance_id(endpoint_, response[0]),
  };
  return result_;
}

core::ISensorDriver* Bme280Bmp280Provider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched || variant_ == bme280_bmp280::Variant::unknown) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity, variant_);
  return &driver_;
}

void Bme280Bmp280Provider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  variant_ = bme280_bmp280::Variant::unknown;
  driver_.reset_instance();
}

core::ProviderRegistryStatus register_bme280_bmp280_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static Bme280Bmp280Provider provider;
  return registry.register_provider(provider);
}

}  // namespace enenra::sensors
