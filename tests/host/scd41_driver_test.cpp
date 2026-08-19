#include "scd41_driver.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "aqi/core/sensor_driver.h"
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

class ScriptedI2cBus final : public aqi::core::II2cBus {
 public:
  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    aqi::core::IoStatus status{aqi::core::IoStatus::ok};
    std::uint16_t command{};
    std::array<std::uint8_t, 9> response{};
    std::size_t response_size{};
  };

  [[nodiscard]] bool expect_write(const std::uint16_t command,
                                  const aqi::core::IoStatus status = aqi::core::IoStatus::ok) {
    return steps_.push_back(Step{.kind = Kind::write, .status = status, .command = command});
  }

  [[nodiscard]] bool expect_read(const std::span<const std::uint16_t> words,
                                 const aqi::core::IoStatus status = aqi::core::IoStatus::ok,
                                 const bool corrupt_crc = false) {
    Step step{.kind = Kind::read, .status = status};
    step.response_size = words.size() * 3U;
    if (step.response_size > step.response.size()) {
      return false;
    }
    for (std::size_t index = 0; index < words.size(); ++index) {
      const std::size_t offset = index * 3U;
      step.response[offset] = static_cast<std::uint8_t>(words[index] >> 8U);
      step.response[offset + 1] = static_cast<std::uint8_t>(words[index] & 0xFFU);
      const std::array<std::uint8_t, 2> bytes{step.response[offset], step.response[offset + 1]};
      step.response[offset + 2] = aqi::sensors::scd4x::crc8(bytes);
    }
    if (corrupt_crc && step.response_size > 0) {
      step.response[2] ^= 0xFFU;
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] aqi::core::IoStatus write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (address != 0x62 || next_ >= steps_.size()) {
      matched_ = false;
      return aqi::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write || bytes.size() != 2U) {
      matched_ = false;
      return aqi::core::IoStatus::bus_error;
    }
    const std::uint16_t command = static_cast<std::uint16_t>(bytes[0]) << 8U | bytes[1];
    if (command != step.command) {
      matched_ = false;
      return aqi::core::IoStatus::bus_error;
    }
    return step.status;
  }

  [[nodiscard]] aqi::core::IoStatus read(const std::uint8_t address,
                                         const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x62 || next_ >= steps_.size()) {
      matched_ = false;
      return aqi::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::read || bytes.size() != step.response_size) {
      matched_ = false;
      return aqi::core::IoStatus::bus_error;
    }
    if (step.status == aqi::core::IoStatus::ok) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = step.response[index];
      }
    }
    return step.status;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  aqi::core::BoundedVector<Step, 96> steps_{};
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

[[nodiscard]] aqi::core::ProbeResult run_probe(aqi::sensors::Scd41Provider& provider,
                                               ScriptedI2cBus& bus) {
  aqi::core::ProbeResult result = provider.begin_probe({0, 0x62}, 0);
  for (std::size_t step = 0; step < 24 && result.state == aqi::core::ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] aqi::core::ISensorDriver* identified_driver(aqi::sensors::Scd41Provider& provider,
                                                          ScriptedI2cBus& bus) {
  if (!append_identity(bus)) {
    return nullptr;
  }
  const auto result = run_probe(provider, bus);
  return result.state == aqi::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

[[nodiscard]] bool append_measurement(ScriptedI2cBus& bus, const std::uint16_t co2 = 800,
                                      const std::uint16_t raw_temperature = 26'214,
                                      const std::uint16_t raw_humidity = 32'768,
                                      const bool corrupt_crc = false) {
  const std::array<std::uint16_t, 1> ready_words{1};
  const std::array<std::uint16_t, 3> measurement_words{co2, raw_temperature, raw_humidity};
  return bus.expect_write(kReady) && bus.expect_read(ready_words) &&
         bus.expect_write(kMeasurement) &&
         bus.expect_read(measurement_words, aqi::core::IoStatus::ok, corrupt_crc);
}

[[nodiscard]] aqi::core::DriverOperationResult collect_measurement(
    aqi::core::ISensorDriver& driver, aqi::core::MonotonicTimeMs now_ms) {
  auto result = driver.service(now_ms);
  for (std::size_t step = 0; step < 4 && result.metrics.empty(); ++step) {
    if (result.status != aqi::core::OperationStatus::pending &&
        result.status != aqi::core::OperationStatus::not_ready) {
      break;
    }
    result = driver.service(result.next_action_ms);
  }
  return result;
}

[[nodiscard]] bool test_provider_contract() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  if (provider.endpoints().size() != 1 || provider.create(bus) != nullptr ||
      !append_identity(bus)) {
    return false;
  }
  const auto result = run_probe(provider, bus);
  aqi::core::ISensorDriver* const driver = provider.create(bus);
  if (result.state != aqi::core::ProbeState::matched || driver == nullptr ||
      result.identity.serial_number != kSerialNumber ||
      !result.automatic_self_calibration_enabled || driver->capabilities().size() != 3 ||
      driver->identity().instance_id != kSerialNumber ||
      driver->state() != aqi::core::DriverState::detected || !bus.consumed() || !bus.matched()) {
    return false;
  }
  if (!driver->maintenance_operations().empty() ||
      driver->maintain(aqi::core::MaintenanceOperation::forced_recalibration, 0) !=
          aqi::core::OperationStatus::unsupported) {
    return false;
  }

  const auto capabilities = driver->capabilities();
  if (capabilities[0].capability != aqi::core::CapabilityId::carbon_dioxide ||
      capabilities[0].priority != 30'000 ||
      capabilities[1].capability != aqi::core::CapabilityId::temperature ||
      capabilities[1].priority != 10'000 ||
      capabilities[2].capability != aqi::core::CapabilityId::relative_humidity ||
      capabilities[2].priority != 10'000) {
    return false;
  }
  for (const auto& capability : capabilities) {
    const auto& catalog = aqi::core::capability_descriptor(capability.capability);
    if (capability.value_type != catalog.value_type || capability.freshness_ms != 15'000) {
      return false;
    }
  }
  const auto& timing = driver->timing_profile();
  if (timing.readiness_poll_ms != 1'000 || timing.expected_update_ms != 5'000 ||
      timing.warmup_ms != 120'000 || timing.recovery_delay_count != 3 ||
      timing.recovery_delays_ms[0] != 1'000 || timing.recovery_delays_ms[1] != 5'000 ||
      timing.recovery_delays_ms[2] != 30'000 || timing.consecutive_errors_before_recovery != 3 ||
      timing.failed_reprobe_ms != 300'000) {
    return false;
  }

  aqi::sensors::Scd41Provider mismatch_provider;
  ScriptedI2cBus mismatch_bus;
  if (!append_identity(mismatch_bus, 0x0000)) {
    return false;
  }
  const auto mismatch = run_probe(mismatch_provider, mismatch_bus);
  return mismatch.state == aqi::core::ProbeState::no_match &&
         mismatch_provider.create(mismatch_bus) == nullptr;
}

[[nodiscard]] bool test_static_registry_entry() {
  aqi::core::SensorProviderRegistry registry;
  ScriptedI2cBus bus;
  if (aqi::sensors::register_scd41_provider(registry) != aqi::core::ProviderRegistryStatus::ok ||
      registry.providers().size() != 1 || !append_identity(bus)) {
    return false;
  }

  auto result = registry.begin_probe({0, 0x62}, 0);
  for (std::size_t step = 0; step < 24 && result.probe.state == aqi::core::ProbeState::pending;
       ++step) {
    result = registry.step_probe(bus, result.probe.next_action_ms);
  }
  aqi::core::ISensorDriver* const driver = registry.create(bus);
  return result.probe.state == aqi::core::ProbeState::matched &&
         result.matched_provider == registry.providers()[0] && driver != nullptr &&
         driver->identity().serial_number == kSerialNumber && bus.consumed() && bus.matched();
}

[[nodiscard]] bool test_provider_failure_and_transport_mapping() {
  if (aqi::core::map_io_status(aqi::core::IoStatus::nack) != aqi::core::OperationStatus::nack ||
      aqi::core::map_io_status(aqi::core::IoStatus::timeout) !=
          aqi::core::OperationStatus::timeout ||
      aqi::core::map_io_status(aqi::core::IoStatus::bus_error) !=
          aqi::core::OperationStatus::bus_error) {
    return false;
  }

  aqi::sensors::Scd41Provider wrong_endpoint_provider;
  const auto wrong_endpoint = wrong_endpoint_provider.begin_probe({0, 0x61}, 0);
  if (wrong_endpoint.state != aqi::core::ProbeState::no_match) {
    return false;
  }

  aqi::sensors::Scd41Provider timeout_provider;
  ScriptedI2cBus timeout_bus;
  if (!timeout_bus.expect_write(kWake) || !timeout_bus.expect_write(kStop) ||
      !timeout_bus.expect_write(kReinit, aqi::core::IoStatus::timeout)) {
    return false;
  }
  const auto timeout = run_probe(timeout_provider, timeout_bus);
  return timeout.state == aqi::core::ProbeState::failed &&
         timeout.status == aqi::core::OperationStatus::timeout && timeout_bus.consumed() &&
         timeout_bus.matched();
}

[[nodiscard]] bool test_measurement_warmup_and_shutdown() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  aqi::core::ISensorDriver* const driver = identified_driver(provider, bus);
  if (driver == nullptr || !bus.expect_write(kStart) ||
      driver->start(1'000).status != aqi::core::OperationStatus::ok || !append_measurement(bus)) {
    return false;
  }

  auto result = collect_measurement(*driver, 2'000);
  if (result.metrics.size() != 3 || driver->state() != aqi::core::DriverState::operational) {
    return false;
  }
  for (const auto& metric : result.metrics.values()) {
    if (metric.quality != aqi::core::MetricQuality::degraded ||
        metric.reason != aqi::core::QualityReason::warming_up || !metric.has_value) {
      return false;
    }
  }

  if (!append_measurement(bus, 900)) {
    return false;
  }
  result = collect_measurement(*driver, result.next_action_ms + 120'000);
  if (result.metrics.size() != 3) {
    return false;
  }
  for (const auto& metric : result.metrics.values()) {
    if (metric.quality != aqi::core::MetricQuality::valid) {
      return false;
    }
  }

  if (!bus.expect_write(kStop)) {
    return false;
  }
  const auto shutdown = driver->shutdown(result.next_action_ms);
  return shutdown.status == aqi::core::OperationStatus::ok &&
         driver->state() == aqi::core::DriverState::unavailable && bus.consumed() && bus.matched();
}

[[nodiscard]] bool append_failed_recovery_cycle(ScriptedI2cBus& bus) {
  return bus.expect_write(kWake) && bus.expect_write(kStop) &&
         bus.expect_write(kReinit, aqi::core::IoStatus::timeout);
}

[[nodiscard]] bool test_successful_recovery_restarts_warmup() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  aqi::core::ISensorDriver* const driver = identified_driver(provider, bus);
  if (driver == nullptr || !bus.expect_write(kStart) ||
      driver->start(0).status != aqi::core::OperationStatus::ok) {
    return false;
  }

  aqi::core::DriverOperationResult result{};
  for (std::size_t error = 0; error < 3; ++error) {
    if (!bus.expect_write(kReady, aqi::core::IoStatus::timeout)) {
      return false;
    }
    result = driver->service(error == 0 ? 1'000 : result.next_action_ms);
  }
  if (!bus.expect_write(kWake) || !bus.expect_write(kStop) || !bus.expect_write(kReinit) ||
      !bus.expect_write(kStart)) {
    return false;
  }
  for (std::size_t step = 0; step < 4; ++step) {
    result = driver->service(result.next_action_ms);
  }
  if (driver->state() != aqi::core::DriverState::initializing ||
      result.status != aqi::core::OperationStatus::ok || !append_measurement(bus, 850)) {
    return false;
  }
  result = collect_measurement(*driver, result.next_action_ms);
  return driver->state() == aqi::core::DriverState::operational && result.metrics.size() == 3 &&
         result.metrics[0].quality == aqi::core::MetricQuality::degraded && bus.consumed() &&
         bus.matched();
}

[[nodiscard]] bool test_errors_recovery_and_failed_reprobe_rate() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  aqi::core::ISensorDriver* const driver = identified_driver(provider, bus);
  if (driver == nullptr || !bus.expect_write(kStart) ||
      driver->start(0).status != aqi::core::OperationStatus::ok) {
    return false;
  }

  aqi::core::DriverOperationResult result{};
  for (std::size_t error = 0; error < 3; ++error) {
    if (!bus.expect_write(kReady, aqi::core::IoStatus::timeout)) {
      return false;
    }
    result = driver->service(error == 0 ? 1'000 : result.next_action_ms);
  }
  if (driver->state() != aqi::core::DriverState::degraded ||
      driver->diagnostics().consecutive_errors != 3 || result.next_action_ms != 4'000) {
    return false;
  }

  constexpr std::array<std::uint64_t, 3> expected_next{9'530, 40'060, 340'590};
  for (std::size_t cycle = 0; cycle < 3; ++cycle) {
    if (!append_failed_recovery_cycle(bus)) {
      return false;
    }
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    if (result.next_action_ms != expected_next[cycle]) {
      return false;
    }
  }
  if (driver->state() != aqi::core::DriverState::failed ||
      driver->service(result.next_action_ms - 1).status != aqi::core::OperationStatus::pending) {
    return false;
  }
  return bus.consumed() && bus.matched();
}

[[nodiscard]] bool test_malformed_measurement_is_not_emitted() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  aqi::core::ISensorDriver* const driver = identified_driver(provider, bus);
  if (driver == nullptr || !bus.expect_write(kStart) ||
      driver->start(0).status != aqi::core::OperationStatus::ok ||
      !append_measurement(bus, 800, 26'214, 32'768, true)) {
    return false;
  }
  const auto result = collect_measurement(*driver, 1'000);
  return result.metrics.empty() && result.status == aqi::core::OperationStatus::invalid_response &&
         driver->diagnostics().consecutive_errors == 1;
}

[[nodiscard]] bool test_not_ready_nack_and_range_rejection() {
  aqi::sensors::Scd41Provider provider;
  ScriptedI2cBus bus;
  aqi::core::ISensorDriver* const driver = identified_driver(provider, bus);
  if (driver == nullptr || !bus.expect_write(kStart) ||
      driver->start(0).status != aqi::core::OperationStatus::ok ||
      !bus.expect_write(kReady, aqi::core::IoStatus::nack)) {
    return false;
  }
  auto result = driver->service(1'000);
  if (result.status != aqi::core::OperationStatus::nack || !result.metrics.empty() ||
      driver->diagnostics().last_error != aqi::core::OperationStatus::nack) {
    return false;
  }

  const std::array<std::uint16_t, 1> not_ready_words{0};
  if (!bus.expect_write(kReady) || !bus.expect_read(not_ready_words)) {
    return false;
  }
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  if (result.status != aqi::core::OperationStatus::not_ready || !result.metrics.empty()) {
    return false;
  }

  if (!append_measurement(bus, 40'001)) {
    return false;
  }
  result = collect_measurement(*driver, result.next_action_ms);
  return result.status == aqi::core::OperationStatus::invalid_response && result.metrics.empty() &&
         bus.consumed() && bus.matched();
}

}  // namespace

int main() {
  if (!test_provider_contract()) {
    return 1;
  }
  if (!test_static_registry_entry()) {
    return 2;
  }
  if (!test_measurement_warmup_and_shutdown()) {
    return 3;
  }
  if (!test_provider_failure_and_transport_mapping()) {
    return 4;
  }
  if (!test_errors_recovery_and_failed_reprobe_rate()) {
    return 5;
  }
  if (!test_successful_recovery_restarts_warmup()) {
    return 6;
  }
  if (!test_malformed_measurement_is_not_emitted()) {
    return 7;
  }
  return test_not_ready_nack_and_range_rejection() ? 0 : 8;
}
