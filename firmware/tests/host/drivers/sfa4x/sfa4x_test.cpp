#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/sensors/sensirion_i2c.h"
#include "sfa4x_driver.h"
#include "sfa4x_protocol.h"

namespace {

using enenra::core::IoStatus;
using enenra::core::OperationStatus;

template <std::size_t Count>
[[nodiscard]] std::array<std::uint8_t, Count * 3U> frame(
    const std::array<std::uint16_t, Count>& words) {
  std::array<std::uint8_t, Count * 3U> result{};
  for (std::size_t index = 0; index < Count; ++index) {
    const auto encoded = enenra::sensors::sensirion::encode_word(words[index]);
    for (std::size_t byte = 0; byte < 3; ++byte) {
      result[index * 3U + byte] = encoded[byte];
    }
  }
  return result;
}

class ScriptedBus final : public enenra::core::II2cBus {
 public:
  struct Step {
    bool read{};
    std::uint16_t command{};
    IoStatus status{IoStatus::ok};
    std::uint32_t detail{};
    std::array<std::uint8_t, 12> response{};
    std::size_t response_size{};
  };

  [[nodiscard]] bool write_step(const std::uint16_t command, const IoStatus status = IoStatus::ok,
                                const std::uint32_t detail = 0) {
    return steps_.push_back(
        {.read = false, .command = command, .status = status, .detail = detail});
  }

  template <std::size_t Count>
  [[nodiscard]] bool read_step(const std::array<std::uint8_t, Count>& response,
                               const IoStatus status = IoStatus::ok,
                               const std::uint32_t detail = 0) {
    Step step{.read = true, .status = status, .detail = detail, .response_size = Count};
    for (std::size_t index = 0; index < Count; ++index) {
      step.response[index] = response[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] enenra::core::IoResult write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (address != enenra::sensors::sfa4x::kAddress || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    const auto command = enenra::sensors::sensirion::command_bytes(step.command);
    if (step.read || bytes.size() != command.size() || bytes[0] != command[0] ||
        bytes[1] != command[1]) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    return {step.status, step.detail, enenra::core::IoOperation::write};
  }

  [[nodiscard]] enenra::core::IoResult read(const std::uint8_t address,
                                            const std::span<std::uint8_t> bytes) noexcept override {
    if (address != enenra::sensors::sfa4x::kAddress || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (!step.read || bytes.size() != step.response_size) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    if (step.status == IoStatus::ok) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = step.response[index];
      }
    }
    return {step.status, step.detail, enenra::core::IoOperation::read};
  }

  [[nodiscard]] enenra::core::IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                                                  std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return IoStatus::bus_error;
  }

  [[nodiscard]] bool complete() const noexcept { return matched_ && next_ == steps_.size(); }

 private:
  enenra::core::BoundedVector<Step, 32> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] enenra::core::ISensorDriver* identify(enenra::sensors::Sfa4xProvider& provider,
                                                    ScriptedBus& bus) {
  CHECK(bus.write_step(enenra::sensors::sfa4x::kSerialCommand));
  CHECK(bus.read_step(frame<3>({0x1234, 0x5678, 0x9ABC})));
  auto result = provider.begin_probe({0, enenra::sensors::sfa4x::kAddress}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  result = provider.step_probe(bus, result.next_action_ms);
  return result.state == enenra::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

}  // namespace

TEST_CASE("SFA4X-001 SFA40 protocol requires exact CRC framing and nonzero identity") {
  std::uint64_t serial{};
  auto identity = frame<3>({0x1234, 0x5678, 0x9ABC});
  CHECK_EQ(enenra::sensors::sfa4x::decode_serial(identity, serial), OperationStatus::ok);
  CHECK_EQ(serial, 0x123456789ABCULL);
  identity[8] ^= 1U;
  CHECK_EQ(enenra::sensors::sfa4x::decode_serial(identity, serial),
           OperationStatus::checksum_mismatch);
  CHECK_EQ(enenra::sensors::sfa4x::decode_serial(frame<3>({0, 0, 0}), serial),
           OperationStatus::no_match);
  CHECK_EQ(enenra::sensors::sfa4x::decode_serial(std::span(identity).first(8), serial),
           OperationStatus::response_size_mismatch);
}

TEST_CASE("SFA4X-002/003 SFA40 frame preserves not-ready, accuracy and device output range") {
  enenra::sensors::sfa4x::Measurement result{};
  CHECK_EQ(
      enenra::sensors::sfa4x::decode_measurement(frame<4>({0, 0x8000, 0x8000, 0x0300}), result),
      OperationStatus::ok);
  CHECK_FALSE(result.ready);
  CHECK_FALSE(result.accuracy_guaranteed);
  CHECK_EQ(result.formaldehyde_ppb, 0.0F);
  CHECK_EQ(
      enenra::sensors::sfa4x::decode_measurement(frame<4>({2'000, 0x8000, 0x8000, 0x0000}), result),
      OperationStatus::ok);
  CHECK(result.ready);
  CHECK(result.accuracy_guaranteed);
  CHECK_EQ(result.formaldehyde_ppb, 200.0F);
  CHECK_EQ(
      enenra::sensors::sfa4x::decode_measurement(frame<4>({2'001, 0x8000, 0x8000, 0x0000}), result),
      OperationStatus::ok);
  CHECK_FALSE(result.accuracy_guaranteed);
  CHECK_EQ(enenra::sensors::sfa4x::decode_measurement(frame<4>({20'001, 0x8000, 0x8000, 0x0000}),
                                                      result),
           OperationStatus::measurement_above_range);
  CHECK_EQ(enenra::sensors::sfa4x::decode_measurement(frame<4>({100, 0, 0, 0x0001}), result),
           OperationStatus::malformed_response);
  CHECK_EQ(enenra::sensors::sfa4x::decode_measurement(frame<4>({100, 0, 0, 0x0400}), result),
           OperationStatus::malformed_response);
  auto corrupt = frame<4>({100, 0, 0, 0});
  corrupt[11] ^= 1U;
  CHECK_EQ(enenra::sensors::sfa4x::decode_measurement(corrupt, result),
           OperationStatus::checksum_mismatch);
}

TEST_CASE("SFA4X-002/003 SFA40 suppresses startup zero then publishes caveated and valid HCHO") {
  enenra::sensors::Sfa4xProvider provider;
  ScriptedBus bus;
  auto* driver = identify(provider, bus);
  CHECK(driver != nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().model, std::string_view{"SFA40"});
  CHECK_EQ(driver->identity().instance_id, 0x123456789ABCULL);
  CHECK_EQ(driver->capabilities().size(), 1U);
  CHECK_EQ(driver->capabilities()[0].source_id, std::string_view{"sfa40.formaldehyde"});
  CHECK(driver->input_descriptors().empty());
  CHECK(driver->maintenance_operations().empty());
  CHECK_EQ(driver->maintain(enenra::core::MaintenanceOperation::fan_cleaning, 0),
           OperationStatus::unsupported);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kStartCommand));
  auto pending = driver->start(0);
  pending = driver->service(pending.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  CHECK_EQ(pending.next_action_ms, 700U);

  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  CHECK(bus.read_step(frame<4>({0, 0, 0, 0x0300})));
  pending = driver->service(pending.next_action_ms);
  auto result = driver->service(pending.next_action_ms);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 0U);

  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  CHECK(bus.read_step(frame<4>({1'234, 0, 0, 0x0200})));
  pending = driver->service(result.next_action_ms);
  result = driver->service(pending.next_action_ms);
  CHECK_EQ(result.metrics.size(), 1U);
  if (result.metrics.empty()) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, enenra::core::QualityReason::accuracy_not_guaranteed);
  CHECK(result.metrics[0].value.float32_value > 123.39F);
  CHECK(result.metrics[0].value.float32_value < 123.41F);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);

  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  CHECK(bus.read_step(frame<4>({1'230, 0, 0, 0})));
  pending = driver->service(result.next_action_ms);
  result = driver->service(pending.next_action_ms);
  CHECK_EQ(result.metrics.size(), 1U);
  if (result.metrics.empty()) {
    return;
  }
  CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::valid);
  CHECK(bus.complete());
}

TEST_CASE("SFA4X-001 SFA40 retries idle-only identity after stop on running-mode NACK") {
  for (const auto status : {IoStatus::nack, IoStatus::invalid_response}) {
    enenra::sensors::Sfa4xProvider provider;
    ScriptedBus bus;
    CHECK(bus.write_step(enenra::sensors::sfa4x::kSerialCommand, status));
    CHECK(bus.write_step(enenra::sensors::sfa4x::kStopCommand));
    CHECK(bus.write_step(enenra::sensors::sfa4x::kSerialCommand));
    CHECK(bus.read_step(frame<3>({1, 2, 3})));
    auto result = provider.begin_probe({0, enenra::sensors::sfa4x::kAddress}, 0);
    for (int step = 0; step < 4; ++step) {
      result = provider.step_probe(bus, result.next_action_ms);
    }
    CHECK_EQ(result.state, enenra::core::ProbeState::matched);
    CHECK(bus.complete());
  }
}

TEST_CASE("SFA4X-004 SFA40 recovery retains transport detail and verifies original serial") {
  enenra::sensors::Sfa4xProvider provider;
  ScriptedBus bus;
  auto* driver = identify(provider, bus);
  CHECK(driver != nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.write_step(enenra::sensors::sfa4x::kStartCommand));
  auto step = driver->start(0);
  step = driver->service(step.next_action_ms);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  CHECK(bus.read_step(frame<4>({300, 0, 0, 0})));
  step = driver->service(step.next_action_ms);
  step = driver->service(step.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);

  for (int index = 0; index < 3; ++index) {
    CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand, IoStatus::nack, 0x1234U));
    step = driver->service(step.next_action_ms);
    CHECK_EQ(step.status, OperationStatus::nack);
    CHECK_EQ(driver->diagnostics().last_error.detail, 0x1234U);
    CHECK_EQ(driver->diagnostics().last_error.operation, enenra::core::IoOperation::write);
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 3U);

  CHECK(bus.write_step(enenra::sensors::sfa4x::kStopCommand));
  step = driver->service(step.next_action_ms);
  CHECK_EQ(step.next_action_ms, driver->diagnostics().last_acquisition_error_ms + 1'700U);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kSerialCommand));
  step = driver->service(step.next_action_ms);
  CHECK(bus.read_step(frame<3>({0x1234, 0x5678, 0x9ABC})));
  step = driver->service(step.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kStartCommand));
  step = driver->service(step.next_action_ms);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  CHECK(bus.read_step(frame<4>({320, 0, 0, 0})));
  step = driver->service(step.next_action_ms);
  step = driver->service(step.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 3U);
  CHECK(bus.complete());
}

TEST_CASE("SFA4X-003 SFA40 rejects overdue not-ready without publishing startup zero") {
  enenra::sensors::Sfa4xProvider provider;
  ScriptedBus bus;
  auto* driver = identify(provider, bus);
  CHECK(driver != nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.write_step(enenra::sensors::sfa4x::kStartCommand));
  auto step = driver->start(0);
  step = driver->service(step.next_action_ms);
  CHECK(bus.write_step(enenra::sensors::sfa4x::kReadCommand));
  step = driver->service(120'000U);
  CHECK(bus.read_step(frame<4>({0, 0, 0, 0x0300})));
  step = driver->service(step.next_action_ms);
  CHECK_EQ(step.status, OperationStatus::not_ready);
  CHECK(step.metrics.empty());
  CHECK_EQ(driver->diagnostics().last_error.context, enenra::core::OperationContext::readiness);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 1U);
  CHECK(bus.complete());
}
