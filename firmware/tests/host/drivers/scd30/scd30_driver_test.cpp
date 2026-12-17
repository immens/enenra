#include "scd30_driver.h"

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
constexpr std::uint16_t kIntervalCommand = 0x4600;
constexpr std::uint16_t kFirmwareCommand = 0xD100;
constexpr std::uint16_t kResetCommand = 0xD304;
constexpr std::uint16_t kSerialCommand = 0xD033;
constexpr std::array<char, 32> kSerialText{'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A',
                                           'B', 'C', 'D', 'E', 'F', '0', '1', '2', '3', '4', '5',
                                           '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
constexpr std::string_view kSerial{kSerialText.data(), kSerialText.size()};

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
    frame[index * 3] = encoded[0];
    frame[(index * 3) + 1] = encoded[1];
    frame[(index * 3) + 2] = encoded[2];
  }
  return frame;
}

template <std::size_t Size>
[[nodiscard]] auto encode_text(const std::array<char, Size>& text) noexcept {
  static_assert(Size % 2 == 0);
  std::array<std::uint16_t, Size / 2> words{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    words[index] = static_cast<std::uint16_t>(static_cast<std::uint8_t>(text[index * 2])) << 8U |
                   static_cast<std::uint8_t>(text[(index * 2) + 1]);
  }
  return encode_words(words);
}

[[nodiscard]] std::array<std::uint8_t, 18> measurement_frame(
    const float co2 = 800.5F, const float temperature = 23.25F,
    const float humidity = 45.5F) noexcept {
  const std::array<float, 3> values{co2, temperature, humidity};
  std::array<std::uint16_t, 6> words{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(values[index]);
    words[index * 2] = static_cast<std::uint16_t>(bits >> 16U);
    words[(index * 2) + 1] = static_cast<std::uint16_t>(bits);
  }
  return encode_words(words);
}

class ScriptedI2cBus final : public II2cBus {
 public:
  enenra::core::MonotonicTimeMs transfer_ms{};
  enenra::core::MonotonicTimeMs completed_ms(
      enenra::core::MonotonicTimeMs dispatch_ms) const noexcept override {
    return enenra::core::monotonic_deadline_after(dispatch_ms, transfer_ms);
  }

  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    IoStatus status{IoStatus::ok};
    std::uint32_t detail{};
    std::array<std::uint8_t, 48> bytes{};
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
    if (bytes.size() > step.bytes.size()) {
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
    static_assert(Size <= Step{}.bytes.size());
    Step step{.kind = Kind::read, .status = status, .detail = detail, .size = bytes.size()};
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] IoResult write(const std::uint8_t address,
                               const std::span<const std::uint8_t> bytes) noexcept override {
    return consume_write(address, bytes);
  }

  [[nodiscard]] IoResult read(const std::uint8_t address,
                              const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x61 || next_ >= steps_.size()) {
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
    repeated_start_used_ = true;
    matched_ = false;
    return IoStatus::bus_error;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }
  [[nodiscard]] bool repeated_start_used() const noexcept { return repeated_start_used_; }

 private:
  [[nodiscard]] IoResult consume_write(const std::uint8_t address,
                                       const std::span<const std::uint8_t> bytes) noexcept {
    if (address != 0x61 || next_ >= steps_.size()) {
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
    return {step.status, step.detail, IoOperation::write};
  }

  BoundedVector<Step, 96> steps_{};
  std::size_t next_{};
  bool matched_{true};
  bool repeated_start_used_{};
};

[[nodiscard]] bool append_identity(ScriptedI2cBus& bus,
                                   const std::uint16_t firmware = 0x032A) noexcept {
  return bus.expect_write(kFirmwareCommand) &&
         bus.expect_read(encode_words(std::array<std::uint16_t, 1>{firmware})) &&
         (firmware == 0U ||
          (bus.expect_write(kSerialCommand) && bus.expect_read(encode_text(kSerialText))));
}

[[nodiscard]] ProbeResult run_probe(enenra::sensors::Scd30Provider& provider,
                                    ScriptedI2cBus& bus) noexcept {
  ProbeResult result = provider.begin_probe({0, 0x61}, 0);
  for (std::size_t step = 0; step < 8 && result.state == ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] ISensorDriver* identified_driver(enenra::sensors::Scd30Provider& provider,
                                               ScriptedI2cBus& bus) noexcept {
  if (!append_identity(bus) || run_probe(provider, bus).state != ProbeState::matched) {
    return nullptr;
  }
  return provider.create(bus);
}

[[nodiscard]] DriverOperationResult start_driver(ISensorDriver& driver, ScriptedI2cBus& bus,
                                                 const std::uint16_t interval = 2) noexcept {
  static_cast<void>(bus.expect_write(kIntervalCommand));
  DriverOperationResult result = driver.start(0);
  static_cast<void>(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{interval})));
  if (interval == 2U) {
    static_cast<void>(
        bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0})));
  }
  result = driver.service(10);
  if (interval == 2U) {
    CHECK(bus.expect_write(0x5306));
    CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{0})));
    result = driver.service(result.next_action_ms);
    result = driver.service(result.next_action_ms);
    CHECK(driver.diagnostics().automatic_calibration.available);
    CHECK_FALSE(driver.diagnostics().automatic_calibration.enabled);
  }
  return result;
}

[[nodiscard]] DriverOperationResult collect_measurement(ISensorDriver& driver, ScriptedI2cBus& bus,
                                                        const MonotonicTimeMs now_ms,
                                                        const bool ready = true,
                                                        const float co2 = 800.5F) noexcept {
  static_cast<void>(bus.expect_write(kReadyCommand));
  DriverOperationResult result = driver.service(now_ms);
  static_cast<void>(bus.expect_read(
      encode_words(std::array<std::uint16_t, 1>{static_cast<std::uint16_t>(ready ? 1U : 0U)})));
  if (ready) {
    static_cast<void>(bus.expect_write(kMeasurementCommand));
  }
  result = driver.service(now_ms + 10);
  if (!ready) {
    return result;
  }
  static_cast<void>(bus.expect_read(measurement_frame(co2)));
  return driver.service(now_ms + 20);
}

[[nodiscard]] Metric canonical_pressure(const float pressure_hpa,
                                        const MonotonicTimeMs timestamp_ms) noexcept {
  return {
      .capability = CapabilityId::atmospheric_pressure,
      .value = MetricValue::from_float(pressure_hpa),
      .timestamp_ms = timestamp_ms,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .kind = MetricKind::canonical,
      .provenance = {"test", 0xB07658, capability_bit(CapabilityId::atmospheric_pressure)},
      .has_value = true,
  };
}

TEST_CASE("Scd30 probe waits after command completion") {
  ScriptedI2cBus bus;
  bus.transfer_ms = 3U;
  CHECK(append_identity(bus));
  enenra::sensors::Scd30Provider provider;
  auto result = provider.begin_probe({0, 0x61}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  CHECK_EQ(result.next_action_ms, 13U);
  CHECK_EQ(provider.step_probe(bus, 12U).next_action_ms, 13U);
}

TEST_CASE("SCD30 provider preserves complete text serial and firmware evidence") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus));
  const ProbeResult probe = run_probe(provider, bus);
  ISensorDriver* const driver = provider.create(bus);
  CHECK_EQ(probe.state, ProbeState::matched);
  CHECK_EQ(probe.identity.manufacturer_serial.format, ManufacturerSerialFormat::text);
  CHECK_EQ(probe.identity.manufacturer_serial.text_view(), kSerial);
  CHECK_EQ(probe.identity.firmware_version.major, 3);
  CHECK_EQ(probe.identity.firmware_version.minor, 42);
  CHECK(probe.identity.firmware_version.available);
  CHECK_NE(probe.identity.instance_id, 0);
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  CHECK_FALSE(bus.repeated_start_used());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().manufacturer_serial.text_view(), kSerial);
  CHECK_EQ(driver->capabilities().size(), 3);
  CHECK_EQ(driver->capabilities()[0].source_id, "scd30.carbon_dioxide");
  CHECK_EQ(driver->capabilities()[1].source_id, "scd30.temperature");
  CHECK_EQ(driver->capabilities()[2].source_id, "scd30.relative_humidity");
  CHECK_EQ(driver->capabilities()[0].freshness_ms, 6'000);
  CHECK_EQ(driver->input_descriptors().size(), 1);
  if (driver->input_descriptors().empty()) {
    return;
  }
  CHECK_EQ(driver->input_descriptors()[0].minimum_value, 700.0F);
  CHECK_EQ(driver->input_descriptors()[0].maximum_value, 1'400.0F);
  CHECK_EQ(driver->maintenance_operations().size(), 2);
}

TEST_CASE("SCD30 provider reports malformed firmware evidence specifically") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus, 0));
  const ProbeResult probe = run_probe(provider, bus);
  CHECK_EQ(probe.state, ProbeState::failed);
  CHECK_EQ(probe.status, OperationStatus::malformed_response);
  CHECK_EQ(provider.create(bus), nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD30 requires the existing two-second interval without writing it") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  const DriverOperationResult result = start_driver(*driver, bus, 5);
  CHECK_EQ(result.status, OperationStatus::configuration_mismatch);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(result.next_action_ms, 1'010);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  CHECK_FALSE(bus.repeated_start_used());
}

TEST_CASE("SCD30 publishes one atomic frame after readiness and the warm-up gate") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);

  DriverOperationResult result = collect_measurement(*driver, bus, 1'010);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, QualityReason::warming_up);
  CHECK_EQ(result.metrics[0].value.float32_value, 800.5F);
  CHECK_EQ(result.metrics[1].value.float32_value, 23.25F);
  CHECK_EQ(result.metrics[2].value.float32_value, 45.5F);
  CHECK_EQ(driver->state(), DriverState::initializing);

  result = collect_measurement(*driver, bus, 120'000);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, MetricQuality::valid);
  CHECK_EQ(driver->state(), DriverState::operational);

  result = collect_measurement(*driver, bus, 121'020, false);
  CHECK_EQ(result.status, OperationStatus::not_ready);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  CHECK_FALSE(bus.repeated_start_used());
}

TEST_CASE("SCD30 rejects a complete out-of-domain frame without partial publication") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);
  const DriverOperationResult result = collect_measurement(*driver, bus, 1'010, true, 40'001.0F);
  CHECK_EQ(result.status, OperationStatus::invalid_measurement);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().consecutive_errors, 1);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD30 retains supported CO2 values outside its guaranteed accuracy range") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);

  DriverOperationResult result = collect_measurement(*driver, bus, 1'010, true, 0.0F);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].reason, QualityReason::warming_up);
  CHECK_EQ(result.events.size(), 1);

  result = collect_measurement(*driver, bus, 120'000, true, 0.0F);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(result.metrics[0].value.float32_value, 0.0F);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(result.metrics[1].quality, MetricQuality::valid);
  CHECK_EQ(result.metrics[2].quality, MetricQuality::valid);
  CHECK_EQ(result.events.size(), 2);
  if (result.events.size() != 2) {
    return;
  }
  CHECK_EQ(result.events[1].id, DiagnosticEventId::measurement_accuracy_not_guaranteed);

  result = collect_measurement(*driver, bus, 122'020, true, 399.0F);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].value.float32_value, 399.0F);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(result.events.size(), 1);

  result = collect_measurement(*driver, bus, 124'040, true, 400.0F);
  CHECK_EQ(result.metrics.size(), 3);
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, MetricQuality::valid);
  CHECK_EQ(result.metrics[0].reason, QualityReason::none);
  CHECK_EQ(driver->state(), DriverState::operational);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD30 applies rounded canonical pressure only at a compatible boundary") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);

  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 1'001})));
  const DriverInputUpdate update{
      .capability = CapabilityId::atmospheric_pressure,
      .state = DriverInputState::pending,
      .metric = canonical_pressure(1'000.6F, 1'000),
  };
  const DriverInputResult applied = driver->update_input(update, 1'000);
  CHECK_EQ(applied.status, OperationStatus::ok);
  CHECK_EQ(applied.application, DriverInputApplication::applied);
  CHECK_EQ(applied.next_action_ms, 1'010);
  CHECK_EQ(driver->input_diagnostics().size(), 1);
  if (driver->input_diagnostics().empty()) {
    return;
  }
  CHECK_EQ(driver->input_diagnostics()[0].state, DriverInputState::active);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_provenance.source_instance_id, 0xB07658);
  CHECK_EQ(driver->input_diagnostics()[0].last_application, DriverInputApplication::applied);

  DriverInputUpdate invalid = update;
  invalid.metric = canonical_pressure(1'401.0F, 1'000);
  CHECK_EQ(driver->update_input(invalid, 1'000).status, OperationStatus::invalid_argument);
  CHECK_EQ(driver->input_diagnostics()[0].state, DriverInputState::rejected);

  constexpr std::uint32_t kInputTimeoutDetail = 0xA300U;
  const DriverInputResult unchanged = driver->update_input(update, 2'000);
  CHECK_EQ(unchanged.status, OperationStatus::ok);
  CHECK_EQ(unchanged.application, DriverInputApplication::unchanged);
  CHECK_EQ(driver->input_diagnostics()[0].last_applied_ms, 1'000);

  CHECK(bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 1'002}),
                             IoStatus::timeout, kInputTimeoutDetail));
  DriverInputUpdate changed = update;
  changed.metric = canonical_pressure(1'002.0F, 2'001);
  CHECK_EQ(driver->update_input(changed, 2'001).status, OperationStatus::timeout);
  CHECK_EQ(driver->input_diagnostics()[0].state, DriverInputState::apply_failed);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.context, OperationContext::runtime_input);
  CHECK_EQ(driver->input_diagnostics()[0].last_result.detail, kInputTimeoutDetail);
  CHECK_EQ(driver->input_diagnostics()[0].last_application, DriverInputApplication::none);

  CHECK(
      bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 1'300})));
  changed.metric = canonical_pressure(1'300.0F, 2'002);
  CHECK_EQ(driver->update_input(changed, 2'002).application, DriverInputApplication::applied);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD30 bounds a persistent not-ready response and enters recovery") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);
  CHECK_EQ(collect_measurement(*driver, bus, 1'010).status, OperationStatus::ok);

  DriverOperationResult result = collect_measurement(*driver, bus, 7'020, false);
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

TEST_CASE("SCD30 uses common three-error soft-reset recovery") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);

  constexpr std::uint32_t kNativeTimeoutDetail = 0xA504U;
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout, kNativeTimeoutDetail));
  DriverOperationResult result = driver->service(1'010);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(result.events[0].error.detail, kNativeTimeoutDetail);
  CHECK_EQ(driver->diagnostics().last_error.detail, kNativeTimeoutDetail);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(2'010).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  result = driver->service(3'010);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(result.next_action_ms, 4'010);

  CHECK(bus.expect_write(kResetCommand));
  result = driver->service(4'010);
  CHECK_EQ(result.next_action_ms, 6'010);
  result = driver->service(6'010);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK(bus.expect_write(kIntervalCommand));
  result = driver->service(6'010);
  CHECK_EQ(result.next_action_ms, 6'020);
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{2})));
  result = driver->service(6'020);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK(bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0})));
  result = driver->service(6'020);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK(bus.expect_write(0x5306));
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{0})));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.next_action_ms, 7'020);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SCD30 revalidates complete identity after the failed-state delay") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);

  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(1'010).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(2'010).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(3'010).next_action_ms, 4'010);

  CHECK(bus.expect_write(kResetCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(4'010).next_action_ms, 9'010);
  CHECK(bus.expect_write(kResetCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(9'010).next_action_ms, 39'010);
  CHECK(bus.expect_write(kResetCommand, IoStatus::timeout));
  DriverOperationResult result = driver->service(39'010);
  CHECK_EQ(driver->state(), DriverState::failed);
  CHECK_EQ(result.next_action_ms, 339'010);

  CHECK(bus.expect_write(kResetCommand));
  result = driver->service(339'010);
  CHECK_EQ(result.next_action_ms, 341'010);
  CHECK_EQ(driver->service(341'010).status, OperationStatus::pending);

  CHECK(bus.expect_write(kFirmwareCommand));
  result = driver->service(341'010);
  CHECK_EQ(result.next_action_ms, 341'020);
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{0x032A})));
  CHECK_EQ(driver->service(341'020).status, OperationStatus::pending);

  CHECK(bus.expect_write(kSerialCommand));
  CHECK_EQ(driver->service(341'020).status, OperationStatus::pending);
  CHECK(bus.expect_read(encode_text(kSerialText)));
  CHECK_EQ(driver->service(341'030).status, OperationStatus::pending);

  CHECK(bus.expect_write(kIntervalCommand));
  CHECK_EQ(driver->service(341'030).status, OperationStatus::pending);
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{2})));
  CHECK_EQ(driver->service(341'040).status, OperationStatus::pending);
  CHECK(bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({kStartCommand, 0})));
  result = driver->service(341'040);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK(bus.expect_write(0x5306));
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{1})));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK(driver->diagnostics().automatic_calibration.enabled);
  CHECK_EQ(result.next_action_ms, 342'040);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  CHECK_FALSE(bus.repeated_start_used());
}

TEST_CASE("SCD30 shutdown and static registration satisfy the common contract") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);
  CHECK(bus.expect_write(kStopCommand));
  CHECK_EQ(driver->shutdown(20).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::unavailable);
  CHECK_EQ(driver->maintain(MaintenanceOperation::forced_recalibration, 20),
           OperationStatus::not_ready);
  CHECK(bus.consumed());
  CHECK(bus.matched());

  SensorProviderRegistry registry;
  CHECK_EQ(enenra::sensors::register_scd30_provider(registry), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.providers().size(), 1);
}

TEST_CASE(
    "MAINT-012 SCD30 prepares with live acquisition and completes FRC only after a new sample") {
  enenra::sensors::Scd30Provider provider;
  ScriptedI2cBus bus;
  auto* driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(start_driver(*driver, bus).status, OperationStatus::ok);
  CHECK_EQ(collect_measurement(*driver, bus, 120'000).status, OperationStatus::ok);
  CHECK_EQ(driver->maintain(MaintenanceOperation::forced_recalibration, 120'100, {480, true}),
           OperationStatus::pending);
  CHECK_EQ(collect_measurement(*driver, bus, 121'020).status, OperationStatus::ok);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::accepted);
  CHECK_FALSE(driver->diagnostics().maintenance.available);
  CHECK(bus.expect_raw_write(enenra::sensors::sensirion::command_with_word({0x5204, 480})));
  CHECK(bus.expect_write(0x5204));
  CHECK(bus.expect_read(encode_words(std::array<std::uint16_t, 1>{480})));
  DriverOperationResult result{.next_action_ms = 240'100};
  for (unsigned step = 0; step < 8; ++step) {
    result = driver->service(result.next_action_ms);
    if (result.status != OperationStatus::pending) {
      break;
    }
  }
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::running);
  CHECK_FALSE(driver->diagnostics().maintenance.outcome_uncertain);
  CHECK(bus.consumed());
  CHECK_EQ(collect_measurement(*driver, bus, result.next_action_ms).status, OperationStatus::ok);
  CHECK_EQ(driver->diagnostics().maintenance.state, MaintenanceState::succeeded);
  CHECK(driver->diagnostics().maintenance.available);
  CHECK(bus.matched());
}

}  // namespace
