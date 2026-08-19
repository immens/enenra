#include "aqi/core/sensor_registry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using aqi::core::DriverDiagnosticSnapshot;
using aqi::core::DriverIdentity;
using aqi::core::DriverOperationResult;
using aqi::core::DriverState;
using aqi::core::DriverTimingProfile;
using aqi::core::II2cBus;
using aqi::core::IoStatus;
using aqi::core::ISensorDriver;
using aqi::core::ISensorDriverProvider;
using aqi::core::MaintenanceOperation;
using aqi::core::MonotonicTimeMs;
using aqi::core::OperationStatus;
using aqi::core::ProbeEndpoint;
using aqi::core::ProbeResult;
using aqi::core::ProbeState;
using aqi::core::ProviderRegistryStatus;
using aqi::core::SensorProviderRegistry;
using aqi::core::SourceCapabilityDescriptor;

class FakeBus final : public II2cBus {
 public:
  [[nodiscard]] IoStatus write(std::uint8_t, std::span<const std::uint8_t>) noexcept override {
    return IoStatus::ok;
  }

  [[nodiscard]] IoStatus read(std::uint8_t, std::span<std::uint8_t>) noexcept override {
    return IoStatus::ok;
  }
};

class FakeDriver final : public ISensorDriver {
 public:
  explicit FakeDriver(const ProbeEndpoint endpoint = {}) noexcept
      : identity_{.driver_type = "fake",
                  .manufacturer = "test",
                  .model = "fake",
                  .serial_number = 1,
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
  [[nodiscard]] DriverState state() const noexcept override { return DriverState::detected; }
  [[nodiscard]] DriverOperationResult start(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverOperationResult service(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverDiagnosticSnapshot diagnostics() const noexcept override { return {}; }
  [[nodiscard]] std::span<const MaintenanceOperation> maintenance_operations()
      const noexcept override {
    return {};
  }
  [[nodiscard]] OperationStatus maintain(MaintenanceOperation, MonotonicTimeMs) noexcept override {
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

[[nodiscard]] bool test_registration_contract() {
  SensorProviderRegistry registry;
  FakeProvider first({0, 0x61});
  FakeProvider second({0, 0x62});
  FakeProvider late({0, 0x63});
  if (!registry.providers().empty() ||
      registry.register_provider(first) != ProviderRegistryStatus::ok ||
      registry.register_provider(second) != ProviderRegistryStatus::ok ||
      registry.register_provider(first) != ProviderRegistryStatus::duplicate_provider ||
      registry.providers().size() != 2 || registry.providers()[0] != &first ||
      registry.providers()[1] != &second) {
    return false;
  }

  const auto no_candidate = registry.begin_probe({1, 0x62}, 0);
  return no_candidate.probe.state == ProbeState::no_match &&
         no_candidate.probe.status == OperationStatus::no_match &&
         no_candidate.attempted_provider_count == 0 &&
         registry.register_provider(late) == ProviderRegistryStatus::sealed;
}

[[nodiscard]] bool test_capacity_contract() {
  SensorProviderRegistry registry;
  std::array<FakeProvider, aqi::core::kMaximumSensorDriverProviders + 1> providers{};
  for (std::size_t index = 0; index < aqi::core::kMaximumSensorDriverProviders; ++index) {
    if (registry.register_provider(providers[index]) != ProviderRegistryStatus::ok) {
      return false;
    }
  }
  return registry.providers().size() == aqi::core::kMaximumSensorDriverProviders &&
         registry.register_provider(providers.back()) == ProviderRegistryStatus::capacity_exceeded;
}

[[nodiscard]] bool test_ordered_probe_and_failure_isolation() {
  constexpr ProbeEndpoint target{0, 0x62};
  FakeBus bus;
  FakeProvider skipped({0, 0x61}, FakeProbeBehavior::immediate_match);
  FakeProvider failed(target, FakeProbeBehavior::immediate_failure);
  FakeProvider negative(target, FakeProbeBehavior::pending_no_match);
  FakeProvider matched(target, FakeProbeBehavior::pending_match);
  SensorProviderRegistry registry;
  if (registry.register_provider(skipped) != ProviderRegistryStatus::ok ||
      registry.register_provider(failed) != ProviderRegistryStatus::ok ||
      registry.register_provider(negative) != ProviderRegistryStatus::ok ||
      registry.register_provider(matched) != ProviderRegistryStatus::ok ||
      registry.create(bus) != nullptr) {
    return false;
  }

  auto result = registry.begin_probe(target, 10);
  if (result.probe.state != ProbeState::pending || result.probe.next_action_ms != 15 ||
      result.attempted_provider_count != 2 || result.failed_provider_count != 1 ||
      skipped.begin_count() != 0 || failed.begin_count() != 1 || negative.begin_count() != 1 ||
      matched.begin_count() != 0) {
    return false;
  }

  result = registry.step_probe(bus, 15);
  if (result.probe.state != ProbeState::pending || result.attempted_provider_count != 3 ||
      result.failed_provider_count != 1 || negative.step_count() != 1 ||
      matched.begin_count() != 1 || registry.create(bus) != nullptr) {
    return false;
  }

  result = registry.step_probe(bus, 20);
  ISensorDriver* const driver = registry.create(bus);
  return result.probe.state == ProbeState::matched && result.probe.status == OperationStatus::ok &&
         result.matched_provider == &matched && result.attempted_provider_count == 3 &&
         result.failed_provider_count == 1 && matched.step_count() == 1 &&
         matched.create_count() == 1 && driver != nullptr &&
         driver->identity().address == target.address;
}

[[nodiscard]] bool test_terminal_failure_and_serialization() {
  constexpr ProbeEndpoint target{0, 0x62};
  FakeBus bus;
  FakeProvider failed(target, FakeProbeBehavior::pending_failure);
  SensorProviderRegistry registry;
  if (registry.register_provider(failed) != ProviderRegistryStatus::ok) {
    return false;
  }

  const auto pending = registry.begin_probe(target, 100);
  const auto overlapping = registry.begin_probe(target, 101);
  if (pending.probe.state != ProbeState::pending || overlapping.probe.state != ProbeState::failed ||
      overlapping.probe.status != OperationStatus::invalid_state || failed.begin_count() != 1) {
    return false;
  }

  const auto terminal = registry.step_probe(bus, pending.probe.next_action_ms);
  const auto invalid_step = registry.step_probe(bus, pending.probe.next_action_ms);
  return terminal.probe.state == ProbeState::failed &&
         terminal.probe.status == OperationStatus::bus_error &&
         terminal.attempted_provider_count == 1 && terminal.failed_provider_count == 1 &&
         terminal.matched_provider == nullptr && registry.create(bus) == nullptr &&
         invalid_step.probe.state == ProbeState::failed &&
         invalid_step.probe.status == OperationStatus::invalid_state;
}

}  // namespace

int main() {
  if (!test_registration_contract()) {
    return 1;
  }
  if (!test_capacity_contract()) {
    return 2;
  }
  if (!test_ordered_probe_and_failure_isolation()) {
    return 3;
  }
  return test_terminal_failure_and_serialization() ? 0 : 4;
}
