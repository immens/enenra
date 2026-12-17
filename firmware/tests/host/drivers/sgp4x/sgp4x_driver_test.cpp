#include "sgp4x_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/aggregator.h"
#include "enenra/sensors/sensirion_i2c.h"
#include "enenra/sensors/sgp4x_registration.h"

namespace {

namespace core = enenra::core;
namespace sgp4x = enenra::sensors::sgp4x;

class SensorBus final : public core::II2cBus {
 public:
  sgp4x::Model model{sgp4x::Model::sgp41};
  core::IoStatus next_write{core::IoStatus::ok};
  core::IoStatus next_read{core::IoStatus::ok};
  core::IoStatus off_status{core::IoStatus::ok};
  std::uint64_t serial{0x123456789ABC};
  std::uint16_t command{};
  std::uint16_t conditioning_voc{};
  std::uint16_t voc{25'000};
  std::uint16_t nox{15'000};
  std::uint32_t writes{};
  std::uint32_t reads{};
  std::uint32_t off_attempts{};
  core::IoStatus unsupported{core::IoStatus::nack};
  bool heater{};
  bool conditioning{};
  bool bad_crc{};
  std::array<std::uint8_t, 8> last_measurement{};

  core::IoResult write(const std::uint8_t address,
                       const std::span<const std::uint8_t> bytes) noexcept override {
    ++writes;
    if (address != sgp4x::kAddress || bytes.size() < 2U) {
      return {core::IoStatus::bus_error, 0, core::IoOperation::write};
    }
    command = static_cast<std::uint16_t>((bytes[0] << 8U) | bytes[1]);
    if (command == sgp4x::kHeaterOffCommand) {
      ++off_attempts;
      if (off_status == core::IoStatus::ok) {
        heater = false;
        conditioning = false;
      }
      return {off_status, 0x101, core::IoOperation::write};
    }
    const auto status = next_write;
    next_write = core::IoStatus::ok;
    if (status != core::IoStatus::ok) {
      return {status, 0x108, core::IoOperation::write};
    }
    if ((model == sgp4x::Model::sgp40 &&
         (command == sgp4x::kConditioningCommand || command == sgp4x::kSgp41MeasurementCommand)) ||
        (model == sgp4x::Model::sgp41 && command == sgp4x::kSgp40MeasurementCommand)) {
      return {unsupported, 0x108, core::IoOperation::write};
    }
    if (bytes.size() == last_measurement.size()) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        last_measurement[index] = bytes[index];
      }
      heater = true;
      conditioning = command == sgp4x::kConditioningCommand;
    }
    return {core::IoStatus::ok, 0, core::IoOperation::write};
  }

  core::IoResult read(const std::uint8_t address,
                      const std::span<std::uint8_t> bytes) noexcept override {
    ++reads;
    const auto status = next_read;
    next_read = core::IoStatus::ok;
    if (status != core::IoStatus::ok) {
      return {status, 0x108, core::IoOperation::read};
    }
    if (address != sgp4x::kAddress || bytes.size() % 3U != 0U) {
      return {core::IoStatus::bus_error, 0, core::IoOperation::read};
    }
    for (std::size_t index = 0; index < bytes.size() / 3U; ++index) {
      const std::uint16_t value = command == sgp4x::kSerialCommand
                                      ? static_cast<std::uint16_t>(serial >> (16U * (2U - index)))
                                  : command == sgp4x::kConditioningCommand ? conditioning_voc
                                  : index == 0U                            ? voc
                                                                           : nox;
      const auto word = enenra::sensors::sensirion::encode_word(value);
      for (std::size_t byte = 0; byte < word.size(); ++byte) {
        bytes[index * 3U + byte] = word[byte];
      }
    }
    if (bad_crc && !bytes.empty()) {
      bytes.back() ^= 1U;
    }
    return {core::IoStatus::ok, 0, core::IoOperation::read};
  }

  core::IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                            std::span<std::uint8_t>) noexcept override {
    return core::IoStatus::bus_error;
  }
};

struct Fixture {
  SensorBus bus{};
  enenra::sensors::Sgp4xProvider provider{};
  core::ISensorDriver* driver{};
  core::MonotonicTimeMs now{100};

  bool identify(const sgp4x::Model model = sgp4x::Model::sgp41) {
    bus.model = model;
    auto result = provider.begin_probe({0, sgp4x::kAddress}, now);
    for (std::size_t count = 0; result.state == core::ProbeState::pending && count < 16U; ++count) {
      now = result.next_action_ms;
      result = provider.step_probe(bus, now);
    }
    CHECK_FALSE(bus.heater);
    driver = provider.create(bus);
    return result.state == core::ProbeState::matched && driver != nullptr;
  }

  core::DriverOperationResult begin() {
    auto result = driver->start(now);
    now = result.next_action_ms;
    result = driver->service(now);
    if (bus.model == sgp4x::Model::sgp41) {
      CHECK(bus.conditioning);
      CHECK_EQ(result.next_action_ms - now, 9'000U);
      now = result.next_action_ms;
      result = driver->service(now);
    }
    now = result.next_action_ms;
    return driver->service(now);
  }

  core::DriverOperationResult sample(core::MonotonicTimeMs deadline) {
    now = deadline;
    auto result = driver->service(now);
    if (result.status == core::OperationStatus::pending) {
      now = result.next_action_ms;
      result = driver->service(now);
    }
    return result;
  }
};

core::DriverInputUpdate input(const core::CapabilityId capability, const float value,
                              const core::MonotonicTimeMs now_ms) {
  return {.capability = capability,
          .state = core::DriverInputState::pending,
          .metric = {.capability = capability,
                     .value = core::MetricValue::from_float(value),
                     .timestamp_ms = now_ms,
                     .quality = core::MetricQuality::valid,
                     .kind = core::MetricKind::canonical,
                     .provenance = {"sht4x", 0x5555, core::capability_bit(capability)},
                     .has_value = true}};
}

}  // namespace

TEST_CASE("SGP4X-001 registered provider exposes both variants through the public seam") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    SensorBus bus;
    bus.model = model;
    core::SensorProviderRegistry registry;
    CHECK_EQ(enenra::sensors::register_sgp4x_provider(registry), core::ProviderRegistryStatus::ok);
    CHECK_EQ(registry.providers().size(), 1U);
    if (registry.providers().empty()) {
      return;
    }
    registry.providers().front()->reset();
    auto result = registry.begin_probe({0, sgp4x::kAddress}, 0);
    core::MonotonicTimeMs now{};
    for (unsigned step = 0; result.probe.state == core::ProbeState::pending && step < 16U; ++step) {
      now = result.probe.next_action_ms;
      result = registry.step_probe(bus, now);
    }
    CHECK_EQ(result.probe.state, core::ProbeState::matched);
    auto* driver = registry.create(bus);
    CHECK(driver != nullptr);
    if (driver == nullptr) {
      return;
    }
    CHECK_EQ(std::string_view{driver->identity().driver_type}, "sgp4x");
    CHECK_EQ(driver->capabilities().size(), model == sgp4x::Model::sgp41 ? 2U : 1U);
    CHECK_FALSE(bus.heater);
  }
}

TEST_CASE("SGP4X-002 raw indices reach canonical metrics without concentration conversion") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    Fixture fixture;
    CHECK(fixture.identify(model));
    if (fixture.driver == nullptr) {
      return;
    }
    core::Aggregator aggregator;
    for (const auto& descriptor : fixture.driver->capabilities()) {
      CHECK_EQ(aggregator.add_source(descriptor, fixture.driver->identity().instance_id, 0),
               core::AggregatorStatus::ok);
    }
    auto operation = fixture.begin();
    for (unsigned sample = 1; sample < 47U; ++sample) {
      operation = fixture.sample(operation.next_action_ms);
    }
    aggregator.set_driver_state(fixture.driver->identity().instance_id, fixture.driver->state());
    for (const auto& metric : operation.metrics) {
      CHECK_EQ(aggregator.ingest(metric), core::AggregatorStatus::ok);
      const auto canonical = aggregator.canonical(metric.capability, fixture.now);
      CHECK(canonical.metric.has_value);
      CHECK_EQ(canonical.metric.kind, core::MetricKind::canonical);
      CHECK_EQ(canonical.metric.value.uint32_value, metric.value.uint32_value);
      CHECK_EQ(canonical.metric.reason, core::QualityReason::accuracy_not_guaranteed);
      CHECK_EQ(core::capability_descriptor(metric.capability).unit,
               core::CanonicalUnit::index_points);
    }
    CHECK_FALSE(
        aggregator.canonical(core::CapabilityId::total_volatile_organic_compounds, fixture.now)
            .metric.has_value);
    CHECK_EQ(fixture.driver->shutdown(fixture.now).status, core::OperationStatus::ok);
  }
}

TEST_CASE("SGP4X-001 identity does not require an algorithm-usable model response") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    for (const auto value : {0U, 65'000U, 65'535U}) {
      CAPTURE(model);
      CAPTURE(value);
      Fixture fixture;
      fixture.bus.voc = static_cast<std::uint16_t>(value);
      fixture.bus.conditioning_voc = static_cast<std::uint16_t>(value);
      CHECK(fixture.identify(model));
      CHECK_FALSE(fixture.bus.heater);
    }
  }
}

TEST_CASE("SGP40 fallback still requires a positive response after ambiguous I/O") {
  for (auto status :
       {core::IoStatus::invalid_response, core::IoStatus::bus_error, core::IoStatus::timeout}) {
    Fixture fixture;
    fixture.bus.unsupported = status;
    CHECK_EQ(fixture.identify(sgp4x::Model::sgp40), status == core::IoStatus::invalid_response);
  }
  CHECK_EQ(core::map_io_status(core::IoStatus::invalid_response), core::OperationStatus::bus_error);
}

TEST_CASE("SGP4X-001 positive family identification leaves the heater off") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    Fixture fixture;
    CHECK(fixture.identify(model));
    if (fixture.driver == nullptr) {
      return;
    }
    CHECK_EQ(fixture.driver->identity().model, model == sgp4x::Model::sgp40 ? "SGP40" : "SGP41");
    CHECK_EQ(fixture.driver->identity().manufacturer_serial.numeric_value, fixture.bus.serial);
    CHECK_EQ(fixture.driver->capabilities().size(), model == sgp4x::Model::sgp40 ? 1U : 2U);
    CHECK_EQ(fixture.driver->input_descriptors().size(), 2U);
    CHECK(fixture.driver->maintenance_operations().empty());
  }
  Fixture corrupt;
  corrupt.bus.bad_crc = true;
  CHECK_FALSE(corrupt.identify());
  Fixture missing_identity;
  missing_identity.bus.serial = 0;
  CHECK_FALSE(missing_identity.identify());
  Fixture failed_shutdown;
  failed_shutdown.bus.off_status = core::IoStatus::timeout;
  CHECK_FALSE(failed_shutdown.identify());
}

TEST_CASE(
    "SGP4X-003 conditioning dispatch has headroom and never waits after a failed transition") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.driver->start(fixture.now);
  const auto before_off_delay = fixture.bus.writes;
  CHECK_EQ(fixture.driver->service(result.next_action_ms - 1).status,
           core::OperationStatus::pending);
  CHECK_EQ(fixture.bus.writes, before_off_delay);
  fixture.now = result.next_action_ms;
  result = fixture.driver->service(fixture.now);
  CHECK_EQ(result.next_action_ms - fixture.now, 9'000U);
  CHECK(fixture.bus.conditioning);
  const auto before_transition = fixture.bus.writes;
  static_cast<void>(fixture.driver->service(result.next_action_ms - 1));
  CHECK_EQ(fixture.bus.writes, before_transition);
  SUBCASE("failed normal command stops immediately") {
    fixture.bus.next_write = core::IoStatus::nack;
    const auto failed = fixture.driver->service(result.next_action_ms);
    CHECK_EQ(failed.status, core::OperationStatus::nack);
    CHECK_EQ(failed.next_action_ms - result.next_action_ms, 1'000U);
    CHECK_EQ(failed.events[0].id, core::DiagnosticEventId::recovery_started);
    CHECK_FALSE(fixture.bus.heater);
    CHECK_EQ(fixture.bus.command, sgp4x::kHeaterOffCommand);
  }
  SUBCASE("late transition is aborted rather than starting a measurement") {
    const auto failed = fixture.driver->service(result.next_action_ms + 500U);
    CHECK_EQ(failed.status, core::OperationStatus::timeout);
    CHECK_FALSE(fixture.bus.heater);
    CHECK_EQ(fixture.bus.command, sgp4x::kHeaterOffCommand);
  }
  SUBCASE("shutdown failure is separately observable") {
    fixture.bus.next_write = core::IoStatus::nack;
    fixture.bus.off_status = core::IoStatus::bus_error;
    const auto failed = fixture.driver->service(result.next_action_ms);
    CHECK_EQ(failed.events.size(), 2U);
    CHECK_EQ(failed.events[1].error.context, core::OperationContext::shutdown);
    CHECK_EQ(failed.events[1].error.status, core::OperationStatus::bus_error);
  }
}

TEST_CASE(
    "SGP4X-002/004 blackout and independent accuracy caveats count accepted 1 Hz observations") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    Fixture fixture;
    CHECK(fixture.identify(model));
    if (fixture.driver == nullptr) {
      return;
    }
    auto result = fixture.begin();
    for (std::uint32_t count = 1; count <= 21'600U; ++count) {
      if (count <= 46U) {
        CHECK(result.metrics.empty());
        CHECK_EQ(fixture.driver->state(), core::DriverState::initializing);
      } else {
        CHECK_EQ(result.metrics.size(), model == sgp4x::Model::sgp40 ? 1U : 2U);
        CHECK_EQ(fixture.driver->state(), core::DriverState::operational);
        if (result.metrics.empty()) {
          return;
        }
        CHECK_EQ(result.metrics[0].quality,
                 count < 5'400U ? core::MetricQuality::degraded : core::MetricQuality::valid);
        CHECK_EQ(result.metrics[0].reason, count < 5'400U
                                               ? core::QualityReason::accuracy_not_guaranteed
                                               : core::QualityReason::none);
        CHECK(core::metric_value_is_valid_for_capability(result.metrics[0].capability,
                                                         result.metrics[0].value));
        if (model == sgp4x::Model::sgp41) {
          CHECK_EQ(result.metrics[1].quality,
                   count < 21'600U ? core::MetricQuality::degraded : core::MetricQuality::valid);
        }
      }
      if (count == 60U) {
        // A missing response is not a synthetic algorithm sample or a new blackout.
        fixture.bus.next_read = core::IoStatus::nack;
        result = fixture.sample(result.next_action_ms);
        CHECK_EQ(result.status, core::OperationStatus::nack);
        CHECK(result.metrics.empty());
        CHECK_EQ(fixture.driver->state(), core::DriverState::operational);
      }
      if (count != 21'600U) {
        result = fixture.sample(result.next_action_ms);
      }
    }
  }
}

TEST_CASE(
    "SGP4X-005 paired inputs are staged then physically sent; either stale member selects both "
    "defaults") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  CHECK_EQ(fixture.bus.last_measurement,
           sgp4x::measurement_command(sgp4x::kSgp41MeasurementCommand));
  const auto writes = fixture.bus.writes;
  auto temperature = input(core::CapabilityId::temperature, 20.0F, fixture.now);
  auto humidity = input(core::CapabilityId::relative_humidity, 40.0F, fixture.now);
  CHECK_EQ(fixture.driver->update_input(temperature, fixture.now).application,
           core::DriverInputApplication::staged);
  CHECK_EQ(fixture.bus.writes, writes);
  CHECK_FALSE(fixture.driver->input_diagnostics()[0].has_last_applied);
  result = fixture.sample(result.next_action_ms);
  CHECK_EQ(fixture.bus.last_measurement,
           sgp4x::measurement_command(sgp4x::kSgp41MeasurementCommand));
  CHECK_FALSE(fixture.driver->input_diagnostics()[0].has_last_applied);
  CHECK_EQ(fixture.driver->update_input(humidity, fixture.now).application,
           core::DriverInputApplication::staged);
  result = fixture.sample(result.next_action_ms);
  sgp4x::Compensation encoded{};
  CHECK(sgp4x::encode_compensation(20, 40, encoded));
  CHECK_EQ(fixture.bus.last_measurement,
           sgp4x::measurement_command(sgp4x::kSgp41MeasurementCommand, encoded));
  const auto applied = fixture.driver->input_diagnostics()[0].last_applied_ms;
  CHECK(fixture.driver->input_diagnostics()[0].has_last_applied);
  CHECK_EQ(fixture.driver->input_diagnostics()[1].last_applied_ms, applied);
  CHECK_EQ(fixture.driver->input_diagnostics()[0].last_applied_provenance.source_instance_id,
           0x5555U);
  fixture.bus.next_write = core::IoStatus::nack;
  result = fixture.sample(result.next_action_ms);
  CHECK_EQ(fixture.driver->input_diagnostics()[0].state, core::DriverInputState::apply_failed);
  CHECK_EQ(fixture.driver->input_diagnostics()[0].last_applied_ms, applied);
  // Only refresh RH. Temperature ages out even without another graph notification.
  humidity.metric.timestamp_ms = fixture.now + 6'000U;
  CHECK_EQ(fixture.driver->update_input(humidity, humidity.metric.timestamp_ms).application,
           core::DriverInputApplication::staged);
  result = fixture.sample(humidity.metric.timestamp_ms);
  CHECK_EQ(fixture.bus.last_measurement,
           sgp4x::measurement_command(sgp4x::kSgp41MeasurementCommand));
  CHECK_EQ(fixture.driver->input_diagnostics()[0].state, core::DriverInputState::stale);
  CHECK_EQ(fixture.driver->input_diagnostics()[0].last_applied_ms, applied);
  CHECK_EQ(fixture.driver->input_diagnostics()[1].last_application,
           core::DriverInputApplication::none);
  temperature.metric.quality = core::MetricQuality::degraded;
  CHECK_EQ(fixture.driver->update_input(temperature, fixture.now).state,
           core::DriverInputState::rejected);
}

TEST_CASE("SGP4X-006 CRC failures trigger bounded re-identification and a fresh blackout") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  for (std::size_t index = 1; index < 50U; ++index) {
    result = fixture.sample(result.next_action_ms);
  }
  CHECK_EQ(fixture.driver->state(), core::DriverState::operational);
  fixture.bus.bad_crc = true;
  for (std::size_t index = 0; index < 3U; ++index) {
    result = fixture.sample(result.next_action_ms);
  }
  CHECK_EQ(result.status, core::OperationStatus::checksum_mismatch);
  CHECK_EQ(fixture.driver->diagnostics().acquisition_error_count, 3U);
  CHECK_EQ(fixture.driver->state(), core::DriverState::degraded);
  CHECK_FALSE(fixture.bus.heater);
  fixture.bus.bad_crc = false;
  for (std::size_t index = 0;
       index < 16U && fixture.driver->state() != core::DriverState::initializing; ++index) {
    fixture.now = result.next_action_ms;
    result = fixture.driver->service(fixture.now);
  }
  CHECK_EQ(fixture.driver->state(), core::DriverState::initializing);
  CHECK(result.metrics.empty());
  CHECK_EQ(fixture.driver->diagnostics().acquisition_error_count, 3U);
  CHECK_EQ(result.events[0].id, core::DiagnosticEventId::recovery_succeeded);
  for (std::size_t index = 1; index < 47U; ++index) {
    result = fixture.sample(result.next_action_ms);
  }
  CHECK_EQ(fixture.driver->state(), core::DriverState::operational);
  CHECK_EQ(result.metrics[0].quality, core::MetricQuality::degraded);
  CHECK_EQ(fixture.driver->shutdown(fixture.now).status, core::OperationStatus::ok);
  CHECK_FALSE(fixture.bus.heater);
}

TEST_CASE("SGP4x probe aborts late conditioning and does not accept a corrupt model response") {
  for (const bool late : {false, true}) {
    sgp4x::Probe probe;
    SensorBus bus;
    probe.begin({0, sgp4x::kAddress}, 0);
    auto result = probe.result();
    for (std::size_t index = 0; index < 4U; ++index) {
      result = probe.step(bus, result.next_action_ms);
    }
    CHECK(bus.conditioning);
    bus.bad_crc = !late;
    result = probe.step(bus, result.next_action_ms + (late ? 9'000U : 0U));
    CHECK_EQ(result.state, core::ProbeState::failed);
    CHECK_EQ(result.status,
             late ? core::OperationStatus::timeout : core::OperationStatus::checksum_mismatch);
    CHECK_FALSE(bus.heater);
  }
}

TEST_CASE(
    "SGP4X-006 recovery retains native transport evidence and eventually uses the failed-reprobe "
    "cadence") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  for (std::size_t index = 0; index < 3U; ++index) {
    fixture.bus.next_read = core::IoStatus::nack;
    result = fixture.sample(result.next_action_ms);
  }
  CHECK_EQ(fixture.driver->diagnostics().last_acquisition_error.operation, core::IoOperation::read);
  CHECK_EQ(fixture.driver->diagnostics().last_acquisition_error.detail, 0x108U);
  fixture.bus.off_status = core::IoStatus::timeout;
  for (const core::MonotonicTimeMs delay : {5'000U, 30'000U, 300'000U, 300'000U}) {
    fixture.now = result.next_action_ms;
    result = fixture.driver->service(fixture.now);
    CHECK_EQ(result.next_action_ms - fixture.now, delay);
    CHECK_EQ(fixture.driver->diagnostics().last_error.status, core::OperationStatus::timeout);
    CHECK_EQ(fixture.driver->diagnostics().last_error.context, core::OperationContext::identity);
    CHECK_EQ(fixture.driver->diagnostics().last_error.operation, core::IoOperation::write);
    CHECK_EQ(fixture.driver->diagnostics().last_error.detail, 0x101U);
  }
  CHECK_EQ(fixture.driver->state(), core::DriverState::failed);
  fixture.bus.off_status = core::IoStatus::ok;
  for (std::size_t index = 0;
       index < 20U && fixture.driver->state() != core::DriverState::initializing; ++index) {
    fixture.now = result.next_action_ms;
    result = fixture.driver->service(fixture.now);
  }
  CHECK_EQ(fixture.driver->state(), core::DriverState::initializing);
  CHECK(result.metrics.empty());
  CHECK_EQ(fixture.driver->diagnostics().last_error.status, core::OperationStatus::ok);
  CHECK_EQ(fixture.driver->diagnostics().acquisition_error_count, 3U);
}

TEST_CASE("SGP4X-006 recovery cannot silently adopt a replacement serial") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  for (std::size_t index = 0; index < 3U; ++index) {
    fixture.bus.next_read = core::IoStatus::nack;
    result = fixture.sample(result.next_action_ms);
  }
  fixture.bus.serial += 1U;
  for (std::size_t index = 0; index < 16U; ++index) {
    fixture.now = result.next_action_ms;
    result = fixture.driver->service(fixture.now);
    if (result.status != core::OperationStatus::pending) {
      break;
    }
  }
  CHECK_EQ(result.status, core::OperationStatus::no_match);
  CHECK_EQ(fixture.driver->state(), core::DriverState::degraded);
  CHECK_NE(fixture.driver->identity().instance_id, fixture.bus.serial);
  CHECK_FALSE(fixture.bus.heater);
}

TEST_CASE("SGP4X-002 response completion does not accumulate sampling-phase drift") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  const auto first_slot_ms = result.next_action_ms;
  result = fixture.driver->service(first_slot_ms);
  const auto delayed_read_ms = result.next_action_ms + 700U;
  result = fixture.driver->service(delayed_read_ms);
  CHECK_EQ(result.next_action_ms, first_slot_ms + sgp4x::kSampleIntervalMs);

  const auto second_slot_ms = result.next_action_ms;
  result = fixture.driver->service(second_slot_ms);
  result = fixture.driver->service(result.next_action_ms + 125U);
  CHECK_EQ(result.next_action_ms, second_slot_ms + sgp4x::kSampleIntervalMs);
}

TEST_CASE("SGP4X-002 complete cadence overruns skip expired slots without a replay burst") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  const auto sample_slot_ms = result.next_action_ms;
  result = fixture.driver->service(sample_slot_ms);
  const auto delayed_read_ms = result.next_action_ms + 2'125U;
  const auto writes_before_read = fixture.bus.writes;
  result = fixture.driver->service(delayed_read_ms);
  CHECK_EQ(result.next_action_ms, sample_slot_ms + 3U * sgp4x::kSampleIntervalMs);
  CHECK_EQ(fixture.bus.writes, writes_before_read);

  static_cast<void>(fixture.driver->service(result.next_action_ms - 1U));
  CHECK_EQ(fixture.bus.writes, writes_before_read);
  result = fixture.driver->service(result.next_action_ms);
  CHECK_EQ(result.status, core::OperationStatus::pending);
  CHECK_EQ(fixture.bus.writes, writes_before_read + 1U);
}

TEST_CASE("SGP4X-002 acquisition failures retain the absolute sampling phase") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  const auto sample_slot_ms = result.next_action_ms;
  result = fixture.driver->service(sample_slot_ms);
  fixture.bus.next_read = core::IoStatus::nack;
  result = fixture.driver->service(result.next_action_ms + 700U);
  CHECK_EQ(result.status, core::OperationStatus::nack);
  CHECK_EQ(result.next_action_ms, sample_slot_ms + sgp4x::kSampleIntervalMs);
}

TEST_CASE("SGP4X-002 periodic deadline arithmetic saturates without wrapping") {
  Fixture fixture;
  CHECK(fixture.identify());
  if (fixture.driver == nullptr) {
    return;
  }
  auto result = fixture.begin();
  constexpr auto maximum = std::numeric_limits<core::MonotonicTimeMs>::max();
  result = fixture.driver->service(maximum - sgp4x::kSgp41ResponseDelayMs + 1U);
  CHECK_EQ(result.status, core::OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, maximum);
  result = fixture.driver->service(maximum);
  CHECK_EQ(result.status, core::OperationStatus::ok);
  CHECK_EQ(result.next_action_ms, maximum);
}
