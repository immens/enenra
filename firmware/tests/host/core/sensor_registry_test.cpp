#include "enenra/core/sensor_registry.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using enenra::core::DriverDiagnosticSnapshot;
using enenra::core::DriverIdentity;
using enenra::core::DriverInputDescriptor;
using enenra::core::DriverInputDiagnostic;
using enenra::core::DriverInputResult;
using enenra::core::DriverInputState;
using enenra::core::DriverInputUpdate;
using enenra::core::DriverOperationResult;
using enenra::core::DriverState;
using enenra::core::DriverTimingProfile;
using enenra::core::II2cBus;
using enenra::core::IoResult;
using enenra::core::IoStatus;
using enenra::core::ISensorDriver;
using enenra::core::ISensorDriverProvider;
using enenra::core::MaintenanceOperation;
using enenra::core::ManufacturerSerial;
using enenra::core::MonotonicTimeMs;
using enenra::core::OperationStatus;
using enenra::core::ProbeEndpoint;
using enenra::core::ProbeResult;
using enenra::core::ProbeState;
using enenra::core::ProviderRegistryStatus;
using enenra::core::SensorProviderRegistry;
using enenra::core::SourceCapabilityDescriptor;

class FakeBus final : public II2cBus {
 public:
  [[nodiscard]] IoResult write(std::uint8_t, std::span<const std::uint8_t>) noexcept override {
    return IoStatus::ok;
  }

  [[nodiscard]] IoResult read(std::uint8_t, std::span<std::uint8_t>) noexcept override {
    return IoStatus::ok;
  }
  [[nodiscard]] IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                                    std::span<std::uint8_t>) noexcept override {
    return IoStatus::ok;
  }
};

class FakeDriver final : public ISensorDriver {
 public:
  explicit FakeDriver(const ProbeEndpoint endpoint = {}) noexcept
      : identity_{.driver_type = "fake",
                  .manufacturer = "test",
                  .model = "fake",
                  .manufacturer_serial = ManufacturerSerial::from_numeric(1),
                  .bus_id = endpoint.bus_id,
                  .address = endpoint.address,
                  .instance_id = 1} {}

  [[nodiscard]] const DriverIdentity& identity() const noexcept override { return identity_; }
  [[nodiscard]] std::span<const SourceCapabilityDescriptor> capabilities() const noexcept override {
    return {};
  }
  [[nodiscard]] const DriverTimingProfile& timing_profile() const noexcept override {
    return timing_;
  }
  [[nodiscard]] std::span<const DriverInputDescriptor> input_descriptors() const noexcept override {
    return {};
  }
  [[nodiscard]] DriverInputResult update_input(const DriverInputUpdate&,
                                               MonotonicTimeMs) noexcept override {
    return {.status = OperationStatus::unsupported, .state = DriverInputState::rejected};
  }
  [[nodiscard]] std::span<const DriverInputDiagnostic> input_diagnostics() const noexcept override {
    return {};
  }
  [[nodiscard]] DriverState state() const noexcept override { return DriverState::detected; }
  [[nodiscard]] DriverOperationResult start(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverOperationResult service(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverDiagnosticSnapshot diagnostics() const noexcept override { return {}; }
  [[nodiscard]] std::span<const MaintenanceOperation> maintenance_operations()
      const noexcept override {
    return {};
  }
  [[nodiscard]] OperationStatus maintain(
      MaintenanceOperation, MonotonicTimeMs,
      const enenra::core::MaintenanceParameters) noexcept override {
    return OperationStatus::unsupported;
  }
  [[nodiscard]] DriverOperationResult shutdown(MonotonicTimeMs) noexcept override { return {}; }

 private:
  DriverIdentity identity_{};
  DriverTimingProfile timing_{};
};

enum class FakeProbeBehavior : std::uint8_t {
  immediate_match,
  immediate_no_match,
  immediate_failure,
  pending_match,
  pending_no_match,
  pending_failure,
};

class FakeProvider final : public ISensorDriverProvider {
 public:
  FakeProvider() noexcept = default;

  explicit FakeProvider(
      const ProbeEndpoint endpoint,
      const FakeProbeBehavior behavior = FakeProbeBehavior::immediate_match) noexcept
      : endpoints_{endpoint}, behavior_(behavior), driver_(endpoint) {}

  [[nodiscard]] std::span<const ProbeEndpoint> endpoints() const noexcept override {
    return endpoints_;
  }

  [[nodiscard]] ProbeResult begin_probe(const ProbeEndpoint endpoint,
                                        const MonotonicTimeMs now_ms) noexcept override {
    ++begin_count_;
    matched_ = false;
    pending_ = false;
    if (endpoint.bus_id != endpoints_[0].bus_id || endpoint.address != endpoints_[0].address) {
      return result(ProbeState::no_match, OperationStatus::no_match, now_ms);
    }
    switch (behavior_) {
      case FakeProbeBehavior::immediate_match:
        matched_ = true;
        return result(ProbeState::matched, OperationStatus::ok, now_ms);
      case FakeProbeBehavior::immediate_no_match:
        return result(ProbeState::no_match, OperationStatus::no_match, now_ms);
      case FakeProbeBehavior::immediate_failure:
        return result(ProbeState::failed, OperationStatus::timeout, now_ms);
      case FakeProbeBehavior::pending_match:
      case FakeProbeBehavior::pending_no_match:
      case FakeProbeBehavior::pending_failure:
        pending_ = true;
        return result(ProbeState::pending, OperationStatus::pending, now_ms + 5);
    }
    return result(ProbeState::failed, OperationStatus::invalid_state, now_ms);
  }

  [[nodiscard]] ProbeResult step_probe(II2cBus&, const MonotonicTimeMs now_ms) noexcept override {
    ++step_count_;
    if (!pending_) {
      return result(ProbeState::failed, OperationStatus::invalid_state, now_ms);
    }
    pending_ = false;
    switch (behavior_) {
      case FakeProbeBehavior::pending_match:
        matched_ = true;
        return result(ProbeState::matched, OperationStatus::ok, now_ms);
      case FakeProbeBehavior::pending_no_match:
        return result(ProbeState::no_match, OperationStatus::no_match, now_ms);
      case FakeProbeBehavior::pending_failure:
        return result(ProbeState::failed, OperationStatus::bus_error, now_ms);
      case FakeProbeBehavior::immediate_match:
      case FakeProbeBehavior::immediate_no_match:
      case FakeProbeBehavior::immediate_failure:
        return result(ProbeState::failed, OperationStatus::invalid_state, now_ms);
    }
    return result(ProbeState::failed, OperationStatus::invalid_state, now_ms);
  }

  [[nodiscard]] ISensorDriver* create(II2cBus&) noexcept override {
    ++create_count_;
    return matched_ ? &driver_ : nullptr;
  }

  void reset() noexcept override {
    matched_ = false;
    pending_ = false;
  }

  [[nodiscard]] std::uint8_t begin_count() const noexcept { return begin_count_; }
  [[nodiscard]] std::uint8_t step_count() const noexcept { return step_count_; }
  [[nodiscard]] std::uint8_t create_count() const noexcept { return create_count_; }

 private:
  [[nodiscard]] ProbeResult result(const ProbeState state, const OperationStatus status,
                                   const MonotonicTimeMs next_action_ms) const noexcept {
    ProbeResult probe{};
    probe.state = state;
    probe.status = status;
    probe.next_action_ms = next_action_ms;
    if (state == ProbeState::matched) {
      probe.identity = driver_.identity();
    }
    return probe;
  }

  std::array<ProbeEndpoint, 1> endpoints_{};
  FakeProbeBehavior behavior_{};
  FakeDriver driver_{};
  std::uint8_t begin_count_{};
  std::uint8_t step_count_{};
  std::uint8_t create_count_{};
  bool pending_{};
  bool matched_{};
};

TEST_CASE("sensor provider registry seals deterministic registration order") {
  SensorProviderRegistry registry;
  FakeProvider first({0, 0x61});
  FakeProvider second({0, 0x62});
  FakeProvider late({0, 0x63});
  CHECK(registry.providers().empty());
  CHECK_EQ(registry.register_provider(first), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(second), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(first), ProviderRegistryStatus::duplicate_provider);
  CHECK_EQ(registry.providers().size(), 2);
  if (registry.providers().size() == 2) {
    CHECK_EQ(registry.providers()[0], &first);
    CHECK_EQ(registry.providers()[1], &second);
  }

  const auto no_candidate = registry.begin_probe({1, 0x62}, 0);
  CHECK_EQ(no_candidate.probe.state, ProbeState::no_match);
  CHECK_EQ(no_candidate.probe.status, OperationStatus::no_match);
  CHECK_EQ(no_candidate.attempted_provider_count, 0);
  CHECK_EQ(registry.register_provider(late), ProviderRegistryStatus::sealed);
}

TEST_CASE("sensor provider registry enforces fixed capacity") {
  SensorProviderRegistry registry;
  std::array<FakeProvider, enenra::core::kSensorProviderCapacity + 1> providers{};
  for (std::size_t index = 0; index < enenra::core::kSensorProviderCapacity; ++index) {
    CAPTURE(index);
    CHECK_EQ(registry.register_provider(providers[index]), ProviderRegistryStatus::ok);
  }
  CHECK_EQ(registry.providers().size(), enenra::core::kSensorProviderCapacity);
  CHECK_EQ(registry.register_provider(providers.back()), ProviderRegistryStatus::capacity_exceeded);
}

TEST_CASE("sensor provider probing is ordered and isolates provider failures") {
  constexpr ProbeEndpoint target{0, 0x62};
  FakeBus bus;
  FakeProvider skipped({0, 0x61}, FakeProbeBehavior::immediate_match);
  FakeProvider failed(target, FakeProbeBehavior::immediate_failure);
  FakeProvider negative(target, FakeProbeBehavior::pending_no_match);
  FakeProvider matched(target, FakeProbeBehavior::pending_match);
  SensorProviderRegistry registry;
  CHECK_EQ(registry.register_provider(skipped), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(failed), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(negative), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(matched), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.create(bus), nullptr);

  auto result = registry.begin_probe(target, 10);
  CHECK_EQ(result.probe.state, ProbeState::pending);
  CHECK_EQ(result.probe.next_action_ms, 15);
  CHECK_EQ(result.attempted_provider_count, 2);
  CHECK_EQ(result.failed_provider_count, 1);
  CHECK_EQ(skipped.begin_count(), 0);
  CHECK_EQ(failed.begin_count(), 1);
  CHECK_EQ(negative.begin_count(), 1);
  CHECK_EQ(matched.begin_count(), 0);

  result = registry.step_probe(bus, 15);
  CHECK_EQ(result.probe.state, ProbeState::pending);
  CHECK_EQ(result.attempted_provider_count, 3);
  CHECK_EQ(result.failed_provider_count, 1);
  CHECK_EQ(negative.step_count(), 1);
  CHECK_EQ(matched.begin_count(), 1);
  CHECK_EQ(registry.create(bus), nullptr);

  result = registry.step_probe(bus, 20);
  ISensorDriver* const driver = registry.create(bus);
  CHECK_EQ(result.probe.state, ProbeState::matched);
  CHECK_EQ(result.probe.status, OperationStatus::ok);
  CHECK_EQ(result.matched_provider, &matched);
  CHECK_EQ(result.attempted_provider_count, 3);
  CHECK_EQ(result.failed_provider_count, 1);
  CHECK_EQ(matched.step_count(), 1);
  CHECK_EQ(matched.create_count(), 1);
  CHECK_NE(driver, nullptr);
  if (driver != nullptr) {
    CHECK_EQ(driver->identity().address, target.address);
  }
}

TEST_CASE("sensor provider registry serializes probes and reports terminal failure") {
  constexpr ProbeEndpoint target{0, 0x62};
  FakeBus bus;
  FakeProvider failed(target, FakeProbeBehavior::pending_failure);
  SensorProviderRegistry registry;
  CHECK_EQ(registry.register_provider(failed), ProviderRegistryStatus::ok);

  const auto pending = registry.begin_probe(target, 100);
  const auto overlapping = registry.begin_probe(target, 101);
  CHECK_EQ(pending.probe.state, ProbeState::pending);
  CHECK_EQ(overlapping.probe.state, ProbeState::failed);
  CHECK_EQ(overlapping.probe.status, OperationStatus::invalid_state);
  CHECK_EQ(failed.begin_count(), 1);

  const auto terminal = registry.step_probe(bus, pending.probe.next_action_ms);
  const auto invalid_step = registry.step_probe(bus, pending.probe.next_action_ms);
  CHECK_EQ(terminal.probe.state, ProbeState::failed);
  CHECK_EQ(terminal.probe.status, OperationStatus::bus_error);
  CHECK_EQ(terminal.attempted_provider_count, 1);
  CHECK_EQ(terminal.failed_provider_count, 1);
  CHECK_EQ(terminal.matched_provider, nullptr);
  CHECK_EQ(registry.create(bus), nullptr);
  CHECK_EQ(invalid_step.probe.state, ProbeState::failed);
  CHECK_EQ(invalid_step.probe.status, OperationStatus::invalid_state);
}

TEST_CASE("A claimed driver is skipped at overlapping endpoints until the next discovery batch") {
  constexpr ProbeEndpoint shared{0, 0x46};
  FakeBus bus;
  FakeProvider first(shared, FakeProbeBehavior::immediate_match);
  FakeProvider second(shared, FakeProbeBehavior::immediate_match);
  SensorProviderRegistry registry;
  CHECK_EQ(registry.register_provider(first), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.register_provider(second), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.begin_probe(shared, 0).matched_provider, &first);
  CHECK_NE(registry.create(bus), nullptr);
  CHECK_EQ(registry.create(bus), nullptr);
  CHECK_EQ(registry.begin_probe(shared, 1).matched_provider, &second);
  CHECK_EQ(first.begin_count(), 1);
  CHECK_NE(registry.create(bus), nullptr);
  CHECK_EQ(registry.begin_probe(shared, 2).probe.state, ProbeState::no_match);
  registry.clear_claims();
  CHECK_EQ(registry.begin_probe(shared, 3).matched_provider, &first);
}

}  // namespace
