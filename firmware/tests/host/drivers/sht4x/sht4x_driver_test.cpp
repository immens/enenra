#include "sht4x_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/sensors/sensirion_i2c.h"

namespace {

class ScriptedBus final : public enenra::core::II2cBus {
 public:
  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    enenra::core::IoStatus status{enenra::core::IoStatus::ok};
    std::uint32_t detail{};
    std::uint8_t address{};
    std::uint8_t command{};
    std::array<std::uint8_t, 6> response{};
  };

  [[nodiscard]] bool expect_write(const std::uint8_t address, const std::uint8_t command,
                                  const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                  const std::uint32_t detail = 0) {
    return steps_.push_back({.kind = Kind::write,
                             .status = status,
                             .detail = detail,
                             .address = address,
                             .command = command});
  }

  [[nodiscard]] bool expect_read(const std::uint8_t address,
                                 const std::array<std::uint8_t, 6>& response,
                                 const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                 const std::uint32_t detail = 0) {
    return steps_.push_back({.kind = Kind::read,
                             .status = status,
                             .detail = detail,
                             .address = address,
                             .response = response});
  }

  [[nodiscard]] enenra::core::IoResult write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write || step.address != address || bytes.size() != 1U ||
        bytes[0] != step.command) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    return {step.status, step.detail, enenra::core::IoOperation::write};
  }

  [[nodiscard]] enenra::core::IoResult read(const std::uint8_t address,
                                            const std::span<std::uint8_t> bytes) noexcept override {
    if (next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::read || step.address != address ||
        bytes.size() != step.response.size()) {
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
  enenra::core::BoundedVector<Step, 64> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] std::array<std::uint8_t, 6> frame(const std::uint16_t first,
                                                const std::uint16_t second) {
  const auto first_word = enenra::sensors::sensirion::encode_word(first);
  const auto second_word = enenra::sensors::sensirion::encode_word(second);
  return {first_word[0],  first_word[1],  first_word[2],
          second_word[0], second_word[1], second_word[2]};
}

constexpr std::uint32_t kSerial = 0x1234ABCDU;

[[nodiscard]] enenra::core::ISensorDriver* identify(enenra::sensors::Sht4xProvider& provider,
                                                    ScriptedBus& bus,
                                                    const std::uint8_t address = 0x44) {
  if (!bus.expect_write(address, 0x89) || !bus.expect_read(address, frame(0x1234, 0xABCD))) {
    return nullptr;
  }
  auto result = provider.begin_probe({0, address}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  result = provider.step_probe(bus, result.next_action_ms);
  return result.state == enenra::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

[[nodiscard]] enenra::core::DriverOperationResult measure(enenra::core::ISensorDriver& driver,
                                                          ScriptedBus& bus,
                                                          const std::uint16_t temperature = 26'214,
                                                          const std::uint16_t humidity = 29'360) {
  CHECK(bus.expect_write(0x44, 0xFD));
  CHECK(bus.expect_read(0x44, frame(temperature, humidity)));
  enenra::core::DriverOperationResult result = driver.service(driver.start(0).next_action_ms);
  return driver.service(result.next_action_ms);
}

}  // namespace

TEST_CASE("SHT4x provider requires a CRC-valid non-zero family serial") {
  enenra::sensors::Sht4xProvider provider;
  ScriptedBus bus;
  CHECK_EQ(provider.endpoints().size(), 3U);
  enenra::core::ISensorDriver* const driver = identify(provider, bus);
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().driver_type, std::string_view{"sht4x"});
  CHECK_EQ(driver->identity().model, "SHT4x");
  CHECK_EQ(driver->identity().manufacturer_serial.numeric_value, kSerial);
  CHECK_EQ(driver->identity().instance_id, kSerial);
  CHECK_EQ(driver->capabilities().size(), 2U);
  CHECK_EQ(driver->capabilities()[0].source_id, "sht4x.temperature");
  CHECK_EQ(driver->capabilities()[1].source_id, "sht4x.relative_humidity");
  CHECK(driver->input_descriptors().empty());
  CHECK(driver->input_diagnostics().empty());
  CHECK(driver->maintenance_operations().empty());

  for (const std::uint8_t address : {std::uint8_t{0x45}, std::uint8_t{0x46}}) {
    enenra::sensors::Sht4xProvider alternate_provider;
    ScriptedBus alternate_bus;
    const enenra::core::ISensorDriver* const alternate =
        identify(alternate_provider, alternate_bus, address);
    CHECK_NE(alternate, nullptr);
    if (alternate == nullptr) {
      continue;
    }
    CHECK_EQ(alternate->identity().model, "SHT4x");
    CHECK_EQ(alternate->identity().address, address);
    CHECK(alternate_bus.consumed());
    CHECK(alternate_bus.matched());
  }

  enenra::sensors::Sht4xProvider invalid_provider;
  ScriptedBus invalid_bus;
  auto invalid = invalid_provider.begin_probe({0, 0x47}, 0);
  CHECK_EQ(invalid.state, enenra::core::ProbeState::no_match);
  CHECK_EQ(invalid_provider.create(invalid_bus), nullptr);

  enenra::sensors::Sht4xProvider zero_provider;
  ScriptedBus zero_bus;
  CHECK(zero_bus.expect_write(0x44, 0x89));
  CHECK(zero_bus.expect_read(0x44, frame(0, 0)));
  auto zero = zero_provider.begin_probe({0, 0x44}, 0);
  zero = zero_provider.step_probe(zero_bus, zero.next_action_ms);
  zero = zero_provider.step_probe(zero_bus, zero.next_action_ms);
  CHECK_EQ(zero.state, enenra::core::ProbeState::no_match);
}

TEST_CASE("SHT4x driver emits one atomic high-precision temperature and humidity observation") {
  enenra::sensors::Sht4xProvider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  const auto result = measure(*driver, bus);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 2U);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK_EQ(driver->timing_profile().readiness_poll_ms, 11U);
  CHECK_EQ(driver->timing_profile().expected_update_ms, 2'000U);
  CHECK_EQ(driver->timing_profile().warmup_ms, 0U);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (result.metrics.size() != 2U) {
    return;
  }
  CHECK_EQ(result.metrics[0].capability, enenra::core::CapabilityId::temperature);
  CHECK_EQ(result.metrics[1].capability, enenra::core::CapabilityId::relative_humidity);
  CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::valid);
  CHECK_EQ(result.metrics[1].quality, enenra::core::MetricQuality::valid);
  CHECK_EQ(result.metrics[0].provenance.source_instance_id, kSerial);
}

TEST_CASE("SHT4x driver keeps cropped and outside-specified values usable but degraded") {
  enenra::sensors::Sht4xProvider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  const auto result = measure(*driver, bus, 0, 0);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 2U);
  if (result.metrics.size() != 2U) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, enenra::core::QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(result.metrics[1].quality, enenra::core::MetricQuality::degraded);
  CHECK_EQ(result.metrics[1].value.float32_value, 0.0F);
  CHECK_EQ(result.events.size(), 2U);
  CHECK_EQ(result.events[1].id,
           enenra::core::DiagnosticEventId::measurement_accuracy_not_guaranteed);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 0U);
}

TEST_CASE("SHT4x driver retains typed read failure and recovers through reset and serial check") {
  enenra::sensors::Sht4xProvider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  auto result = measure(*driver, bus);
  constexpr std::uint32_t kNativeDetail = 0xA5U;
  for (std::size_t error_index = 0; error_index < 3U; ++error_index) {
    CHECK(bus.expect_write(0x44, 0xFD));
    CHECK(bus.expect_read(0x44, {}, enenra::core::IoStatus::nack,
                          error_index == 0U ? kNativeDetail : 0U));
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    if (error_index == 0U) {
      CHECK_EQ(result.events[0].error.operation, enenra::core::IoOperation::read);
      CHECK_EQ(result.events[0].error.detail, kNativeDetail);
    }
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 3U);

  CHECK(bus.expect_write(0x44, 0x94));
  CHECK(bus.expect_write(0x44, 0x89));
  CHECK(bus.expect_read(0x44, frame(0x1234, 0xABCD)));
  CHECK(bus.expect_write(0x44, 0xFD));
  CHECK(bus.expect_read(0x44, frame(26'214, 29'360)));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0U);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SHT4x rejects unsupported inputs and maintenance without bus commands") {
  enenra::sensors::Sht4xProvider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  const auto input = driver->update_input({}, 0);
  CHECK_EQ(input.status, enenra::core::OperationStatus::unsupported);
  CHECK_EQ(input.state, enenra::core::DriverInputState::rejected);
  CHECK_EQ(driver->maintain(enenra::core::MaintenanceOperation::fan_cleaning, 0),
           enenra::core::OperationStatus::unsupported);
  const auto result = driver->shutdown(10);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(driver->state(), enenra::core::DriverState::unavailable);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}
