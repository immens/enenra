#include "sps30_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/sensors/sensirion_i2c.h"

namespace {

using namespace enenra::core;

constexpr std::uint16_t kStartCommand = 0x0010;
constexpr std::uint16_t kStopCommand = 0x0104;
constexpr std::uint16_t kReadyCommand = 0x0202;
constexpr std::uint16_t kMeasurementCommand = 0x0300;
constexpr std::uint16_t kProductCommand = 0xD002;
constexpr std::uint16_t kSerialCommand = 0xD033;
constexpr std::uint16_t kDeviceStatusCommand = 0xD206;
constexpr std::uint16_t kFanCleaningCommand = 0x5607;
constexpr std::uint64_t kSerialNumber = 0xABCD0123456789EFULL;
constexpr std::array<float, 10> kValues{1.0F,  2.0F,  3.0F,  4.0F,   20.0F,
                                        40.0F, 60.0F, 80.0F, 100.0F, 0.5F};

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
    frame[index * 3] = encoded[0];
    frame[index * 3 + 1] = encoded[1];
    frame[index * 3 + 2] = encoded[2];
  }
  return frame;
}

template <std::size_t Size>
[[nodiscard]] auto encode_text(const std::array<std::uint8_t, Size>& text) noexcept {
  static_assert(Size % 2 == 0);
  std::array<std::uint16_t, Size / 2> words{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    words[index] = static_cast<std::uint16_t>(text[index * 2]) << 8U | text[index * 2 + 1];
  }
  return encode_words(words);
}

[[nodiscard]] std::array<std::uint8_t, 60> measurement_frame(
    const std::array<float, 10>& values = kValues) noexcept {
  std::array<std::uint16_t, 20> words{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(values[index]);
    words[index * 2] = static_cast<std::uint16_t>(bits >> 16U);
    words[index * 2 + 1] = static_cast<std::uint16_t>(bits);
  }
  return encode_words(words);
}

class ScriptedI2cBus final : public II2cBus {
 public:
  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    IoStatus status{IoStatus::ok};
    std::uint32_t detail{};
    std::array<std::uint8_t, 60> bytes{};
    std::size_t size{};
  };

  [[nodiscard]] bool expect_write(const std::uint16_t command, const IoStatus status = IoStatus::ok,
                                  const std::uint32_t detail = 0) noexcept {
    return expect_raw_write(enenra::sensors::sensirion::command_bytes(command), status, detail);
  }

  [[nodiscard]] bool expect_raw_write(const std::span<const std::uint8_t> bytes,
                                      const IoStatus status = IoStatus::ok,
                                      const std::uint32_t detail = 0) noexcept {
    Step step{.kind = Kind::write, .status = status, .detail = detail, .size = bytes.size()};
    if (step.size > step.bytes.size()) {
      return false;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  template <std::size_t Size>
  [[nodiscard]] bool expect_read(const std::array<std::uint8_t, Size>& bytes,
                                 const IoStatus status = IoStatus::ok,
                                 const std::uint32_t detail = 0) noexcept {
    Step step{.kind = Kind::read, .status = status, .detail = detail, .size = bytes.size()};
    static_assert(Size <= Step{}.bytes.size());
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] IoResult write(const std::uint8_t address,
                               const std::span<const std::uint8_t> bytes) noexcept override {
    return consume(Kind::write, address, bytes);
  }

  [[nodiscard]] IoResult read(const std::uint8_t address,
                              const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x69 || next_ >= steps_.size()) {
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
    return {step.status, step.detail};
  }

  [[nodiscard]] IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                                    std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return IoStatus::bus_error;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  [[nodiscard]] IoResult consume(const Kind kind, const std::uint8_t address,
                                 const std::span<const std::uint8_t> bytes) noexcept {
    if (address != 0x69 || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != kind || step.size != bytes.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      if (step.bytes[index] != bytes[index]) {
        matched_ = false;
        return IoStatus::bus_error;
      }
    }
    return {step.status, step.detail};
  }

  BoundedVector<Step, 64> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] bool append_identity(ScriptedI2cBus& bus, const bool valid_product = true) noexcept {
  std::array<std::uint8_t, 8> product{'0', '0', '0', '8', '0', '0', '0', '0'};
  if (!valid_product) {
    product[3] = '7';
  }
  std::array<std::uint8_t, 32> serial{};
  constexpr std::array<std::uint8_t, 16> serial_text{'A', 'B', 'C', 'D', '0', '1', '2', '3',
                                                     '4', '5', '6', '7', '8', '9', 'E', 'F'};
  for (std::size_t index = 0; index < serial_text.size(); ++index) {
    serial[index] = serial_text[index];
  }
  return bus.expect_write(kProductCommand) && bus.expect_read(encode_text(product)) &&
         (valid_product ? bus.expect_write(kSerialCommand) && bus.expect_read(encode_text(serial))
                        : true);
}

[[nodiscard]] ProbeResult run_probe(enenra::sensors::Sps30Provider& provider,
                                    ScriptedI2cBus& bus) noexcept {
  ProbeResult result = provider.begin_probe({0, 0x69}, 0);
  for (std::size_t step = 0; step < 8 && result.state == ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] ISensorDriver* identified_driver(enenra::sensors::Sps30Provider& provider,
                                               ScriptedI2cBus& bus) noexcept {
  if (!append_identity(bus) || run_probe(provider, bus).state != ProbeState::matched) {
    return nullptr;
  }
  return provider.create(bus);
}

[[nodiscard]] DriverOperationResult collect_measurement(
    ISensorDriver& driver, ScriptedI2cBus& bus, const MonotonicTimeMs now_ms,
    const bool ready = true, const std::array<float, 10>& values = kValues) noexcept {
  static_cast<void>(bus.expect_write(kReadyCommand));
  DriverOperationResult result = driver.service(now_ms);
  static_cast<void>(bus.expect_read(
      encode_words(std::array<std::uint16_t, 1>{static_cast<std::uint16_t>(ready ? 1U : 0U)})));
  if (ready) {
    static_cast<void>(bus.expect_write(kMeasurementCommand));
  }
  result = driver.service(now_ms);
  if (!ready) {
    return result;
  }
  static_cast<void>(bus.expect_read(measurement_frame(values)));
  return driver.service(now_ms);
}

[[nodiscard]] DriverOperationResult collect_device_status(ISensorDriver& driver,
                                                          ScriptedI2cBus& bus,
                                                          const MonotonicTimeMs now_ms,
                                                          const std::uint32_t raw_status) noexcept {
  static_cast<void>(bus.expect_write(kDeviceStatusCommand));
  DriverOperationResult result = driver.service(now_ms);
  static_cast<void>(bus.expect_read(encode_words(std::array<std::uint16_t, 2>{
      static_cast<std::uint16_t>(raw_status >> 16U), static_cast<std::uint16_t>(raw_status)})));
  result = driver.service(now_ms);
  return result;
}

TEST_CASE("SPS30 provider positively identifies product and serial") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus));
  const ProbeResult probe = run_probe(provider, bus);
  ISensorDriver* const driver = provider.create(bus);
  CHECK_EQ(probe.state, ProbeState::matched);
  CHECK_EQ(probe.identity.manufacturer_serial,
           enenra::core::ManufacturerSerial::from_numeric(kSerialNumber));
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().driver_type, std::string_view{"sps30"});
  CHECK_EQ(driver->capabilities().size(), 10);
  CHECK_EQ(driver->capabilities()[1].capability, CapabilityId::pm_mass_concentration_2_5);
  CHECK_EQ(driver->capabilities()[3].capability, CapabilityId::pm_mass_concentration_10);
  CHECK_EQ(driver->capabilities()[9].capability, CapabilityId::typical_particle_size);
  CHECK_EQ(driver->capabilities()[0].freshness_ms, 3'000);
  CHECK(driver->input_descriptors().empty());
  CHECK_EQ(driver->maintenance_operations().size(), 1U);
  if (!driver->maintenance_operations().empty()) {
    CHECK_EQ(driver->maintenance_operations()[0], MaintenanceOperation::fan_cleaning);
  }
  CHECK_FALSE(driver->diagnostics().maintenance.available);
  CHECK(driver->diagnostics().device_status.supported);
  CHECK_FALSE(driver->diagnostics().device_status.available);
  CHECK_EQ(driver->diagnostics().device_status.last_read_error.status, OperationStatus::not_ready);
  CHECK_EQ(driver->maintain(MaintenanceOperation::forced_recalibration, 0),
           OperationStatus::unsupported);
}

TEST_CASE("SPS30 manual fan cleaning waits for a fresh frame without restarting warm-up") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);
  CHECK(driver->diagnostics().maintenance.available);

  CHECK_EQ(driver->maintain(MaintenanceOperation::fan_cleaning, 31'000), OperationStatus::pending);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::accepted);
  CHECK_FALSE(driver->diagnostics().maintenance.available);
  CHECK_EQ(driver->maintain(MaintenanceOperation::fan_cleaning, 31'000), OperationStatus::busy);
  CHECK(bus.expect_write(kFanCleaningCommand));
  DriverOperationResult result = driver->service(32'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 42'000);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::running);
  CHECK_EQ(driver->service(41'999).status, OperationStatus::pending);

  result = driver->service(42'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 42'000);
  result = collect_measurement(*driver, bus, 42'000);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 10U);
  if (!result.metrics.empty()) {
    CHECK_EQ(result.metrics[0].quality, MetricQuality::valid);
    CHECK_EQ(result.metrics[0].reason, QualityReason::none);
  }
  CHECK_EQ(driver->state(), DriverState::operational);
  const MaintenanceDiagnostic maintenance = driver->diagnostics().maintenance;
  CHECK_EQ(maintenance.operation, MaintenanceOperation::fan_cleaning);
  CHECK_EQ(maintenance.state, MaintenanceState::succeeded);
  CHECK_EQ(maintenance.last_result.status, OperationStatus::ok);
  CHECK_EQ(maintenance.requested_ms, 31'000);
  CHECK_EQ(maintenance.started_ms, 32'000);
  CHECK_EQ(maintenance.completed_ms, 42'000);
  CHECK_EQ(maintenance.deadline_ms, 46'000);
  CHECK(maintenance.available);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 manual fan cleaning reports command failure without blind retry") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);

  CHECK_EQ(driver->maintain(MaintenanceOperation::fan_cleaning, 31'000), OperationStatus::pending);
  CHECK(bus.expect_write(kFanCleaningCommand, IoStatus::nack, 0x5607U));
  const DriverOperationResult failed = driver->service(31'000);
  CHECK_EQ(failed.status, OperationStatus::nack);
  const MaintenanceDiagnostic maintenance = driver->diagnostics().maintenance;
  CHECK_EQ(maintenance.state, MaintenanceState::failed);
  CHECK_EQ(maintenance.last_result.status, OperationStatus::nack);
  CHECK_EQ(maintenance.last_result.context, OperationContext::maintenance);
  CHECK_EQ(maintenance.last_result.detail, 0x5607U);
  CHECK_FALSE(maintenance.available);
  CHECK_EQ(driver->state(), DriverState::operational);

  const DriverOperationResult measurement = collect_measurement(*driver, bus, 32'000);
  CHECK_EQ(measurement.status, OperationStatus::ok);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::failed);
  CHECK(driver->diagnostics().maintenance.available);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 manual fan cleaning times out into ordinary recovery") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);
  CHECK_EQ(driver->maintain(MaintenanceOperation::fan_cleaning, 45'000), OperationStatus::pending);
  CHECK(bus.expect_write(kFanCleaningCommand));
  CHECK_EQ(driver->service(45'000).status, OperationStatus::pending);
  CHECK_EQ(driver->service(55'000).status, OperationStatus::pending);

  for (const MonotonicTimeMs now_ms : {55'000U, 56'000U, 57'000U, 58'000U, 59'000U}) {
    CHECK_EQ(collect_measurement(*driver, bus, now_ms, false).status, OperationStatus::not_ready);
    CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::running);
  }
  const DriverOperationResult timed_out = collect_measurement(*driver, bus, 60'000, false);
  CHECK_EQ(timed_out.status, OperationStatus::timeout);
  CHECK_EQ(timed_out.next_action_ms, 61'000);
  CHECK_EQ(timed_out.events.size(), 1U);
  CHECK_EQ(timed_out.events[0].id, DiagnosticEventId::recovery_started);
  CHECK_EQ(timed_out.events[0].error.context, OperationContext::recovery);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::failed);
  CHECK_EQ(driver->diagnostics().maintenance.last_result.status, OperationStatus::timeout);
  CHECK_EQ(driver->diagnostics().maintenance.last_result.context, OperationContext::maintenance);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_FALSE(driver->diagnostics().maintenance.available);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 provider rejects a different product") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus, false));
  CHECK_EQ(run_probe(provider, bus).state, ProbeState::no_match);
  CHECK_EQ(provider.create(bus), nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 publishes ten metrics atomically after data-ready and gates startup") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);

  DriverOperationResult result = collect_measurement(*driver, bus, 1'000);
  CHECK_EQ(result.metrics.size(), 10);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, QualityReason::warming_up);
  CHECK_EQ(result.metrics[1].value.float32_value, 2.0F);
  CHECK_EQ(result.metrics[3].value.float32_value, 4.0F);
  CHECK_EQ(driver->state(), DriverState::initializing);

  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  result = collect_measurement(*driver, bus, 30'000);
  CHECK_EQ(result.metrics.size(), 10);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::valid);
  CHECK_EQ(result.metrics[9].value.float32_value, 0.5F);
  CHECK_EQ(driver->state(), DriverState::operational);

  for (MonotonicTimeMs now_ms = 31'000; now_ms <= 40'000; now_ms += 1'000) {
    result = collect_measurement(*driver, bus, now_ms, false);
    CHECK_EQ(result.status, OperationStatus::not_ready);
    CHECK(result.metrics.empty());
    CHECK_EQ(driver->state(), DriverState::operational);
    CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  }
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 allows the cleaning window then bounds a persistent not-ready response") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);

  DriverOperationResult result = collect_measurement(*driver, bus, 45'000, false);
  CHECK_EQ(result.status, OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);

  result = collect_measurement(*driver, bus, result.next_action_ms, false);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(result.events[0].error.context, OperationContext::measurement);
  CHECK_EQ(driver->diagnostics().last_error.context, OperationContext::readiness);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 1);
  result = collect_measurement(*driver, bus, result.next_action_ms, false);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 2);
  result = collect_measurement(*driver, bus, result.next_action_ms, false);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(result.events.size(), 2U);
  CHECK_EQ(result.events[1].id, DiagnosticEventId::recovery_started);
  CHECK_EQ(result.events[1].error.context, OperationContext::recovery);
  CHECK_EQ(driver->diagnostics().last_error.context, OperationContext::readiness);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 applies common three-error stop-start recovery") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  constexpr std::uint32_t kNativeTimeoutDetail = 0xA501U;
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout, kNativeTimeoutDetail));
  DriverOperationResult result = driver->service(1'000);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(result.events[0].error.detail, kNativeTimeoutDetail);
  CHECK_EQ(driver->diagnostics().last_error.detail, kNativeTimeoutDetail);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(2'000).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  result = driver->service(3'000);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(result.next_action_ms, 4'000);

  CHECK(bus.expect_write(kDeviceStatusCommand));
  result = driver->service(4'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 4'000);
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 2>{0, 1U << 4U})));
  result = driver->service(4'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.events.size(), 1);
  if (!result.events.empty()) {
    CHECK_EQ(result.events[0].id, DiagnosticEventId::device_fault);
    CHECK_EQ(result.events[0].error.status, OperationStatus::device_fault);
    CHECK_EQ(result.events[0].error.context, OperationContext::device_status);
    CHECK_EQ(result.events[0].error.detail, 1U << 4U);
  }
  CHECK(driver->diagnostics().device_status.supported);
  CHECK(driver->diagnostics().device_status.available);
  CHECK_EQ(driver->diagnostics().device_status.raw_status, 1U << 4U);
  CHECK_EQ(driver->diagnostics().device_status.fault_mask, 1U << 4U);
  CHECK(bus.expect_write(kStopCommand));
  result = driver->service(4'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 4'020);
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  result = driver->service(4'020);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 4'040);
  result = driver->service(4'040);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK_EQ(result.next_action_ms, 5'020);

  CHECK_EQ(collect_measurement(*driver, bus, 33'020).status, OperationStatus::ok);
  CHECK(bus.expect_write(kDeviceStatusCommand, IoStatus::nack));
  CHECK_EQ(driver->service(34'020).status, OperationStatus::pending);
  CHECK_EQ(driver->diagnostics().device_status.fault_mask, 1U << 4U);
  result = collect_measurement(*driver, bus, 34'020);
  CHECK_EQ(result.metrics.size(), 10U);
  for (const auto& metric : result.metrics) CHECK_EQ(metric.quality, MetricQuality::invalid);
  CHECK(collect_device_status(*driver, bus, 94'020, 0U).metrics.empty());
  result = collect_measurement(*driver, bus, 94'020);
  CHECK_EQ(result.metrics.size(), 10U);
  for (const auto& metric : result.metrics) CHECK_EQ(metric.quality, MetricQuality::valid);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 diagnostic-read failure is retained without replacing recovery cause") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  for (const MonotonicTimeMs now_ms : {1'000U, 2'000U, 3'000U}) {
    CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
    CHECK_EQ(driver->service(now_ms).status, OperationStatus::timeout);
  }
  CHECK(bus.expect_write(kDeviceStatusCommand, IoStatus::nack));
  const DriverOperationResult result = driver->service(4'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.events.size(), 1);
  if (!result.events.empty()) {
    CHECK_EQ(result.events[0].id, DiagnosticEventId::device_status_read_failed);
    CHECK_EQ(result.events[0].error.status, OperationStatus::nack);
    CHECK_EQ(result.events[0].error.context, OperationContext::device_status);
  }
  const DriverDiagnosticSnapshot diagnostics = driver->diagnostics();
  CHECK_EQ(diagnostics.last_error.status, OperationStatus::timeout);
  CHECK_EQ(diagnostics.last_error.context, OperationContext::measurement);
  CHECK(diagnostics.device_status.supported);
  CHECK_FALSE(diagnostics.device_status.available);
  CHECK_EQ(diagnostics.device_status.last_read_error.status, OperationStatus::nack);
  CHECK(bus.expect_write(kStopCommand));
  CHECK_EQ(driver->service(4'000).status, OperationStatus::pending);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 reports values outside guaranteed accuracy without recovery") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::operational);

  constexpr std::array<float, 10> outside_accuracy{
      1'000.0F, 1'100.0F, 2'000.0F, 3'541.34326F, 20.0F, 40.0F, 60.0F, 80.0F, 100.0F, 0.5F};
  DriverOperationResult result = collect_measurement(*driver, bus, 31'000, true, outside_accuracy);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 10);
  for (std::size_t index = 0; index < 4; ++index) {
    CHECK_EQ(result.metrics[index].quality, MetricQuality::degraded);
    CHECK_EQ(result.metrics[index].reason, QualityReason::accuracy_not_guaranteed);
    CHECK_EQ(result.metrics[index].value.float32_value, outside_accuracy[index]);
  }
  CHECK_EQ(result.metrics[4].quality, MetricQuality::valid);
  CHECK_EQ(result.metrics[9].quality, MetricQuality::valid);
  CHECK_EQ(result.events.size(), 2);
  CHECK_EQ(result.events[1].id, DiagnosticEventId::measurement_accuracy_not_guaranteed);
  CHECK_EQ(result.events[1].error.status, OperationStatus::accuracy_not_guaranteed);
  CHECK_EQ(result.events[1].error.context, OperationContext::measurement);
  CHECK_EQ(result.events[1].error.detail, 0);
  CHECK_EQ(result.events[1].event_detail, std::bit_cast<std::uint32_t>(1'000.0F));
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  CHECK_EQ(driver->diagnostics().last_error.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::operational);

  result = collect_measurement(*driver, bus, 32'000, true, outside_accuracy);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(result.events.size(), 1);
  CHECK_EQ(driver->state(), DriverState::operational);

  CHECK_EQ(collect_measurement(*driver, bus, 33'000).status, OperationStatus::ok);
  result = collect_measurement(*driver, bus, 34'000, true, outside_accuracy);
  CHECK_EQ(result.events.size(), 2);
  CHECK_EQ(result.events[1].id, DiagnosticEventId::measurement_accuracy_not_guaranteed);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 checks FAN before releasing a frame across the warm-up boundary") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  auto* driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) return;
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(5'000).status, OperationStatus::ok);

  CHECK(bus.expect_write(kReadyCommand));
  CHECK_EQ(driver->service(34'999).status, OperationStatus::pending);
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{1U})));
  CHECK(bus.expect_write(kMeasurementCommand));
  CHECK_EQ(driver->service(35'000).status, OperationStatus::pending);
  CHECK(bus.expect_read(measurement_frame(kValues)));
  const auto warming = driver->service(35'001);
  CHECK_EQ(warming.metrics.size(), 10U);
  for (const auto& metric : warming.metrics) CHECK_EQ(metric.reason, QualityReason::warming_up);
  CHECK_EQ(driver->state(), DriverState::initializing);

  const auto fault = collect_device_status(*driver, bus, 36'001, 1U << 4U);
  CHECK_EQ(fault.metrics.size(), 10U);
  for (const auto& metric : fault.metrics) CHECK_EQ(metric.quality, MetricQuality::invalid);
  const auto frame = collect_measurement(*driver, bus, 36'001);
  CHECK_EQ(frame.metrics.size(), 10U);
  for (const auto& metric : frame.metrics) CHECK_EQ(metric.quality, MetricQuality::invalid);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 reads non-clearing hardware status every sixty seconds") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);

  CHECK_EQ(collect_measurement(*driver, bus, 89'000).status, OperationStatus::ok);
  DriverOperationResult result = collect_device_status(*driver, bus, 90'000, 0U);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK(result.events.empty());
  const DriverDiagnosticSnapshot status = driver->diagnostics();
  CHECK(status.device_status.supported);
  CHECK(status.device_status.available);
  CHECK_EQ(status.device_status.checked_ms, 90'000U);
  CHECK_EQ(status.device_status.last_read_error.status, OperationStatus::ok);
  CHECK_EQ(status.device_status.raw_status, 0U);
  CHECK_EQ(status.device_status.fault_mask, 0U);
  CHECK_EQ(status.acquisition_error_count, 0U);
  CHECK_EQ(status.consecutive_errors, 0U);
  CHECK_EQ(driver->state(), DriverState::operational);

  result = collect_measurement(*driver, bus, 90'000);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 10U);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 reports changed and post-clear recurring hardware faults once") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);

  constexpr std::uint32_t kSpeedFault = 1U << 21U;
  DriverOperationResult result = collect_device_status(*driver, bus, 90'000, kSpeedFault);
  CHECK_EQ(result.events.size(), 1U);
  CHECK_EQ(result.events[0].id, DiagnosticEventId::device_fault);
  CHECK_EQ(result.events[0].error.detail, kSpeedFault);
  CHECK_EQ(collect_measurement(*driver, bus, 90'000).status, OperationStatus::ok);

  result = collect_device_status(*driver, bus, 150'000, kSpeedFault);
  CHECK(result.events.empty());
  CHECK_EQ(collect_measurement(*driver, bus, 150'000).status, OperationStatus::ok);

  result = collect_device_status(*driver, bus, 210'000, 0U);
  CHECK(result.events.empty());
  CHECK_EQ(collect_measurement(*driver, bus, 210'000).status, OperationStatus::ok);

  result = collect_device_status(*driver, bus, 270'000, kSpeedFault);
  CHECK_EQ(result.events.size(), 1U);
  CHECK_EQ(result.events[0].id, DiagnosticEventId::device_fault);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 0U);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 faults limit current and subsequent frames until a successful clear reading") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  auto* driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) return;
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 89'000).status, OperationStatus::ok);
  const auto check = [](const DriverOperationResult& result, MetricQuality quality) {
    CHECK_EQ(result.metrics.size(), 10U);
    for (const auto& metric : result.metrics) CHECK_EQ(metric.quality, quality);
  };
  check(collect_device_status(*driver, bus, 90'000, 1U << 21U), MetricQuality::degraded);
  check(collect_measurement(*driver, bus, 90'000), MetricQuality::degraded);
  check(collect_device_status(*driver, bus, 150'000, 1U << 5U), MetricQuality::invalid);
  check(collect_measurement(*driver, bus, 150'000), MetricQuality::invalid);
  CHECK(bus.expect_write(kDeviceStatusCommand));
  static_cast<void>(driver->service(210'000));
  CHECK(bus.expect_read(std::array<std::uint8_t, 6>{}));
  CHECK(driver->service(210'000).metrics.empty());
  CHECK_FALSE(driver->diagnostics().device_status.available);
  CHECK_EQ(driver->diagnostics().device_status.fault_mask, 1U << 5U);
  check(collect_measurement(*driver, bus, 210'000), MetricQuality::invalid);
  check(collect_device_status(*driver, bus, 270'000, (1U << 4U) | (1U << 21U)),
        MetricQuality::invalid);
  check(collect_measurement(*driver, bus, 270'000), MetricQuality::invalid);
  CHECK(collect_device_status(*driver, bus, 330'000, 0U).metrics.empty());
  check(collect_measurement(*driver, bus, 330'000), MetricQuality::valid);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 background status-read failures do not enter acquisition lifecycle") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(collect_device_status(*driver, bus, 30'000, 0U).status, OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 30'000).status, OperationStatus::ok);

  CHECK(bus.expect_write(kDeviceStatusCommand, IoStatus::nack, 0xD206U));
  DriverOperationResult result = driver->service(90'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.events.size(), 1U);
  CHECK_EQ(result.events[0].id, DiagnosticEventId::device_status_read_failed);
  CHECK_EQ(result.events[0].error.detail, 0xD206U);
  CHECK_EQ(collect_measurement(*driver, bus, 90'000).status, OperationStatus::ok);

  CHECK(bus.expect_write(kDeviceStatusCommand, IoStatus::nack));
  result = driver->service(150'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK(result.events.empty());
  CHECK_EQ(collect_measurement(*driver, bus, 150'000).status, OperationStatus::ok);

  result = collect_device_status(*driver, bus, 210'000, 0U);
  CHECK(result.events.empty());
  CHECK_EQ(collect_measurement(*driver, bus, 210'000).status, OperationStatus::ok);

  CHECK(bus.expect_write(kDeviceStatusCommand, IoStatus::nack));
  result = driver->service(270'000);
  CHECK_EQ(result.events.size(), 1U);
  const DriverDiagnosticSnapshot status = driver->diagnostics();
  CHECK_EQ(status.acquisition_error_count, 0U);
  CHECK_EQ(status.consecutive_errors, 0U);
  CHECK_EQ(status.last_error.status, OperationStatus::ok);
  CHECK_FALSE(status.device_status.available);
  CHECK_EQ(status.device_status.last_read_error.status, OperationStatus::nack);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 hard validation errors remain consecutive across ready responses") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  std::array<float, 10> invalid_values = kValues;
  invalid_values[0] = -0.1F;
  for (const MonotonicTimeMs now_ms : {1'000U, 2'000U, 3'000U}) {
    const DriverOperationResult result =
        collect_measurement(*driver, bus, now_ms, true, invalid_values);
    CHECK_EQ(result.status, OperationStatus::measurement_below_range);
    CHECK_EQ(result.events[0].id, DiagnosticEventId::measurement_rejected);
    CHECK_EQ(result.events[0].error.status, OperationStatus::measurement_below_range);
    CHECK_EQ(result.events[0].error.context, OperationContext::measurement);
    CHECK_EQ(result.events[0].error.detail, 0);
    CHECK_EQ(result.events[0].event_detail, std::bit_cast<std::uint32_t>(-0.1F));
  }
  CHECK_EQ(driver->diagnostics().consecutive_errors, 3);
  CHECK_EQ(driver->diagnostics().last_error.status, OperationStatus::measurement_below_range);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 shutdown stops measurement and provider registers statically") {
  enenra::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK(bus.expect_write(kStopCommand));
  CHECK_EQ(driver->shutdown(1).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::unavailable);
  CHECK(bus.consumed());
  CHECK(bus.matched());

  SensorProviderRegistry registry;
  CHECK_EQ(enenra::sensors::register_sps30_provider(registry), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.providers().size(), 1);
}

}  // namespace
