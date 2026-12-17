#include "scd4x_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/sensor_driver.h"
#include "enenra/sensors/sensirion_i2c.h"
#include "scd4x_protocol.h"

namespace {

constexpr std::uint16_t kWake = 0x36F6;
constexpr std::uint16_t kStop = 0x3F86;
constexpr std::uint16_t kReinit = 0x3646;
constexpr std::uint16_t kVariant = 0x202F;
constexpr std::uint16_t kSerial = 0x3682;
constexpr std::uint16_t kAsc = 0x2313;
constexpr std::uint16_t kStart = 0x21B1;
constexpr std::uint16_t kReady = 0xE4B8;
constexpr std::uint16_t kMeasurement = 0xEC05;
constexpr std::uint64_t kSerialNumber = 0x1234ABCDEF01ULL;

class ScriptedI2cBus final : public enenra::core::II2cBus {
 public:
  enenra::core::MonotonicTimeMs transfer_ms{};
  enenra::core::MonotonicTimeMs completed_ms(
      enenra::core::MonotonicTimeMs dispatch_ms) const noexcept override {
    return enenra::core::monotonic_deadline_after(dispatch_ms, transfer_ms);
  }

  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    enenra::core::IoStatus status{enenra::core::IoStatus::ok};
    std::uint32_t detail{};
    std::uint16_t command{};
    std::array<std::uint8_t, 5> request{};
    std::size_t request_size{};
    std::array<std::uint8_t, 9> response{};
    std::size_t response_size{};
  };

  [[nodiscard]] bool expect_write(const std::uint16_t command,
                                  const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                  const std::uint32_t detail = 0) {
    Step step{.kind = Kind::write, .status = status, .detail = detail, .command = command};
    step.request[0] = static_cast<std::uint8_t>(command >> 8U);
    step.request[1] = static_cast<std::uint8_t>(command & 0xFFU);
    step.request_size = 2;
    return steps_.push_back(step);
  }

  [[nodiscard]] bool expect_raw_write(
      const std::span<const std::uint8_t> request,
      const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
      const std::uint32_t detail = 0) {
    if (request.size() > 5) {
      return false;
    }
    Step step{.kind = Kind::write, .status = status, .detail = detail};
    step.request_size = request.size();
    for (std::size_t index = 0; index < request.size(); ++index) {
      step.request[index] = request[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] bool expect_read(const std::span<const std::uint16_t> words,
                                 const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                 const bool corrupt_crc = false, const std::uint32_t detail = 0) {
    Step step{.kind = Kind::read, .status = status, .detail = detail};
    step.response_size = words.size() * 3U;
    if (step.response_size > step.response.size()) {
      return false;
    }
    for (std::size_t index = 0; index < words.size(); ++index) {
      const std::size_t offset = index * 3U;
      step.response[offset] = static_cast<std::uint8_t>(words[index] >> 8U);
      step.response[offset + 1] = static_cast<std::uint8_t>(words[index] & 0xFFU);
      const std::array<std::uint8_t, 2> bytes{step.response[offset], step.response[offset + 1]};
      step.response[offset + 2] = enenra::sensors::sensirion::crc8(bytes);
    }
    if (corrupt_crc && step.response_size > 0) {
      step.response[2] ^= 0xFFU;
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] enenra::core::IoResult write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (address != 0x62 || next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write || bytes.size() != step.request_size) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      if (bytes[index] != step.request[index]) {
        matched_ = false;
        return enenra::core::IoStatus::bus_error;
      }
    }
    return {step.status, step.detail, enenra::core::IoOperation::write};
  }

  [[nodiscard]] enenra::core::IoResult read(const std::uint8_t address,
                                            const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x62 || next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::read || bytes.size() != step.response_size) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    if (step.status == enenra::core::IoStatus::ok) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = step.response[index];
      }
    }
    return {step.status, step.detail, enenra::core::IoOperation::read};
  }

  [[nodiscard]] enenra::core::IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                                                  std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return enenra::core::IoStatus::bus_error;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  enenra::core::BoundedVector<Step, 96> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] bool append_identity(ScriptedI2cBus& bus, const std::uint16_t variant = 0x1000) {
  const std::array<std::uint16_t, 1> variant_words{variant};
  const std::array<std::uint16_t, 3> serial_words{
      static_cast<std::uint16_t>(kSerialNumber >> 32U),
      static_cast<std::uint16_t>(kSerialNumber >> 16U),
      static_cast<std::uint16_t>(kSerialNumber),
  };
  const std::array<std::uint16_t, 1> asc_words{1};
  return bus.expect_write(kWake) && bus.expect_write(kStop) && bus.expect_write(kReinit) &&
         bus.expect_write(kVariant) && bus.expect_read(variant_words) &&
         bus.expect_write(kSerial) && bus.expect_read(serial_words) && bus.expect_write(kAsc) &&
         bus.expect_read(asc_words);
}

[[nodiscard]] enenra::core::ProbeResult run_probe(enenra::sensors::Scd4xProvider& provider,
                                                  ScriptedI2cBus& bus) {
  enenra::core::ProbeResult result = provider.begin_probe({0, 0x62}, 0);
  for (std::size_t step = 0; step < 24 && result.state == enenra::core::ProbeState::pending;
       ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] enenra::core::ISensorDriver* identified_driver(
    enenra::sensors::Scd4xProvider& provider, ScriptedI2cBus& bus) {
  if (!append_identity(bus)) {
    return nullptr;
  }
  const auto result = run_probe(provider, bus);
  return result.state == enenra::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

[[nodiscard]] bool append_measurement(ScriptedI2cBus& bus, const std::uint16_t co2 = 800,
                                      const std::uint16_t raw_temperature = 26'214,
                                      const std::uint16_t raw_humidity = 32'768,
                                      const bool corrupt_crc = false) {
  const std::array<std::uint16_t, 1> ready_words{1};
  const std::array<std::uint16_t, 3> measurement_words{co2, raw_temperature, raw_humidity};
  return bus.expect_write(kReady) && bus.expect_read(ready_words) &&
         bus.expect_write(kMeasurement) &&
         bus.expect_read(measurement_words, enenra::core::IoStatus::ok, corrupt_crc);
}

[[nodiscard]] enenra::core::DriverOperationResult collect_measurement(
    enenra::core::ISensorDriver& driver, enenra::core::MonotonicTimeMs now_ms) {
  auto result = driver.service(now_ms);
  for (std::size_t step = 0; step < 4 && result.metrics.empty(); ++step) {
    if (result.status != enenra::core::OperationStatus::pending &&
        result.status != enenra::core::OperationStatus::not_ready) {
      break;
    }
    result = driver.service(result.next_action_ms);
  }
  return result;
}

[[nodiscard]] enenra::core::DriverOperationResult poll_not_ready(
    enenra::core::ISensorDriver& driver, ScriptedI2cBus& bus,
    const enenra::core::MonotonicTimeMs now_ms) {
  const std::array<std::uint16_t, 1> not_ready_words{0};
  static_cast<void>(bus.expect_write(kReady));
  static_cast<void>(bus.expect_read(not_ready_words));
  const enenra::core::DriverOperationResult pending = driver.service(now_ms);
  return driver.service(pending.next_action_ms);
}

TEST_CASE("Scd4x probe waits after command completion") {
  ScriptedI2cBus bus;
  bus.transfer_ms = 3U;
  CHECK(append_identity(bus));
  enenra::sensors::Scd4xProvider provider;
  auto result = provider.begin_probe({0, 0x62}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  CHECK_EQ(result.next_action_ms, 33U);
  CHECK_EQ(provider.step_probe(bus, 32U).next_action_ms, 33U);
  CHECK_EQ(provider.step_probe(bus, 33U).next_action_ms, 536U);
}

TEST_CASE("SCD4x provider exposes SCD41 identity, capabilities, and timing") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  CHECK_EQ(provider.endpoints().size(), 1);
  CHECK_EQ(provider.create(bus), nullptr);
  CHECK(append_identity(bus));
  if (!bus.matched()) {
    return;
  }
  const auto result = run_probe(provider, bus);
  enenra::core::ISensorDriver* const driver = provider.create(bus);
  CHECK_EQ(result.state, enenra::core::ProbeState::matched);
  CHECK_NE(driver, nullptr);
  CHECK_EQ(result.identity.manufacturer_serial,
           enenra::core::ManufacturerSerial::from_numeric(kSerialNumber));
  CHECK(result.automatic_calibration.available);
  CHECK(result.automatic_calibration.enabled);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->capabilities().size(), 3);
  CHECK_EQ(driver->identity().driver_type, std::string_view{"scd4x"});
  CHECK_EQ(driver->identity().model, "SCD41");
  CHECK_EQ(driver->identity().instance_id, kSerialNumber);
  CHECK_EQ(driver->state(), enenra::core::DriverState::detected);
  CHECK_EQ(driver->input_descriptors().size(), 1);
  CHECK_EQ(driver->input_diagnostics().size(), 1);
  const enenra::core::DriverInputUpdate unsupported_input{};
  const enenra::core::DriverInputResult unsupported_result =
      driver->update_input(unsupported_input, 0);
  CHECK_EQ(unsupported_result.status, enenra::core::OperationStatus::unsupported);
  CHECK_EQ(unsupported_result.state, enenra::core::DriverInputState::rejected);
  CHECK_EQ(driver->maintenance_operations().size(), 3);
  CHECK_EQ(driver->diagnostics().automatic_calibration.minimum_reference_ppm, 1);
  CHECK_EQ(driver->diagnostics().automatic_calibration.maximum_reference_ppm, 40'000);
  CHECK_EQ(driver->maintain(enenra::core::MaintenanceOperation::forced_recalibration, 0),
           enenra::core::OperationStatus::not_ready);

  const auto capabilities = driver->capabilities();
  if (capabilities.size() != 3) {
    return;
  }
  CHECK_EQ(capabilities[0].capability, enenra::core::CapabilityId::carbon_dioxide);
  CHECK_EQ(capabilities[0].source_id, "scd41.carbon_dioxide");
  CHECK_EQ(capabilities[1].capability, enenra::core::CapabilityId::temperature);
  CHECK_EQ(capabilities[1].source_id, "scd41.temperature");
  CHECK_EQ(capabilities[2].capability, enenra::core::CapabilityId::relative_humidity);
  CHECK_EQ(capabilities[2].source_id, "scd41.relative_humidity");
  for (const auto& capability : capabilities) {
    const auto& catalog = enenra::core::capability_descriptor(capability.capability);
    CHECK_EQ(capability.value_type, catalog.value_type);
    CHECK_EQ(capability.freshness_ms, 15'000);
  }
  const auto& timing = driver->timing_profile();
  CHECK_EQ(timing.readiness_poll_ms, 1'000);
  CHECK_EQ(timing.expected_update_ms, 5'000);
  CHECK_EQ(timing.warmup_ms, 120'000);
  CHECK_EQ(timing.recovery_delay_count, 3);
  CHECK_EQ(timing.recovery_delays_ms[0], 1'000);
  CHECK_EQ(timing.recovery_delays_ms[1], 5'000);
  CHECK_EQ(timing.recovery_delays_ms[2], 30'000);
  CHECK_EQ(timing.consecutive_errors_before_recovery, 3);
  CHECK_EQ(timing.failed_reprobe_ms, 300'000);

  enenra::sensors::Scd4xProvider mismatch_provider;
  ScriptedI2cBus mismatch_bus;
  CHECK(append_identity(mismatch_bus, 0x3000));
  if (!mismatch_bus.matched()) {
    return;
  }
  const auto mismatch = run_probe(mismatch_provider, mismatch_bus);
  CHECK_EQ(mismatch.state, enenra::core::ProbeState::no_match);
  CHECK_EQ(mismatch_provider.create(mismatch_bus), nullptr);
}

TEST_CASE("MAINT-012 SCD4x unchanged ASC uses idle read then restores fresh acquisition") {
  using namespace enenra::core;
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  auto* driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK(append_measurement(bus));
  auto result = collect_measurement(*driver, 1'000);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK_EQ(driver->maintain(MaintenanceOperation::set_automatic_self_calibration, 1'100, {1, true}),
           OperationStatus::pending);
  CHECK(bus.expect_write(kStop));
  CHECK(bus.expect_write(0x2313));
  CHECK(bus.expect_read(std::array<std::uint16_t, 1>{1}));
  CHECK(bus.expect_write(kStart));
  for (unsigned step = 0; step < 5; ++step) {
    result = driver->service(result.next_action_ms);
  }
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::running);
  CHECK_FALSE(driver->diagnostics().maintenance.available);
  CHECK(append_measurement(bus));
  result = collect_measurement(*driver, result.next_action_ms);
  CHECK_EQ(result.metrics.size(), 3);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::succeeded);
  CHECK(driver->diagnostics().automatic_calibration.enabled);
  CHECK(bus.matched());
  CHECK(bus.consumed());
}

TEST_CASE("SCD4x provider runs every official family variant through the common periodic path") {
  struct VariantCase {
    std::uint16_t raw_variant;
    std::string_view model;
    std::string_view producer;
    std::string_view source_id;
  };
  constexpr auto cases = std::to_array<VariantCase>({
      {0x0440, "SCD40", "scd40", "scd40.carbon_dioxide"},
      {0x1440, "SCD41", "scd41", "scd41.carbon_dioxide"},
      {0x2440, "SCD42", "scd42", "scd42.carbon_dioxide"},
      {0x5441, "SCD43", "scd43", "scd43.carbon_dioxide"},
  });

  for (const auto& expected : cases) {
    enenra::sensors::Scd4xProvider provider;
    ScriptedI2cBus bus;
    CHECK(append_identity(bus, expected.raw_variant));
    if (!bus.matched()) {
      continue;
    }
    const auto probe = run_probe(provider, bus);
    enenra::core::ISensorDriver* const driver = provider.create(bus);
    CHECK_EQ(probe.state, enenra::core::ProbeState::matched);
    CHECK_NE(driver, nullptr);
    if (probe.state != enenra::core::ProbeState::matched || driver == nullptr) {
      continue;
    }
    CHECK_EQ(driver->identity().driver_type, std::string_view{"scd4x"});
    CHECK_EQ(driver->identity().model, expected.model);
    CHECK_EQ(driver->capabilities().size(), 3);
    if (driver->capabilities().size() != 3) {
      continue;
    }
    CHECK_EQ(driver->capabilities()[0].source_id, expected.source_id);

    CHECK(bus.expect_write(kStart));
    CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);
    CHECK(append_measurement(bus));
    const auto measurement = collect_measurement(*driver, 1'000);
    CHECK_EQ(measurement.metrics.size(), 3);
    if (measurement.metrics.size() != 3) {
      continue;
    }
    CHECK_EQ(measurement.metrics[0].provenance.producer_id, expected.producer);
    CHECK(bus.consumed());
    CHECK(bus.matched());
  }
}

TEST_CASE("SCD4x applies optional canonical pressure without coupling it to acquisition health") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);

  std::array<std::uint8_t, 5> command{0xE0, 0x00, 0x03, 0xF5, 0};
  command[4] = enenra::sensors::sensirion::crc8({command.data() + 2, 2});
  CHECK(bus.expect_raw_write(command));
  const enenra::core::DriverInputUpdate pressure{
      .capability = enenra::core::CapabilityId::atmospheric_pressure,
      .state = enenra::core::DriverInputState::pending,
      .metric =
          {
              .capability = enenra::core::CapabilityId::atmospheric_pressure,
              .value = enenra::core::MetricValue::from_float(1'013.4F),
              .timestamp_ms = 10,
              .quality = enenra::core::MetricQuality::valid,
              .reason = enenra::core::QualityReason::none,
              .kind = enenra::core::MetricKind::canonical,
              .provenance = {"bmp280", 0xB07658, 8},
              .has_value = true,
          },
  };
  const auto applied = driver->update_input(pressure, 10);
  CHECK_EQ(applied.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(applied.state, enenra::core::DriverInputState::active);
  CHECK_EQ(applied.application, enenra::core::DriverInputApplication::applied);
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);

  const auto diagnostics = driver->input_diagnostics();
  CHECK_EQ(diagnostics.size(), 1);
  if (diagnostics.empty()) {
    return;
  }
  CHECK_EQ(diagnostics[0].state, enenra::core::DriverInputState::active);
  CHECK_EQ(diagnostics[0].last_applied_ms, 10);
  CHECK_EQ(diagnostics[0].last_applied_provenance.source_instance_id, 0xB07658);
  CHECK(diagnostics[0].has_last_applied);
  CHECK_EQ(diagnostics[0].last_application, enenra::core::DriverInputApplication::applied);

  const enenra::core::DriverInputUpdate missing{
      .capability = enenra::core::CapabilityId::atmospheric_pressure,
      .state = enenra::core::DriverInputState::missing,
  };
  const auto unavailable = driver->update_input(missing, 20);
  CHECK_EQ(unavailable.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(unavailable.state, enenra::core::DriverInputState::missing);
  CHECK(driver->input_diagnostics()[0].has_last_applied);

  enenra::core::DriverInputUpdate retry = pressure;
  retry.metric.timestamp_ms = 60'010;
  const auto unchanged = driver->update_input(retry, 60'010);
  CHECK_EQ(unchanged.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(unchanged.state, enenra::core::DriverInputState::active);
  CHECK_EQ(unchanged.application, enenra::core::DriverInputApplication::unchanged);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_ms, 10);

  retry.metric.value = enenra::core::MetricValue::from_float(1'300.0F);
  CHECK_EQ(driver->update_input(retry, 60'010).status,
           enenra::core::OperationStatus::invalid_argument);

  constexpr std::uint32_t kInputTimeoutDetail = 0xA401U;
  std::array<std::uint8_t, 5> changed_command{0xE0, 0x00, 0x03, 0xF6, 0};
  changed_command[4] = enenra::sensors::sensirion::crc8({changed_command.data() + 2, 2});
  CHECK(
      bus.expect_raw_write(changed_command, enenra::core::IoStatus::timeout, kInputTimeoutDetail));
  retry.metric.value = enenra::core::MetricValue::from_float(1'014.0F);
  const auto failed = driver->update_input(retry, 60'011);
  CHECK_EQ(failed.status, enenra::core::OperationStatus::timeout);
  CHECK_EQ(failed.state, enenra::core::DriverInputState::apply_failed);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.context,
           enenra::core::OperationContext::runtime_input);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.detail, kInputTimeoutDetail);
  CHECK_EQ(driver->input_diagnostics()[0].last_application,
           enenra::core::DriverInputApplication::none);
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x honors the pressure command completion time before polling") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);

  std::array<std::uint8_t, 5> command{0xE0, 0x00, 0x03, 0xE8, 0};
  command[4] = enenra::sensors::sensirion::crc8({command.data() + 2, 2});
  CHECK(bus.expect_raw_write(command));
  const enenra::core::DriverInputUpdate pressure{
      .capability = enenra::core::CapabilityId::atmospheric_pressure,
      .state = enenra::core::DriverInputState::pending,
      .metric =
          {
              .capability = enenra::core::CapabilityId::atmospheric_pressure,
              .value = enenra::core::MetricValue::from_float(1'000.0F),
              .timestamp_ms = 1'000,
              .quality = enenra::core::MetricQuality::valid,
              .kind = enenra::core::MetricKind::canonical,
              .provenance = {"bme280", 0xB07660, 8},
              .has_value = true,
          },
  };
  const auto applied = driver->update_input(pressure, 1'000);
  CHECK_EQ(applied.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(applied.next_action_ms, 1'001);

  const auto too_early = driver->service(1'000);
  CHECK_EQ(too_early.status, enenra::core::OperationStatus::pending);
  CHECK_EQ(too_early.next_action_ms, 1'001);

  CHECK(bus.expect_write(kReady));
  const auto poll = driver->service(1'001);
  CHECK_EQ(poll.status, enenra::core::OperationStatus::pending);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x defers pressure while a measurement command is in flight") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);
  CHECK(bus.expect_write(kReady));
  auto service = driver->service(1'000);
  CHECK_EQ(service.status, enenra::core::OperationStatus::pending);

  const enenra::core::DriverInputUpdate pressure{
      .capability = enenra::core::CapabilityId::atmospheric_pressure,
      .state = enenra::core::DriverInputState::pending,
      .metric =
          {
              .capability = enenra::core::CapabilityId::atmospheric_pressure,
              .value = enenra::core::MetricValue::from_float(1'000.0F),
              .timestamp_ms = 1'000,
              .quality = enenra::core::MetricQuality::valid,
              .kind = enenra::core::MetricKind::canonical,
              .provenance = {"bme280", 0xB07660, 8},
              .has_value = true,
          },
  };
  const auto deferred = driver->update_input(pressure, 1'000);
  CHECK_EQ(deferred.status, enenra::core::OperationStatus::pending);
  CHECK_EQ(deferred.state, enenra::core::DriverInputState::pending);
  CHECK_EQ(deferred.next_action_ms, service.next_action_ms);

  const std::array<std::uint16_t, 1> not_ready{0};
  CHECK(bus.expect_read(not_ready));
  service = driver->service(service.next_action_ms);
  CHECK_EQ(service.status, enenra::core::OperationStatus::not_ready);

  std::array<std::uint8_t, 5> command{0xE0, 0x00, 0x03, 0xE8, 0};
  command[4] = enenra::sensors::sensirion::crc8({command.data() + 2, 2});
  CHECK(bus.expect_raw_write(command));
  const auto applied = driver->update_input(pressure, 1'001);
  CHECK_EQ(applied.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(applied.state, enenra::core::DriverInputState::active);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x provider has a static registry entry") {
  enenra::core::SensorProviderRegistry registry;
  ScriptedI2cBus bus;
  CHECK_EQ(enenra::sensors::register_scd4x_provider(registry),
           enenra::core::ProviderRegistryStatus::ok);
  CHECK_EQ(registry.providers().size(), 1);
  CHECK(append_identity(bus));
  if (registry.providers().size() != 1 || !bus.matched()) {
    return;
  }

  auto result = registry.begin_probe({0, 0x62}, 0);
  for (std::size_t step = 0; step < 24 && result.probe.state == enenra::core::ProbeState::pending;
       ++step) {
    result = registry.step_probe(bus, result.probe.next_action_ms);
  }
  enenra::core::ISensorDriver* const driver = registry.create(bus);
  CHECK_EQ(result.probe.state, enenra::core::ProbeState::matched);
  CHECK_EQ(result.matched_provider, registry.providers()[0]);
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver != nullptr) {
    CHECK_EQ(driver->identity().manufacturer_serial,
             enenra::core::ManufacturerSerial::from_numeric(kSerialNumber));
  }
}

TEST_CASE("SCD4x provider maps transport and probe failures") {
  CHECK_EQ(enenra::core::map_io_status(enenra::core::IoStatus::nack),
           enenra::core::OperationStatus::nack);
  CHECK_EQ(enenra::core::map_io_status(enenra::core::IoStatus::timeout),
           enenra::core::OperationStatus::timeout);
  CHECK_EQ(enenra::core::map_io_status(enenra::core::IoStatus::bus_error),
           enenra::core::OperationStatus::bus_error);

  enenra::sensors::Scd4xProvider wrong_endpoint_provider;
  const auto wrong_endpoint = wrong_endpoint_provider.begin_probe({0, 0x61}, 0);
  CHECK_EQ(wrong_endpoint.state, enenra::core::ProbeState::no_match);

  enenra::sensors::Scd4xProvider timeout_provider;
  ScriptedI2cBus timeout_bus;
  CHECK(timeout_bus.expect_write(kWake));
  CHECK(timeout_bus.expect_write(kStop));
  CHECK(timeout_bus.expect_write(kReinit, enenra::core::IoStatus::timeout));
  const auto timeout = run_probe(timeout_provider, timeout_bus);
  CHECK_EQ(timeout.state, enenra::core::ProbeState::failed);
  CHECK_EQ(timeout.status, enenra::core::OperationStatus::timeout);
  CHECK(timeout_bus.consumed());
  CHECK(timeout_bus.matched());
}

TEST_CASE("SCD4x measurement quality transitions after warmup and shutdown") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(1'000).status, enenra::core::OperationStatus::ok);
  CHECK(append_measurement(bus));

  auto result = collect_measurement(*driver, 2'000);
  CHECK_EQ(result.metrics.size(), 3);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  for (const auto& metric : result.metrics) {
    CHECK_EQ(metric.quality, enenra::core::MetricQuality::degraded);
    CHECK_EQ(metric.reason, enenra::core::QualityReason::warming_up);
    CHECK(metric.has_value);
  }

  CHECK(append_measurement(bus, 900));
  result = collect_measurement(*driver, result.next_action_ms + 120'000);
  CHECK_EQ(result.metrics.size(), 3);
  for (const auto& metric : result.metrics) {
    CHECK_EQ(metric.quality, enenra::core::MetricQuality::valid);
  }

  CHECK(bus.expect_write(kStop));
  const auto shutdown = driver->shutdown(result.next_action_ms);
  CHECK_EQ(shutdown.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(driver->state(), enenra::core::DriverState::unavailable);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

[[nodiscard]] bool append_failed_recovery_cycle(ScriptedI2cBus& bus) {
  return bus.expect_write(kWake) && bus.expect_write(kStop) &&
         bus.expect_write(kReinit, enenra::core::IoStatus::timeout);
}

TEST_CASE("SCD4x successful recovery restarts warmup") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);

  enenra::core::DriverOperationResult result{};
  constexpr std::uint32_t kNativeTimeoutDetail = 0xA503U;
  for (std::size_t error = 0; error < 3; ++error) {
    CAPTURE(error);
    CHECK(bus.expect_write(kReady, enenra::core::IoStatus::timeout,
                           error == 0 ? kNativeTimeoutDetail : 0U));
    result = driver->service(error == 0 ? 1'000 : result.next_action_ms);
    if (error == 0) {
      CHECK_EQ(result.events[0].error.detail, kNativeTimeoutDetail);
      CHECK_EQ(driver->diagnostics().last_error.detail, kNativeTimeoutDetail);
    }
  }
  CHECK(bus.expect_write(kWake));
  CHECK(bus.expect_write(kStop));
  CHECK(bus.expect_write(kReinit));
  CHECK(bus.expect_write(0x2313));
  CHECK(bus.expect_read(std::array<std::uint16_t, 1>{1}));
  CHECK(bus.expect_write(kStart));
  for (std::size_t step = 0; step < 5; ++step) {
    result = driver->service(result.next_action_ms);
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK(append_measurement(bus, 850));
  result = collect_measurement(*driver, result.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() == 3) {
    CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::degraded);
  }
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x errors trigger bounded recovery and failed reprobe rate") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);

  enenra::core::DriverOperationResult result{};
  for (std::size_t error = 0; error < 3; ++error) {
    CAPTURE(error);
    CHECK(bus.expect_write(kReady, enenra::core::IoStatus::timeout));
    result = driver->service(error == 0 ? 1'000 : result.next_action_ms);
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 3);
  CHECK_EQ(result.next_action_ms, 4'000);

  constexpr std::array<std::uint64_t, 3> expected_next{9'530, 40'060, 340'590};
  for (std::size_t cycle = 0; cycle < 3; ++cycle) {
    CAPTURE(cycle);
    CHECK(append_failed_recovery_cycle(bus));
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    CHECK_EQ(result.next_action_ms, expected_next[cycle]);
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::failed);
  CHECK_EQ(driver->service(result.next_action_ms - 1).status,
           enenra::core::OperationStatus::pending);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x malformed measurement is not emitted") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);
  CHECK(append_measurement(bus, 800, 26'214, 32'768, true));
  const auto result = collect_measurement(*driver, 1'000);
  CHECK(result.metrics.empty());
  CHECK_EQ(result.status, enenra::core::OperationStatus::checksum_mismatch);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 1);
}

TEST_CASE("SCD4x handles NACK, not-ready, and range rejection") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);
  CHECK(bus.expect_write(kReady, enenra::core::IoStatus::nack));
  auto result = driver->service(1'000);
  CHECK_EQ(result.status, enenra::core::OperationStatus::nack);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().last_error.status, enenra::core::OperationStatus::nack);
  CHECK_EQ(driver->diagnostics().last_error.context, enenra::core::OperationContext::measurement);

  const std::array<std::uint16_t, 1> not_ready_words{0};
  CHECK(bus.expect_write(kReady));
  CHECK(bus.expect_read(not_ready_words));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
  CHECK(result.metrics.empty());

  CHECK(append_measurement(bus, 40'001));
  result = collect_measurement(*driver, result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::invalid_measurement);
  CHECK(result.metrics.empty());
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD4x bounds a persistent not-ready response and enters recovery") {
  enenra::sensors::Scd4xProvider provider;
  ScriptedI2cBus bus;
  enenra::core::ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kStart));
  CHECK_EQ(driver->start(0).status, enenra::core::OperationStatus::ok);
  CHECK(append_measurement(bus));
  CHECK_EQ(collect_measurement(*driver, 1'000).status, enenra::core::OperationStatus::ok);

  enenra::core::DriverOperationResult result = poll_not_ready(*driver, bus, 16'001);
  CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);

  result = poll_not_ready(*driver, bus, result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::timeout);
  CHECK_EQ(result.events[0].error.context, enenra::core::OperationContext::measurement);
  CHECK_EQ(driver->diagnostics().last_error.context, enenra::core::OperationContext::readiness);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 1);
  result = poll_not_ready(*driver, bus, result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::timeout);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 2);
  result = poll_not_ready(*driver, bus, result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::timeout);
  CHECK_EQ(result.events.size(), 2U);
  CHECK_EQ(result.events[1].id, enenra::core::DiagnosticEventId::recovery_started);
  CHECK_EQ(result.events[1].error.context, enenra::core::OperationContext::recovery);
  CHECK_EQ(driver->diagnostics().last_error.context, enenra::core::OperationContext::readiness);
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

}  // namespace
