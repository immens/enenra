#include "bmp58x_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>

namespace {

namespace core = enenra::core;
using enenra::sensors::Bmp58xProvider;

class RegisterBus final : public core::II2cBus {
 public:
  core::IoResult write(const std::uint8_t address,
                       const std::span<const std::uint8_t> bytes) noexcept override {
    ++calls;
    if (address != 0x47 || bytes.size() != 2U) {
      return core::IoStatus::nack;
    }
    if (fail_writes) {
      return {core::IoStatus::timeout, 0x410U, core::IoOperation::write};
    }
    if (bytes[0] == 0x7E && bytes[1] == 0xB6) {
      interrupt_status = 0x10;
      standby = false;
      channels_configured = false;
      drdy_configured = false;
      measurement_pending = false;
      return {};
    }
    if (bytes[0] == 0x37 && bytes[1] == 0xF0) {
      standby = true;
      return {};
    }
    if (bytes[0] == 0x36 && bytes[1] == 0x40 && standby) {
      channels_configured = true;
      return {};
    }
    if (bytes[0] == 0x15 && bytes[1] == 1) {
      drdy_configured = true;
      return {};
    }
    if (bytes[0] == 0x37 && bytes[1] == 0xF2 && channels_configured && drdy_configured) {
      measurement_pending = true;
      return {};
    }
    return core::IoStatus::bus_error;
  }

  core::IoResult read(std::uint8_t, std::span<std::uint8_t>) noexcept override {
    return core::IoStatus::bus_error;
  }

  core::IoResult write_read(const std::uint8_t address, const std::span<const std::uint8_t> request,
                            const std::span<std::uint8_t> response) noexcept override {
    ++calls;
    if (address != 0x47 || request.size() != 1U) {
      return core::IoStatus::nack;
    }
    if (request[0] == 0x01 && response.size() == 1U) {
      response[0] = chip_id;
      return {};
    }
    if (request[0] == 0x27 && response.size() == 2U) {
      response[0] = interrupt_status;
      if (measurement_pending && ready) {
        response[0] |= 1U;
      }
      response[1] = status;
      interrupt_status = 0;
      return {};
    }
    if (request[0] == 0x1D && response.size() == frame.size() && measurement_pending && ready) {
      measurement_pending = false;
      std::ranges::copy(frame, response.begin());
      return {};
    }
    return core::IoStatus::bus_error;
  }

  std::array<std::uint8_t, 6> frame{0x00, 0x80, 0x18, 0x40, 0xF3, 0x62};
  unsigned calls{};
  std::uint8_t chip_id{0x50};
  std::uint8_t status{0x02};
  std::uint8_t interrupt_status{};
  bool ready{true};
  bool fail_writes{};
  bool standby{};
  bool channels_configured{};
  bool drdy_configured{};
  bool measurement_pending{};
};

core::ISensorDriver* match(Bmp58xProvider& provider, RegisterBus& bus) {
  CHECK_EQ(provider.begin_probe({0, 0x47}, 0).state, core::ProbeState::pending);
  const auto match_result = provider.step_probe(bus, 0);
  CHECK_EQ(match_result.state, core::ProbeState::matched);
  if (match_result.state == core::ProbeState::matched) {
    CHECK_EQ(std::string_view{match_result.identity.model}, "BMP58x");
  }
  return provider.create(bus);
}

core::DriverOperationResult next_result(core::ISensorDriver& driver,
                                        core::DriverOperationResult result) {
  for (unsigned count = 0U; count < 16U && result.status == core::OperationStatus::pending;
       ++count) {
    result = driver.service(result.next_action_ms);
  }
  return result;
}

TEST_CASE("BMP58X-001 probes the chip ID without sending configuration") {
  RegisterBus bus;
  Bmp58xProvider provider;
  CHECK_EQ(provider.endpoints()[0].address, 0x46);
  CHECK_EQ(provider.endpoints()[1].address, 0x47);
  CHECK_EQ(provider.begin_probe({1, 0x47}, 0).state, core::ProbeState::no_match);
  CHECK_EQ(provider.begin_probe({0, 0x48}, 0).state, core::ProbeState::no_match);
  CHECK_EQ(bus.calls, 0);
  bus.chip_id = 0x51;
  CHECK_EQ(provider.begin_probe({0, 0x47}, 0).state, core::ProbeState::pending);
  CHECK_EQ(provider.step_probe(bus, 0).state, core::ProbeState::no_match);
  CHECK_EQ(provider.create(bus), nullptr);
  bus.chip_id = 0x50;
  CHECK_NE(match(provider, bus), nullptr);
  CHECK_EQ(bus.calls, 2);
}

TEST_CASE(
    "BMP58X-002 and 003 gate compensated numbers on readiness and separate accuracy from range") {
  RegisterBus bus;
  Bmp58xProvider provider;
  auto* driver = match(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(driver->input_descriptors().empty());
  CHECK(driver->maintenance_operations().empty());
  CHECK_EQ(driver->start(100).next_action_ms, 100);
  CHECK_EQ(driver->service(100).next_action_ms, 105);
  CHECK_EQ(driver->service(104).next_action_ms, 105);
  CHECK_EQ(bus.calls, 2);
  CHECK_EQ(driver->state(), core::DriverState::initializing);
  const auto first = next_result(*driver, driver->service(105));
  CHECK_EQ(first.metrics.size(), 2);
  if (first.metrics.size() != 2U) {
    return;
  }
  CHECK_EQ(first.metrics[0].capability, core::CapabilityId::atmospheric_pressure);
  CHECK_EQ(first.metrics[0].value.float32_value, 1013.25F);
  CHECK_EQ(first.metrics[1].value.float32_value, 24.5F);
  CHECK_EQ(driver->state(), core::DriverState::operational);
  CHECK_EQ(first.next_action_ms, 1109);

  bus.frame = {0x00, 0xC0, 0xF5, 0x00, 0x30, 0x75};
  const auto limited = next_result(*driver, driver->service(first.next_action_ms));
  CHECK_EQ(limited.metrics.size(), 2);
  if (limited.metrics.size() != 2U) {
    return;
  }
  CHECK_EQ(limited.metrics[0].value.float32_value, 1200.0F);
  CHECK_EQ(limited.metrics[0].reason, core::QualityReason::accuracy_not_guaranteed);
  CHECK_EQ(limited.metrics[1].value.float32_value, -10.25F);
  CHECK_EQ(limited.metrics[1].quality, core::MetricQuality::valid);
  const auto identical_band = next_result(*driver, driver->service(limited.next_action_ms));
  CHECK_EQ(identical_band.events.size(), 1);
  bus.frame = {0x00, 0x80, 0x18, 0x00, 0x2B, 0x7A};
  const auto invalid = next_result(*driver, driver->service(identical_band.next_action_ms));
  CHECK_EQ(invalid.status, core::OperationStatus::measurement_above_range);
  CHECK(invalid.metrics.empty());
}

TEST_CASE("BMP58X-003 reports NVM status and bounds a stuck data-ready bit") {
  RegisterBus bus;
  Bmp58xProvider provider;
  auto* driver = match(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  bus.ready = false;
  auto result = next_result(*driver, driver->start(100));
  CHECK_EQ(result.status, core::OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().last_acquisition_error_ms, 139);
  CHECK(result.metrics.empty());
  bus.status = 0x06;
  result = next_result(*driver, driver->service(result.next_action_ms));
  CHECK_EQ(result.status, core::OperationStatus::device_fault);
  CHECK_EQ(driver->diagnostics().device_status.fault_mask, 0x04U);
  CHECK_EQ(driver->diagnostics().device_status.raw_status, 0x06U);
}

TEST_CASE("BMP58X-004 preserves native failure evidence and reprobes after bounded recovery") {
  RegisterBus bus;
  Bmp58xProvider provider;
  auto* driver = match(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  auto result = next_result(*driver, driver->start(100));
  CHECK_EQ(result.status, core::OperationStatus::ok);
  bus.fail_writes = true;
  for (unsigned attempt = 0; attempt < 3; ++attempt) {
    result = next_result(*driver, driver->service(result.next_action_ms));
    CHECK_EQ(result.status, core::OperationStatus::timeout);
  }
  CHECK_EQ(driver->state(), core::DriverState::degraded);
  CHECK_EQ(driver->diagnostics().last_acquisition_error.detail, 0x410U);
  CHECK_EQ(driver->diagnostics().last_acquisition_error.operation, core::IoOperation::write);
  for (const core::MonotonicTimeMs delay : {5'000U, 30'000U, 300'000U}) {
    const auto now_ms = result.next_action_ms;
    result = driver->service(now_ms);
    CHECK_EQ(result.status, core::OperationStatus::timeout);
    CHECK_EQ(result.next_action_ms, now_ms + delay);
  }
  CHECK_EQ(driver->state(), core::DriverState::failed);
  bus.fail_writes = false;
  bus.chip_id = 0x51;
  const auto reprobe_ms = result.next_action_ms;
  result = driver->service(reprobe_ms);
  CHECK_EQ(result.status, core::OperationStatus::no_match);
  CHECK_EQ(result.next_action_ms, reprobe_ms + 300'000U);
  bus.chip_id = 0x50;
  result = next_result(*driver, driver->service(result.next_action_ms));
  CHECK_EQ(result.status, core::OperationStatus::ok);
  CHECK_EQ(driver->state(), core::DriverState::operational);
  CHECK_FALSE(result.events.empty());
  if (!result.events.empty()) {
    CHECK_EQ(result.events[0].id, core::DiagnosticEventId::recovery_succeeded);
  }
}

}  // namespace
