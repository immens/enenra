#include "bosch_driver.h"

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace aqi::sensors {
namespace {

constexpr std::uint8_t kChipIdRegister = 0xD0;
constexpr std::uint8_t kResetRegister = 0xE0;
constexpr std::uint8_t kResetCommand = 0xB6;
constexpr std::uint8_t kTemperaturePressureCalibrationRegister = 0x88;
constexpr std::uint8_t kHumidityCalibrationRegister = 0xE1;
constexpr std::uint8_t kControlHumidityRegister = 0xF2;
constexpr std::uint8_t kControlMeasurementRegister = 0xF4;
constexpr std::uint8_t kConfigurationRegister = 0xF5;
constexpr std::uint8_t kMeasurementRegister = 0xF7;
constexpr std::uint8_t kHumidityOversampling1 = 0x01;
constexpr std::uint8_t kFilterOff = 0x00;
constexpr std::uint8_t kForcedTemperaturePressureOversampling1 = 0x25;
constexpr core::MonotonicTimeMs kStartupDelayMs = 2;
constexpr core::MonotonicTimeMs kMeasurementDelayMs = 10;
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
    {core::CapabilityId::temperature, "bme280.temperature", core::ValueType::float32, -40.0F, 85.0F,
     kFreshnessMs, 50'000, "bosch_bme280_datasheet"},
    {core::CapabilityId::relative_humidity, "bme280.relative_humidity", core::ValueType::float32,
     0.0F, 100.0F, kFreshnessMs, 50'000, "bosch_bme280_datasheet"},
    {core::CapabilityId::atmospheric_pressure, "bme280.atmospheric_pressure",
     core::ValueType::float32, 300.0F, 1'100.0F, kFreshnessMs, 30'000, "bosch_bme280_datasheet"},
});
constexpr auto kBmpCapabilities = std::to_array<core::SourceCapabilityDescriptor>({
    {core::CapabilityId::temperature, "bmp280.temperature", core::ValueType::float32, -40.0F, 85.0F,
     kFreshnessMs, 20'000, "bosch_bmp280_datasheet"},
    {core::CapabilityId::atmospheric_pressure, "bmp280.atmospheric_pressure",
     core::ValueType::float32, 300.0F, 1'100.0F, kFreshnessMs, 40'000, "bosch_bmp280_datasheet"},
});

#if defined(ESP_PLATFORM)
static_assert(CONFIG_AQI_CAPACITY_BOSCH_ENV_PROVIDERS == 1);
static_assert(CONFIG_AQI_CAPACITY_BOSCH_ENV_INSTANCES == 1);
static_assert(CONFIG_AQI_CAPACITY_BOSCH_ENV_ENDPOINTS == kEndpoints.size());
static_assert(CONFIG_AQI_CAPACITY_BOSCH_ENV_SOURCES == kBmeCapabilities.size());
static_assert(kBmpCapabilities.size() <= CONFIG_AQI_CAPACITY_BOSCH_ENV_SOURCES);
static_assert(CONFIG_AQI_CAPACITY_BOSCH_ENV_INPUTS == 0);
#endif

[[nodiscard]] core::DiagnosticEvent event(const core::MonotonicTimeMs now_ms,
                                          const core::DiagnosticEventId id,
                                          const core::OperationStatus status,
                                          const std::uint32_t detail = 0) noexcept {
  return {now_ms, id, status, detail};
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

[[nodiscard]] constexpr std::string_view model_name(const bosch::Variant variant) noexcept {
  return variant == bosch::Variant::bme280 ? "bme280" : "bmp280";
}

[[nodiscard]] core::OperationStatus decode_status(const bosch::DecodeStatus status) noexcept {
  return status == bosch::DecodeStatus::ok ? core::OperationStatus::ok
                                           : core::OperationStatus::invalid_response;
}

}  // namespace

BoschEnvironmentalDriver::BoschEnvironmentalDriver() noexcept { reset_instance(); }

const core::DriverIdentity& BoschEnvironmentalDriver::identity() const noexcept {
  return identity_;
}

std::span<const core::SourceCapabilityDescriptor> BoschEnvironmentalDriver::capabilities()
    const noexcept {
  if (variant_ == bosch::Variant::bme280) {
    return kBmeCapabilities;
  }
  if (variant_ == bosch::Variant::bmp280) {
    return kBmpCapabilities;
  }
  return {};
}

const core::DriverTimingProfile& BoschEnvironmentalDriver::timing_profile() const noexcept {
  return kTimingProfile;
}

std::span<const core::DriverInputDescriptor> BoschEnvironmentalDriver::input_descriptors()
    const noexcept {
  return {};
}

core::DriverInputResult BoschEnvironmentalDriver::update_input(
    const core::DriverInputUpdate& update, const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(update);
  static_cast<void>(now_ms);
  return {.status = core::OperationStatus::unsupported, .state = core::DriverInputState::rejected};
}

std::span<const core::DriverInputDiagnostic> BoschEnvironmentalDriver::input_diagnostics()
    const noexcept {
  return {};
}

core::DriverState BoschEnvironmentalDriver::state() const noexcept { return lifecycle_.state(); }

core::DriverOperationResult BoschEnvironmentalDriver::start(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (bus_ == nullptr || lifecycle_.state() != core::DriverState::detected) {
    return {.status = core::OperationStatus::invalid_state, .next_action_ms = next_action_ms_};
  }
  lifecycle_.initializing();
  return start_initialization(now_ms, false);
}

core::DriverOperationResult BoschEnvironmentalDriver::service(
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
    const core::OperationStatus status = read_registers(kChipIdRegister, chip_id);
    if (status != core::OperationStatus::ok ||
        bosch::variant_from_chip_id(chip_id[0]) != variant_) {
      return fail_recovery(
          status == core::OperationStatus::ok ? core::OperationStatus::invalid_response : status,
          now_ms);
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

core::DriverDiagnosticSnapshot BoschEnvironmentalDriver::diagnostics() const noexcept {
  return lifecycle_.diagnostics();
}

std::span<const core::MaintenanceOperation> BoschEnvironmentalDriver::maintenance_operations()
    const noexcept {
  return {};
}

core::OperationStatus BoschEnvironmentalDriver::maintain(
    const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms) noexcept {
  static_cast<void>(operation);
  static_cast<void>(now_ms);
  return core::OperationStatus::unsupported;
}

core::DriverOperationResult BoschEnvironmentalDriver::shutdown(
    const core::MonotonicTimeMs now_ms) noexcept {
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  lifecycle_.unavailable();
  core::DriverOperationResult result{};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::shutdown, core::OperationStatus::ok)));
  return result;
}

void BoschEnvironmentalDriver::configure(core::II2cBus& bus, const core::DriverIdentity identity,
                                         const bosch::Variant variant) noexcept {
  reset_instance();
  bus_ = &bus;
  identity_ = identity;
  variant_ = variant;
  lifecycle_.detected();
}

void BoschEnvironmentalDriver::reset_instance() noexcept {
  bus_ = nullptr;
  identity_ = {};
  variant_ = bosch::Variant::unknown;
  calibration_ = {};
  phase_ = Phase::inactive;
  next_action_ms_ = 0;
  measurement_started_ms_ = 0;
  recovering_ = false;
  lifecycle_.configure(kTimingProfile);
}

core::DriverOperationResult BoschEnvironmentalDriver::start_initialization(
    const core::MonotonicTimeMs now_ms, const bool recovery) noexcept {
  const core::OperationStatus status = write_register(kResetRegister, kResetCommand);
  if (status != core::OperationStatus::ok) {
    return recovery ? fail_recovery(status, now_ms) : initialization_error(status, now_ms);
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

core::DriverOperationResult BoschEnvironmentalDriver::initialize_step(
    const core::MonotonicTimeMs now_ms) noexcept {
  core::OperationStatus status = core::OperationStatus::ok;
  if (phase_ == Phase::initialization_wait) {
    phase_ = Phase::calibration_temperature_pressure;
  }
  if (phase_ == Phase::calibration_temperature_pressure) {
    std::array<std::uint8_t, 26> bytes{};
    status = read_registers(kTemperaturePressureCalibrationRegister, bytes);
    if (status == core::OperationStatus::ok) {
      status = decode_status(bosch::parse_temperature_pressure_calibration(bytes, calibration_));
    }
    phase_ =
        variant_ == bosch::Variant::bme280 ? Phase::calibration_humidity : Phase::configure_filter;
  } else if (phase_ == Phase::calibration_humidity) {
    std::array<std::uint8_t, 7> bytes{};
    status = read_registers(kHumidityCalibrationRegister, bytes);
    if (status == core::OperationStatus::ok) {
      status = decode_status(bosch::parse_humidity_calibration(bytes, calibration_));
    }
    phase_ = Phase::configure_humidity;
  } else if (phase_ == Phase::configure_humidity) {
    status = write_register(kControlHumidityRegister, kHumidityOversampling1);
    phase_ = Phase::configure_filter;
  } else if (phase_ == Phase::configure_filter) {
    status = write_register(kConfigurationRegister, kFilterOff);
    phase_ = Phase::trigger_measurement;
  }
  if (status != core::OperationStatus::ok) {
    return recovering_ ? fail_recovery(status, now_ms) : initialization_error(status, now_ms);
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

core::DriverOperationResult BoschEnvironmentalDriver::acquire_step(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::trigger_measurement) {
    const core::OperationStatus status =
        write_register(kControlMeasurementRegister, kForcedTemperaturePressureOversampling1);
    if (status != core::OperationStatus::ok) {
      return handle_error(status, now_ms);
    }
    measurement_started_ms_ = now_ms;
    phase_ = Phase::read_measurement;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, kMeasurementDelayMs);
    return {.status = core::OperationStatus::pending, .next_action_ms = next_action_ms_};
  }

  std::array<std::uint8_t, 8> bytes{};
  const std::size_t size = variant_ == bosch::Variant::bme280 ? 8U : 6U;
  core::OperationStatus status = read_registers(kMeasurementRegister, {bytes.data(), size});
  bosch::RawMeasurement raw{};
  bosch::Measurement measurement{};
  if (status == core::OperationStatus::ok) {
    status = decode_status(bosch::parse_measurement({bytes.data(), size}, variant_, raw));
  }
  if (status == core::OperationStatus::ok) {
    status = decode_status(bosch::compensate(raw, calibration_, variant_, measurement));
  }
  const float temperature = static_cast<float>(measurement.temperature_centi_celsius) / 100.0F;
  const float pressure = static_cast<float>(measurement.pressure_pa_x100) / 10'000.0F;
  const float humidity = static_cast<float>(measurement.humidity_percent_x1024) / 1'024.0F;
  if (status != core::OperationStatus::ok || !std::isfinite(temperature) ||
      !std::isfinite(pressure) || temperature < -40.0F || temperature > 85.0F ||
      pressure < 300.0F || pressure > 1'100.0F ||
      (measurement.has_humidity &&
       (!std::isfinite(humidity) || humidity < 0.0F || humidity > 100.0F))) {
    return handle_error(
        status == core::OperationStatus::ok ? core::OperationStatus::invalid_response : status,
        now_ms);
  }

  lifecycle_.measurement_accepted(now_ms);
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

core::DriverOperationResult BoschEnvironmentalDriver::handle_error(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective directive = lifecycle_.acquisition_failed(status);
  core::DriverOperationResult result{.status = status};
  static_cast<void>(
      result.events.push_back(event(now_ms, core::DiagnosticEventId::acquisition_error, status,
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
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_started, status, directive.recovery_cycle)));
  return result;
}

core::DriverOperationResult BoschEnvironmentalDriver::initialization_error(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const core::RecoveryDirective directive = lifecycle_.begin_recovery(status);
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  core::DriverOperationResult result{.status = status, .next_action_ms = next_action_ms_};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_started, status, directive.recovery_cycle)));
  return result;
}

core::DriverOperationResult BoschEnvironmentalDriver::fail_recovery(
    const core::OperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const bool reprobe = phase_ == Phase::reprobe;
  const core::RecoveryDirective directive = lifecycle_.recovery_failed(status, reprobe);
  core::DriverOperationResult result{.status = status};
  static_cast<void>(result.events.push_back(
      event(now_ms, core::DiagnosticEventId::recovery_failed, status, directive.recovery_cycle)));
  if (directive.action == core::RecoveryAction::wait_for_reprobe) {
    phase_ = Phase::failed_wait;
    next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
    result.next_action_ms = next_action_ms_;
    static_cast<void>(
        result.events.push_back(event(now_ms, core::DiagnosticEventId::driver_failed, status)));
    return result;
  }
  phase_ = Phase::recovery_wait;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, directive.delay_ms);
  result.next_action_ms = next_action_ms_;
  return result;
}

core::OperationStatus BoschEnvironmentalDriver::write_register(const std::uint8_t reg,
                                                               const std::uint8_t value) noexcept {
  const std::array<std::uint8_t, 2> bytes{reg, value};
  return core::map_io_status(bus_->write(identity_.address, bytes));
}

core::OperationStatus BoschEnvironmentalDriver::read_registers(
    const std::uint8_t reg, const std::span<std::uint8_t> bytes) noexcept {
  const std::array<std::uint8_t, 1> request{reg};
  return core::map_io_status(bus_->write_read(identity_.address, request, bytes));
}

std::span<const core::ProbeEndpoint> BoschEnvironmentalProvider::endpoints() const noexcept {
  return kEndpoints;
}

core::ProbeResult BoschEnvironmentalProvider::begin_probe(
    const core::ProbeEndpoint endpoint, const core::MonotonicTimeMs now_ms) noexcept {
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

core::ProbeResult BoschEnvironmentalProvider::step_probe(
    core::II2cBus& bus, const core::MonotonicTimeMs now_ms) noexcept {
  if (result_.state != core::ProbeState::pending || now_ms < result_.next_action_ms) {
    return result_;
  }
  const std::array<std::uint8_t, 1> request{kChipIdRegister};
  std::array<std::uint8_t, 1> response{};
  const core::IoStatus io_status = bus.write_read(endpoint_.address, request, response);
  if (io_status != core::IoStatus::ok) {
    result_.state = core::ProbeState::failed;
    result_.status = core::map_io_status(io_status);
    return result_;
  }
  variant_ = bosch::variant_from_chip_id(response[0]);
  if (variant_ == bosch::Variant::unknown) {
    result_.state = core::ProbeState::no_match;
    result_.status = core::OperationStatus::no_match;
    return result_;
  }
  result_.state = core::ProbeState::matched;
  result_.status = core::OperationStatus::ok;
  result_.identity = {
      .driver_type = "bosch_env",
      .manufacturer = "Bosch Sensortec",
      .model = model_name(variant_),
      .manufacturer_serial = {},
      .bus_id = endpoint_.bus_id,
      .address = endpoint_.address,
      .instance_id = fallback_instance_id(endpoint_, response[0]),
  };
  return result_;
}

core::ISensorDriver* BoschEnvironmentalProvider::create(core::II2cBus& bus) noexcept {
  if (result_.state != core::ProbeState::matched || variant_ == bosch::Variant::unknown) {
    return nullptr;
  }
  driver_.configure(bus, result_.identity, variant_);
  return &driver_;
}

void BoschEnvironmentalProvider::reset() noexcept {
  endpoint_ = {};
  result_ = {};
  variant_ = bosch::Variant::unknown;
  driver_.reset_instance();
}

core::ProviderRegistryStatus register_bosch_environmental_provider(
    core::SensorProviderRegistry& registry) noexcept {
  static BoschEnvironmentalProvider provider;
  return registry.register_provider(provider);
}

}  // namespace aqi::sensors
