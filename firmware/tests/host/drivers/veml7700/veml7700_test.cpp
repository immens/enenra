#include "enenra/peripherals/veml7700.h"

#include <doctest/doctest.h>

#include <array>
#include <limits>

namespace {
using namespace enenra;

class Bus final : public core::II2cBus {
 public:
  std::array<std::uint16_t, 8> registers{1, 0, 0, 0, 0, 0, 0, 0xC481};
  core::IoResult result{};
  unsigned calls{};
  unsigned writes{};
  bool ignore_writes{};
  core::IoResult write(std::uint8_t address,
                       std::span<const std::uint8_t> bytes) noexcept override {
    ++calls;
    ++writes;
    CHECK_EQ(address, 0x10);
    CHECK_EQ(bytes.size(), 3);
    if (bytes.size() != 3) return {core::IoStatus::bus_error};
    if (!ignore_writes && result.status == core::IoStatus::ok) {
      registers[bytes[0]] = static_cast<std::uint16_t>(bytes[1] | (bytes[2] << 8U));
    }
    return result;
  }
  core::IoResult read(std::uint8_t, std::span<std::uint8_t>) noexcept override {
    FAIL("VEML7700 registers require repeated-start read");
    return {core::IoStatus::bus_error};
  }
  core::IoResult write_read(std::uint8_t address, std::span<const std::uint8_t> command,
                            std::span<std::uint8_t> output) noexcept override {
    ++calls;
    CHECK_EQ(address, 0x10);
    CHECK_EQ(command.size(), 1);
    CHECK_EQ(output.size(), 2);
    if (command.size() != 1 || output.size() != 2) return {core::IoStatus::bus_error};
    const auto value = registers[command[0]];
    output[0] = static_cast<std::uint8_t>(value & 0xFFU);
    output[1] = static_cast<std::uint8_t>(value >> 8U);
    return result;
  }
};

void initialize(peripherals::Veml7700& driver, Bus& bus, core::MonotonicTimeMs now = 10) {
  driver.start(now);
  for (unsigned step = 0; step < 6; ++step) {
    const unsigned before = bus.calls;
    driver.service(bus, driver.next_action_ms());
    CHECK_EQ(bus.calls, before + 1);
  }
  CHECK_EQ(driver.next_action_ms(), now + 203);
  CHECK_FALSE(driver.snapshot().has_sample);
}

core::MonotonicTimeMs clock_ms{};
core::MonotonicTimeMs advancing_clock() noexcept { return clock_ms++; }

TEST_CASE("LIGHT-002 boot setup waits for the settled sample") {
  Bus bus;
  peripherals::Veml7700 driver;
  clock_ms = 100;
  driver.start_conversion(bus, advancing_clock);
  CHECK_EQ(bus.calls, 6);
  CHECK_EQ(bus.writes, 3);
  CHECK(driver.snapshot().identified);
  CHECK_FALSE(driver.snapshot().has_sample);
  const auto deadline = driver.next_action_ms();
  CHECK_EQ(deadline, clock_ms - 1 + 203);
  driver.service(bus, deadline - 1);
  CHECK_EQ(bus.calls, 6);
  driver.service(bus, deadline);
  CHECK_EQ(bus.calls, 7);
  CHECK_EQ(driver.snapshot().sampled_ms, deadline);
  CHECK_EQ(driver.snapshot().state, core::AmbientLightState::operational);
}

TEST_CASE("LIGHT-004 boot setup stops on failure and retries through service") {
  Bus bus;
  bus.result = {core::IoStatus::nack, 17};
  peripherals::Veml7700 driver;
  clock_ms = 100;
  driver.start_conversion(bus, advancing_clock);
  CHECK_EQ(bus.calls, 1);
  CHECK_EQ(bus.writes, 0);
  CHECK_EQ(driver.snapshot().last_failure.detail, 17);
  CHECK_EQ(driver.snapshot().state, core::AmbientLightState::unavailable);
  const auto retry = driver.next_action_ms();
  bus.result = {};
  driver.service(bus, retry - 1);
  CHECK_EQ(bus.calls, 1);
  for (unsigned step = 0; step < 7; ++step) {
    driver.service(bus, driver.next_action_ms());
  }
  CHECK_EQ(driver.snapshot().state, core::AmbientLightState::operational);
  CHECK_EQ(driver.snapshot().error_count, 1);
}

TEST_CASE("LIGHT-002 positive ID, little-endian configuration and settled first sample") {
  Bus bus;
  peripherals::Veml7700 driver;
  driver.service(bus, 0);
  CHECK_EQ(bus.calls, 0);
  initialize(driver, bus);
  CHECK(driver.snapshot().identified);
  CHECK_EQ(bus.registers[0], 0x1800);
  CHECK_EQ(bus.registers[3], 0);
  CHECK_EQ(bus.writes, 3);
  driver.service(bus, 212);
  CHECK_EQ(bus.calls, 6);
  driver.service(bus, 213);
  CHECK_EQ(driver.snapshot().state, core::AmbientLightState::operational);
  CHECK_EQ(driver.snapshot().illuminance_lux, 0.0F);
  CHECK(core::ambient_light_current(driver.snapshot(), 213));
  CHECK_FALSE(core::ambient_light_current(driver.snapshot(), 212));
  CHECK(core::ambient_light_current(driver.snapshot(), 3213));
  CHECK_FALSE(core::ambient_light_current(driver.snapshot(), 3214));
  CHECK_EQ(driver.next_action_ms(), 1213);
}

TEST_CASE("LIGHT-002 ACK and plausible samples cannot replace ID or configuration evidence") {
  for (const auto id : {0U, 0xFFFFU, 0xD481U, 0xC482U}) {
    Bus bus;
    bus.registers[7] = static_cast<std::uint16_t>(id);
    peripherals::Veml7700 driver;
    driver.start(0);
    driver.service(bus, 0);
    CHECK_EQ(bus.writes, 0);
    CHECK_EQ(driver.snapshot().last_error.status, core::OperationStatus::no_match);
    CHECK_FALSE(driver.snapshot().identified);
    CHECK_EQ(driver.next_action_ms(), 30'000);
  }
  Bus bus;
  bus.ignore_writes = true;
  peripherals::Veml7700 driver;
  driver.start(0);
  for (unsigned step = 0; step < 5; ++step) {
    driver.service(bus, 0);
  }
  CHECK_EQ(driver.snapshot().last_error.status, core::OperationStatus::configuration_mismatch);
}

TEST_CASE("LIGHT-003 fractional lux, published correction vector and full-scale caveat") {
  Bus bus;
  peripherals::Veml7700 driver;
  initialize(driver, bus);
  bus.registers[4] = 1;
  driver.service(bus, driver.next_action_ms());
  CHECK_EQ(driver.snapshot().illuminance_lux, doctest::Approx(0.2688));
  bus.registers[4] = 5581;  // Vishay 84323 example: 1500 uncorrected -> about 1658 lux.
  driver.service(bus, driver.next_action_ms());
  CHECK_EQ(driver.snapshot().illuminance_lux, doctest::Approx(1658.0).epsilon(0.001));
  bus.registers[4] = 65535;
  driver.service(bus, driver.next_action_ms());
  CHECK(driver.snapshot().saturated);
  CHECK_EQ(driver.snapshot().state, core::AmbientLightState::operational);
  CHECK_EQ(driver.snapshot().error_count, 0);
  bus.registers[4] = 0;
  driver.service(bus, driver.next_action_ms());
  CHECK_FALSE(driver.snapshot().saturated);
  CHECK_EQ(driver.snapshot().illuminance_lux, 0.0F);
}

TEST_CASE("LIGHT-004 every phase retains specific transport failure and bounded retry") {
  for (unsigned phase = 0; phase < 7; ++phase) {
    for (const auto status :
         {core::IoStatus::nack, core::IoStatus::timeout, core::IoStatus::bus_error}) {
      Bus bus;
      peripherals::Veml7700 driver;
      driver.start(10);
      for (unsigned step = 0; step < phase; ++step) {
        driver.service(bus, driver.next_action_ms());
      }
      bus.result = {status, 0x1234};
      const auto failed_ms = driver.next_action_ms();
      driver.service(bus, failed_ms);
      const auto error = driver.snapshot().last_error;
      CHECK_NE(error.status, core::OperationStatus::ok);
      CHECK_EQ(error.detail, 0x1234);
      CHECK_EQ(driver.snapshot().error_count, 1);
      CHECK_EQ(driver.snapshot().state, core::AmbientLightState::unavailable);
      const auto calls = bus.calls;
      driver.service(bus, failed_ms + 29'999);
      CHECK_EQ(bus.calls, calls);
      bus.result = {};
      for (unsigned step = 0; step < 7; ++step) {
        driver.service(bus, driver.next_action_ms());
      }
      CHECK_EQ(driver.snapshot().state, core::AmbientLightState::operational);
      CHECK_EQ(driver.snapshot().last_error.status, core::OperationStatus::ok);
      CHECK_EQ(driver.snapshot().last_failure.detail, 0x1234);
      CHECK_EQ(driver.snapshot().error_count, 1);
    }
  }
}

TEST_CASE("LIGHT-004 failed read keeps historical sample without publishing it as current") {
  Bus bus;
  peripherals::Veml7700 driver;
  initialize(driver, bus);
  bus.registers[4] = 100;
  driver.service(bus, driver.next_action_ms());
  const auto good = driver.snapshot();
  bus.result = {core::IoStatus::nack, 17};
  driver.service(bus, driver.next_action_ms());
  CHECK_EQ(driver.snapshot().sampled_ms, good.sampled_ms);
  CHECK_EQ(driver.snapshot().illuminance_lux, good.illuminance_lux);
  CHECK_FALSE(core::ambient_light_current(driver.snapshot(), good.sampled_ms + 1000));
  driver.start(std::numeric_limits<core::MonotonicTimeMs>::max() - 10);
  driver.service(bus, driver.next_action_ms());
  CHECK_EQ(driver.next_action_ms(), std::numeric_limits<core::MonotonicTimeMs>::max());
}
}  // namespace
