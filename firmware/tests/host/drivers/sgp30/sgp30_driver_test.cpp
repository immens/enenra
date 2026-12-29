#include "sgp30_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/driver_input.h"
#include "enenra/core/evaluator.h"
#include "enenra/evaluation/absolute_humidity.h"
#include "enenra/sensors/sensirion_i2c.h"

namespace {

using namespace enenra::core;

constexpr std::uint16_t kSerialCommand = 0x3682;
constexpr std::uint16_t kFeatureCommand = 0x202F;
constexpr std::uint16_t kIaqInitCommand = 0x2003;
constexpr std::uint16_t kMeasureCommand = 0x2008;
constexpr std::uint16_t kHumidityCommand = 0x2061;
constexpr std::uint64_t kSerialNumber = 0x001122334455ULL;

class ScriptedI2cBus final : public II2cBus {
 public:
  MonotonicTimeMs write_duration_ms{};
  [[nodiscard]] MonotonicTimeMs completed_ms(MonotonicTimeMs dispatch_ms) const noexcept override {
    return monotonic_deadline_after(dispatch_ms, last_write_duration_ms_);
  }

  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    IoStatus status{IoStatus::ok};
    std::uint32_t detail{};
    std::array<std::uint8_t, 9> bytes{};
    std::size_t size{};
  };

  [[nodiscard]] bool expect_write(const std::uint16_t command, const IoStatus status = IoStatus::ok,
                                  const std::uint32_t detail = 0) noexcept {
    const auto command_data = enenra::sensors::sensirion::command_bytes(command);
    return expect_raw_write(command_data, status, detail);
  }

  [[nodiscard]] bool expect_raw_write(const std::span<const std::uint8_t> bytes,
                                      const IoStatus status = IoStatus::ok,
                                      const std::uint32_t detail = 0) noexcept {
    if (bytes.size() > Step{}.bytes.size()) {
      return false;
    }
    Step step{.kind = Kind::write, .status = status, .detail = detail, .size = bytes.size()};
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  template <std::size_t Size>
  [[nodiscard]] bool expect_read(const std::array<std::uint16_t, Size>& words,
                                 const IoStatus status = IoStatus::ok,
                                 const bool corrupt_crc = false,
                                 const std::uint32_t detail = 0) noexcept {
    Step step{.kind = Kind::read, .status = status, .detail = detail, .size = words.size() * 3U};
    if (step.size > step.bytes.size()) {
      return false;
    }
    for (std::size_t index = 0; index < words.size(); ++index) {
      const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
      const std::size_t offset = index * 3U;
      step.bytes[offset] = encoded[0];
      step.bytes[offset + 1] = encoded[1];
      step.bytes[offset + 2] = encoded[2];
    }
    if (corrupt_crc && step.size != 0U) {
      step.bytes[2] ^= 0xFFU;
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] IoResult write(const std::uint8_t address,
                               const std::span<const std::uint8_t> bytes) noexcept override {
    if (address != 0x58 || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write || step.size != bytes.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      if (step.bytes[index] != bytes[index]) {
        matched_ = false;
        return IoStatus::bus_error;
      }
    }
    last_write_duration_ms_ = write_duration_ms;
    return {step.status, step.detail, IoOperation::write};
  }

  [[nodiscard]] IoResult read(const std::uint8_t address,
                              const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x58 || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::read || step.size != bytes.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    if (step.status == IoStatus::ok) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = step.bytes[index];
      }
    }
    return {step.status, step.detail, IoOperation::read};
  }

  [[nodiscard]] IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                                    std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return IoStatus::bus_error;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  MonotonicTimeMs last_write_duration_ms_{};
  BoundedVector<Step, 128> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] std::array<std::uint16_t, 3> serial_words(
    const std::uint64_t serial = kSerialNumber) noexcept {
  return {
      static_cast<std::uint16_t>(serial >> 32U),
      static_cast<std::uint16_t>(serial >> 16U),
      static_cast<std::uint16_t>(serial),
  };
}

[[nodiscard]] bool append_identity(ScriptedI2cBus& bus, const std::uint16_t feature_set = 0x0020,
                                   const std::uint64_t serial = kSerialNumber) noexcept {
  return bus.expect_write(kSerialCommand) && bus.expect_read(serial_words(serial)) &&
         bus.expect_write(kFeatureCommand) &&
         bus.expect_read(std::array<std::uint16_t, 1>{feature_set});
}

[[nodiscard]] ProbeResult run_probe(enenra::sensors::Sgp30Provider& provider,
                                    ScriptedI2cBus& bus) noexcept {
  ProbeResult result = provider.begin_probe({0, 0x58}, 0);
  for (std::size_t step = 0; step < 12 && result.state == ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] ISensorDriver* identified_driver(enenra::sensors::Sgp30Provider& provider,
                                               ScriptedI2cBus& bus) noexcept {
  if (!append_identity(bus) || run_probe(provider, bus).state != ProbeState::matched) {
    return nullptr;
  }
  return provider.create(bus);
}

[[nodiscard]] DriverOperationResult collect_measurement(ISensorDriver& driver, ScriptedI2cBus& bus,
                                                        const MonotonicTimeMs command_ms,
                                                        const std::uint16_t eco2 = 400,
                                                        const std::uint16_t tvoc = 0,
                                                        const bool corrupt_crc = false) noexcept {
  static_cast<void>(bus.expect_write(kMeasureCommand));
  DriverOperationResult result = driver.service(command_ms);
  static_cast<void>(
      bus.expect_read(std::array<std::uint16_t, 2>{eco2, tvoc}, IoStatus::ok, corrupt_crc));
  return driver.service(result.next_action_ms);
}

[[nodiscard]] Metric canonical_float(const CapabilityId capability, const float value,
                                     const std::uint64_t source_instance_id) noexcept {
  return {
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 10,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .kind = MetricKind::canonical,
      .provenance = {.producer_id = "canonical_test",
                     .source_instance_id = source_instance_id,
                     .contributor_mask = capability_bit(capability)},
      .has_value = true,
  };
}

TEST_CASE("SGP30 provider positively identifies serial and feature set") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  CHECK_EQ(provider.endpoints().size(), 1);
  CHECK_EQ(provider.endpoints()[0].address, 0x58);
  CHECK(append_identity(bus));
  const ProbeResult probe = run_probe(provider, bus);
  ISensorDriver* const driver = provider.create(bus);
  CHECK_EQ(probe.state, ProbeState::matched);
  CHECK_NE(driver, nullptr);
  CHECK_EQ(probe.identity.manufacturer_serial,
           enenra::core::ManufacturerSerial::from_numeric(kSerialNumber));
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }

  CHECK_EQ(driver->identity().driver_type, std::string_view{"sgp30"});
  CHECK_EQ(driver->capabilities().size(), 2);
  CHECK_EQ(driver->capabilities()[0].capability, CapabilityId::total_volatile_organic_compounds);
  CHECK_EQ(driver->capabilities()[1].capability, CapabilityId::equivalent_carbon_dioxide);
  CHECK_EQ(driver->capabilities()[0].source_id, "sgp30.total_volatile_organic_compounds");
  CHECK_EQ(driver->capabilities()[1].source_id, "sgp30.equivalent_carbon_dioxide");
  CHECK_EQ(driver->capabilities()[0].freshness_ms, 4'000);
  CHECK_EQ(driver->input_descriptors().size(), 1);
  CHECK_EQ(driver->input_descriptors()[0].capability, CapabilityId::absolute_humidity);
  CHECK_EQ(driver->input_descriptors()[0].minimum_application_interval_ms, 60'000);
  CHECK(driver->maintenance_operations().empty());
  CHECK_EQ(driver->maintain(MaintenanceOperation::forced_recalibration, 0),
           OperationStatus::unsupported);
}

TEST_CASE("SGP30 provider rejects wrong product, old feature set, and zero serial") {
  SUBCASE("wrong product") {
    enenra::sensors::Sgp30Provider provider;
    ScriptedI2cBus bus;
    CHECK(append_identity(bus, 0x1020));
    CHECK_EQ(run_probe(provider, bus).state, ProbeState::no_match);
    CHECK_EQ(provider.create(bus), nullptr);
  }
  SUBCASE("old feature set") {
    enenra::sensors::Sgp30Provider provider;
    ScriptedI2cBus bus;
    CHECK(append_identity(bus, 0x001F));
    CHECK_EQ(run_probe(provider, bus).state, ProbeState::no_match);
  }
  SUBCASE("zero serial") {
    enenra::sensors::Sgp30Provider provider;
    ScriptedI2cBus bus;
    CHECK(bus.expect_write(kSerialCommand));
    CHECK(bus.expect_read(serial_words(0)));
    CHECK_EQ(run_probe(provider, bus).state, ProbeState::no_match);
  }
}

TEST_CASE("SGP30 keeps fifteen accepted initialization samples out of canonical eligibility") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  DriverOperationResult operation = driver->start(0);
  CHECK_EQ(operation.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);

  for (std::uint8_t sample = 0; sample < 15; ++sample) {
    const MonotonicTimeMs command_ms = static_cast<MonotonicTimeMs>(sample + 1U) * 1'000U;
    operation = collect_measurement(*driver, bus, command_ms);
    CAPTURE(sample);
    CHECK_EQ(operation.status, OperationStatus::ok);
    CHECK_EQ(operation.metrics.size(), 2);
    CHECK_EQ(operation.metrics[0].quality, MetricQuality::degraded);
    CHECK_EQ(operation.metrics[0].reason, QualityReason::warming_up);
    CHECK_EQ(driver->state(), DriverState::initializing);
    CHECK_EQ(operation.next_action_ms, command_ms + 1'000U);
  }

  operation = collect_measurement(*driver, bus, 16'000, 450, 12);
  CHECK_EQ(operation.metrics[0].quality, MetricQuality::valid);
  CHECK_EQ(operation.metrics[0].value.uint32_value, 12);
  CHECK_EQ(operation.metrics[1].value.uint32_value, 450);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK_EQ(driver->diagnostics().last_success_ms, 16'016);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 reports a measurement checksum failure specifically") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  const DriverOperationResult result = collect_measurement(*driver, bus, 1'000, 400, 0, true);
  CHECK_EQ(result.status, OperationStatus::checksum_mismatch);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().last_error.status, OperationStatus::checksum_mismatch);
  CHECK_EQ(driver->diagnostics().last_error.context, OperationContext::measurement);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 attributes a measurement response NACK to the read transaction") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  CHECK(bus.expect_write(kMeasureCommand));
  const DriverOperationResult command = driver->service(1'000);
  CHECK_EQ(command.status, OperationStatus::pending);
  constexpr std::uint32_t kNativeNackDetail = 0x108U;
  CHECK(bus.expect_read(std::array<std::uint16_t, 2>{}, IoStatus::nack, false, kNativeNackDetail));
  const DriverOperationResult response = driver->service(command.next_action_ms);
  CHECK_EQ(response.status, OperationStatus::nack);
  CHECK_EQ(response.events[0].error.operation, IoOperation::read);
  CHECK_EQ(response.events[0].error.detail, kNativeNackDetail);
  CHECK_EQ(driver->diagnostics().last_error.operation, IoOperation::read);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 waits through the guarded measurement response deadline") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  CHECK(bus.expect_write(kMeasureCommand));
  const DriverOperationResult command = driver->service(1'000);
  CHECK_EQ(command.status, OperationStatus::pending);
  CHECK_EQ(command.next_action_ms, 1'016);

  const DriverOperationResult too_early = driver->service(1'015);
  CHECK_EQ(too_early.status, OperationStatus::pending);
  CHECK_EQ(too_early.next_action_ms, 1'016);

  CHECK(bus.expect_read(std::array<std::uint16_t, 2>{400, 0}));
  const DriverOperationResult response = driver->service(1'016);
  CHECK_EQ(response.status, OperationStatus::ok);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 accepts fresh derived absolute humidity without coupling input errors") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  const std::uint16_t humidity_word = 2'939;
  CHECK(bus.expect_raw_write(
      enenra::sensors::sensirion::command_with_word({kHumidityCommand, humidity_word})));
  const DriverInputUpdate humidity{
      .capability = CapabilityId::absolute_humidity,
      .state = DriverInputState::pending,
      .metric =
          {
              .capability = CapabilityId::absolute_humidity,
              .value = MetricValue::from_float(11.48F),
              .timestamp_ms = 10,
              .quality = MetricQuality::valid,
              .reason = QualityReason::none,
              .kind = MetricKind::derived,
              .provenance = {.producer_id = "absolute_humidity_magnus_v1",
                             .source_instance_id = 0x1111,
                             .contributor_mask = capability_bit(CapabilityId::temperature) |
                                                 capability_bit(CapabilityId::relative_humidity),
                             .additional_source_instance_ids = {0x2222, 0, 0}},
              .has_value = true,
          },
  };
  const DriverInputResult applied = driver->update_input(humidity, 10);
  CHECK_EQ(applied.status, OperationStatus::ok);
  CHECK_EQ(applied.next_action_ms, 1'000);
  CHECK_EQ(applied.state, DriverInputState::active);
  CHECK_EQ(applied.application, DriverInputApplication::applied);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_provenance.source_instance_id, 0x1111);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_provenance.additional_source_instance_ids[0],
           0x2222);

  DriverInputUpdate unchanged_input = humidity;
  unchanged_input.metric.timestamp_ms = 60'010;
  const DriverInputResult unchanged = driver->update_input(unchanged_input, 60'010);
  CHECK_EQ(unchanged.status, OperationStatus::ok);
  CHECK_EQ(unchanged.application, DriverInputApplication::unchanged);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_ms, 10);

  DriverInputUpdate failed_input = humidity;
  failed_input.metric.timestamp_ms = 60'011;
  failed_input.metric.value = MetricValue::from_float(11.50F);
  constexpr std::uint32_t kInputTimeoutDetail = 0xA301U;
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kHumidityCommand, 2'944}),
                           IoStatus::timeout, kInputTimeoutDetail));
  const DriverInputResult failed = driver->update_input(failed_input, 60'011);
  CHECK_EQ(failed.status, OperationStatus::timeout);
  CHECK_EQ(failed.state, DriverInputState::apply_failed);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.context, OperationContext::runtime_input);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.detail, kInputTimeoutDetail);
  CHECK_EQ(driver->input_diagnostics()[0].last_application, DriverInputApplication::none);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 honors the humidity command completion time before measuring") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  constexpr MonotonicTimeMs kInputMs = 995;
  constexpr std::uint16_t kHumidityWord = 2'939;
  CHECK(bus.expect_raw_write(
      enenra::sensors::sensirion::command_with_word({kHumidityCommand, kHumidityWord})));
  const DriverInputUpdate humidity{
      .capability = CapabilityId::absolute_humidity,
      .state = DriverInputState::pending,
      .metric =
          {
              .capability = CapabilityId::absolute_humidity,
              .value = MetricValue::from_float(11.48F),
              .timestamp_ms = kInputMs,
              .quality = MetricQuality::valid,
              .reason = QualityReason::none,
              .kind = MetricKind::derived,
              .provenance = {.producer_id = "absolute_humidity_magnus_v1",
                             .source_instance_id = 0x1111,
                             .contributor_mask = capability_bit(CapabilityId::temperature) |
                                                 capability_bit(CapabilityId::relative_humidity)},
              .has_value = true,
          },
  };
  MonotonicTimeMs deadline_ms{};
  SUBCASE("instantaneous write") { deadline_ms = 1'005; }
  SUBCASE("write finishes after the scheduled measurement") {
    bus.write_duration_ms = 8;
    deadline_ms = 1'013;
  }
  const DriverInputResult applied = driver->update_input(humidity, kInputMs);
  bus.write_duration_ms = 0;
  CHECK_EQ(applied.status, OperationStatus::ok);
  CHECK_EQ(applied.application, DriverInputApplication::applied);
  CHECK_EQ(applied.next_action_ms, deadline_ms);

  const DriverOperationResult too_early = driver->service(deadline_ms - 1);
  CHECK_EQ(too_early.status, OperationStatus::pending);
  CHECK_EQ(too_early.next_action_ms, deadline_ms);

  CHECK(bus.expect_write(kMeasureCommand));
  const DriverOperationResult command = driver->service(deadline_ms);
  CHECK_EQ(command.status, OperationStatus::pending);
  CHECK_EQ(command.next_action_ms, deadline_ms + 16);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("canonical temperature and humidity reach SGP30 through evaluator and input graph") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  enenra::evaluation::AbsoluteHumidityEvaluator humidity_evaluator;
  EvaluatorPipeline pipeline;
  CHECK_EQ(pipeline.add(humidity_evaluator), PipelineStatus::ok);
  constexpr std::array<CapabilityId, 2> external_capabilities{
      CapabilityId::temperature,
      CapabilityId::relative_humidity,
  };
  CHECK_EQ(pipeline.build(external_capabilities), PipelineStatus::ok);

  DriverInputGraph input_graph;
  CHECK_EQ(input_graph.register_driver(*driver), DriverInputGraphStatus::ok);
  CHECK_EQ(input_graph.register_external_producer(CapabilityId::absolute_humidity),
           DriverInputGraphStatus::ok);
  CHECK_EQ(input_graph.build().status, DriverInputGraphStatus::ok);

  const std::array<Metric, 2> canonical_inputs{
      canonical_float(CapabilityId::temperature, 25.0F, 0x1111),
      canonical_float(CapabilityId::relative_humidity, 50.0F, 0x2222),
  };
  CHECK_EQ(pipeline.evaluate(canonical_inputs, 10), PipelineStatus::ok);
  CHECK_EQ(pipeline.derived_outputs().size(), 1);
  CHECK(bus.expect_raw_write(
      enenra::sensors::sensirion::command_with_word({kHumidityCommand, 2'940})));
  const DriverInputDispatchResult dispatched = input_graph.dispatch(pipeline.derived_outputs(), 10);
  CHECK_EQ(dispatched.applied_count, 1);
  CHECK_EQ(dispatched.failed_count, 0);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_provenance.source_instance_id, 0x1111);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_provenance.additional_source_instance_ids[0],
           0x2222);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 uses shared bounded recovery and restarts initialization") {
  enenra::sensors::Sgp30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_write(kIaqInitCommand));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  constexpr std::uint32_t kNativeTimeoutDetail = 0xA502U;
  CHECK(bus.expect_write(kMeasureCommand, IoStatus::timeout, kNativeTimeoutDetail));
  DriverOperationResult operation = driver->service(1'000);
  CHECK_EQ(operation.status, OperationStatus::timeout);
  CHECK_EQ(operation.events[0].error.detail, kNativeTimeoutDetail);
  CHECK_EQ(operation.events[0].error.operation, IoOperation::write);
  CHECK_EQ(driver->diagnostics().last_error.detail, kNativeTimeoutDetail);
  CHECK_EQ(driver->diagnostics().last_error.operation, IoOperation::write);
  CHECK(bus.expect_write(kMeasureCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(2'000).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kMeasureCommand, IoStatus::timeout));
  operation = driver->service(3'000);
  CHECK_EQ(operation.status, OperationStatus::timeout);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(operation.next_action_ms, 4'000);

  CHECK(bus.expect_write(kIaqInitCommand));
  operation = driver->service(4'000);
  CHECK_EQ(operation.status, OperationStatus::pending);
  CHECK_EQ(operation.next_action_ms, 4'010);
  operation = driver->service(4'010);
  CHECK_EQ(operation.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK_EQ(operation.next_action_ms, 5'010);

  operation = collect_measurement(*driver, bus, 5'010);
  CHECK_EQ(operation.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SGP30 provider exposes one static registry entry") {
  SensorProviderRegistry registry;
  ScriptedI2cBus bus;
  CHECK_EQ(enenra::sensors::register_sgp30_provider(registry), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.providers().size(), 1);
  CHECK(append_identity(bus));
  ProviderProbeResult result = registry.begin_probe({0, 0x58}, 0);
  for (std::size_t step = 0; step < 12 && result.probe.state == ProbeState::pending; ++step) {
    result = registry.step_probe(bus, result.probe.next_action_ms);
  }
  CHECK_EQ(result.probe.state, ProbeState::matched);
  CHECK_NE(registry.create(bus), nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

}  // namespace
