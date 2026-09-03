#include "enenra/core/driver_input.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using namespace enenra::core;

[[nodiscard]] SourceCapabilityDescriptor output_descriptor(const CapabilityId capability,
                                                           const std::string_view source_id) {
  const CapabilityDescriptor& metadata = capability_descriptor(capability);
  return {
      .capability = capability,
      .source_id = source_id,
      .value_type = metadata.value_type,
      .freshness_ms = 1000,
      .evidence_id = "test",
  };
}

[[nodiscard]] DriverInputDescriptor input_descriptor(
    const CapabilityId capability,
    const DriverInputRequirement requirement = DriverInputRequirement::optional,
    const DriverInputQualityPolicy quality_policy = DriverInputQualityPolicy::valid_only) {
  return {
      .capability = capability,
      .purpose = DriverInputPurpose::runtime_compensation,
      .requirement = requirement,
      .quality_policy = quality_policy,
      .maximum_age_ms = 100,
      .minimum_application_interval_ms = 50,
      .minimum_value = 300.0F,
      .maximum_value = 1200.0F,
  };
}

[[nodiscard]] Metric pressure_metric(const float value, const MonotonicTimeMs timestamp_ms,
                                     const MetricQuality quality = MetricQuality::valid,
                                     const std::uint64_t source_instance_id = 7) {
  return {
      .capability = CapabilityId::atmospheric_pressure,
      .value = MetricValue::from_float(value),
      .timestamp_ms = timestamp_ms,
      .quality = quality,
      .reason =
          quality == MetricQuality::valid ? QualityReason::none : QualityReason::input_degraded,
      .kind = MetricKind::canonical,
      .provenance = {.producer_id = "canonical_pressure",
                     .source_instance_id = source_instance_id,
                     .contributor_mask = capability_bit(CapabilityId::atmospheric_pressure)},
      .has_value = true,
  };
}

class FakeDriver final : public ISensorDriver {
 public:
  explicit FakeDriver(const std::uint64_t instance_id) noexcept
      : identity_{.driver_type = "fake",
                  .manufacturer = "test",
                  .model = "fake",
                  .manufacturer_serial = ManufacturerSerial::from_numeric(instance_id),
                  .bus_id = 0,
                  .address = static_cast<std::uint8_t>(instance_id),
                  .instance_id = instance_id} {}

  void add_output(const CapabilityId capability, const std::string_view source_id) noexcept {
    outputs_[output_count_] = output_descriptor(capability, source_id);
    ++output_count_;
  }

  void add_input(const DriverInputDescriptor descriptor) noexcept {
    inputs_[input_count_] = descriptor;
    diagnostics_[input_count_].capability = descriptor.capability;
    ++input_count_;
    diagnostic_count_ = input_count_;
  }

  void fail_next_update() noexcept { fail_next_update_ = true; }
  void leave_next_update_unchanged() noexcept { leave_next_update_unchanged_ = true; }
  void stage_next_update() noexcept { stage_next_update_ = true; }
  void omit_input_diagnostics() noexcept { diagnostic_count_ = 0U; }
  void set_state(const DriverState state) noexcept { state_ = state; }

  [[nodiscard]] const DriverIdentity& identity() const noexcept override { return identity_; }
  [[nodiscard]] std::span<const SourceCapabilityDescriptor> capabilities() const noexcept override {
    return {outputs_.data(), output_count_};
  }
  [[nodiscard]] const DriverTimingProfile& timing_profile() const noexcept override {
    return timing_;
  }
  [[nodiscard]] std::span<const DriverInputDescriptor> input_descriptors() const noexcept override {
    return {inputs_.data(), input_count_};
  }
  [[nodiscard]] DriverInputResult update_input(const DriverInputUpdate& update,
                                               const MonotonicTimeMs now_ms) noexcept override {
    ++update_count_;
    last_update_ = update;
    DriverInputDiagnostic& diagnostic = diagnostics_[diagnostic_index(update.capability)];
    diagnostic.last_application = DriverInputApplication::none;
    diagnostic.last_observed_ms = now_ms;
    diagnostic.last_result = operation_error(OperationStatus::ok, OperationContext::runtime_input);
    if (update.state != DriverInputState::pending) {
      diagnostic.state = update.state;
      return {.status = OperationStatus::ok, .state = update.state};
    }
    if (fail_next_update_) {
      fail_next_update_ = false;
      diagnostic.state = DriverInputState::apply_failed;
      diagnostic.last_result =
          operation_error(OperationStatus::timeout, OperationContext::runtime_input, 0x108U);
      return {.status = OperationStatus::timeout,
              .state = DriverInputState::apply_failed,
              .next_action_ms = now_ms + 25};
    }
    if (leave_next_update_unchanged_) {
      leave_next_update_unchanged_ = false;
      diagnostic.state = DriverInputState::active;
      diagnostic.last_application = DriverInputApplication::unchanged;
      return {.status = OperationStatus::ok,
              .state = DriverInputState::active,
              .application = DriverInputApplication::unchanged};
    }
    if (stage_next_update_) {
      stage_next_update_ = false;
      diagnostic.state = DriverInputState::pending;
      diagnostic.last_application = DriverInputApplication::staged;
      return {.state = DriverInputState::active, .application = DriverInputApplication::staged};
    }
    diagnostic.state = DriverInputState::active;
    diagnostic.last_applied_ms = now_ms;
    diagnostic.last_applied_provenance = update.metric.provenance;
    diagnostic.has_last_applied = true;
    diagnostic.last_application = DriverInputApplication::applied;
    ++application_count_;
    return {.status = OperationStatus::ok,
            .state = DriverInputState::active,
            .application = DriverInputApplication::applied};
  }
  [[nodiscard]] std::span<const DriverInputDiagnostic> input_diagnostics() const noexcept override {
    return {diagnostics_.data(), diagnostic_count_};
  }
  [[nodiscard]] DriverState state() const noexcept override { return state_; }
  [[nodiscard]] DriverOperationResult start(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverOperationResult service(MonotonicTimeMs) noexcept override { return {}; }
  [[nodiscard]] DriverDiagnosticSnapshot diagnostics() const noexcept override { return {}; }
  [[nodiscard]] std::span<const MaintenanceOperation> maintenance_operations()
      const noexcept override {
    return {};
  }
  [[nodiscard]] OperationStatus maintain(MaintenanceOperation, MonotonicTimeMs,
                                         const MaintenanceParameters) noexcept override {
    return OperationStatus::unsupported;
  }
  [[nodiscard]] DriverOperationResult shutdown(MonotonicTimeMs) noexcept override { return {}; }

  [[nodiscard]] std::size_t update_count() const noexcept { return update_count_; }
  [[nodiscard]] std::size_t application_count() const noexcept { return application_count_; }
  [[nodiscard]] const DriverInputUpdate& last_update() const noexcept { return last_update_; }

 private:
  [[nodiscard]] std::size_t diagnostic_index(const CapabilityId capability) const noexcept {
    for (std::size_t index = 0; index < input_count_; ++index) {
      if (inputs_[index].capability == capability) {
        return index;
      }
    }
    return 0;
  }

  static constexpr std::size_t kCapacity = 2;
  DriverIdentity identity_{};
  DriverTimingProfile timing_{};
  std::array<SourceCapabilityDescriptor, kCapacity> outputs_{};
  std::array<DriverInputDescriptor, kCapacity> inputs_{};
  std::array<DriverInputDiagnostic, kCapacity> diagnostics_{};
  DriverInputUpdate last_update_{};
  std::size_t output_count_{};
  std::size_t input_count_{};
  std::size_t diagnostic_count_{};
  std::size_t update_count_{};
  std::size_t application_count_{};
  DriverState state_{DriverState::operational};
  bool fail_next_update_{};
  bool leave_next_update_unchanged_{};
  bool stage_next_update_{};
};

TEST_CASE(
    "driver input graph orders producers before consumers and accepts absent optional inputs") {
  FakeDriver consumer(1);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  FakeDriver unrelated(2);
  unrelated.add_input(input_descriptor(CapabilityId::temperature));
  FakeDriver producer(3);
  producer.add_output(CapabilityId::atmospheric_pressure, "pressure_source");

  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(unrelated), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(producer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(producer), DriverInputGraphStatus::duplicate_driver);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);
  CHECK_EQ(graph.ordered_drivers().size(), 3);
  if (graph.ordered_drivers().size() == 3) {
    CHECK_EQ(graph.ordered_drivers()[0], &unrelated);
    CHECK_EQ(graph.ordered_drivers()[1], &producer);
    CHECK_EQ(graph.ordered_drivers()[2], &consumer);
  }
  CHECK_EQ(graph.binding_count(), 2);
  CHECK_EQ(graph.register_external_producer(CapabilityId::temperature),
           DriverInputGraphStatus::sealed);

  const DriverInputDispatchResult result = graph.dispatch({}, 10);
  CHECK_EQ(result.status, DriverInputGraphStatus::ok);
  CHECK_EQ(unrelated.last_update().state, DriverInputState::missing);
  CHECK_EQ(consumer.last_update().state, DriverInputState::missing);
}

TEST_CASE("driver input graph rejects invalid dependencies before runtime") {
  SUBCASE("invalid descriptor") {
    FakeDriver driver(1);
    DriverInputDescriptor invalid = input_descriptor(CapabilityId::atmospheric_pressure);
    invalid.maximum_age_ms = 0;
    driver.add_input(invalid);
    DriverInputGraph graph;
    CHECK_EQ(graph.register_driver(driver), DriverInputGraphStatus::ok);
    CHECK_EQ(graph.build().status, DriverInputGraphStatus::invalid_descriptor);
    CHECK_FALSE(graph.built());
  }

  SUBCASE("required producer is missing") {
    FakeDriver driver(1);
    driver.add_input(
        input_descriptor(CapabilityId::atmospheric_pressure, DriverInputRequirement::required));
    DriverInputGraph graph;
    CHECK_EQ(graph.register_driver(driver), DriverInputGraphStatus::ok);
    CHECK_EQ(graph.build().status, DriverInputGraphStatus::missing_required_producer);
  }

  SUBCASE("direct self dependency") {
    FakeDriver driver(1);
    driver.add_output(CapabilityId::atmospheric_pressure, "self_pressure");
    driver.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
    DriverInputGraph graph;
    CHECK_EQ(graph.register_driver(driver), DriverInputGraphStatus::ok);
    CHECK_EQ(graph.build().status, DriverInputGraphStatus::self_dependency);
  }

  SUBCASE("transitive cycle") {
    FakeDriver first(1);
    first.add_output(CapabilityId::temperature, "first_temperature");
    first.add_input(input_descriptor(CapabilityId::relative_humidity));
    FakeDriver second(2);
    second.add_output(CapabilityId::relative_humidity, "second_humidity");
    second.add_input(input_descriptor(CapabilityId::temperature));
    DriverInputGraph graph;
    CHECK_EQ(graph.register_driver(first), DriverInputGraphStatus::ok);
    CHECK_EQ(graph.register_driver(second), DriverInputGraphStatus::ok);
    CHECK_EQ(graph.build().status, DriverInputGraphStatus::cycle);
  }
}

TEST_CASE("driver input dispatcher coalesces and paces source-independent metrics") {
  FakeDriver consumer(1);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  Metric sample = pressure_metric(1000.0F, 990);
  auto result = graph.dispatch({&sample, 1}, 1000);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(consumer.application_count(), 1);
  CHECK_EQ(consumer.input_diagnostics()[0].state, DriverInputState::active);

  result = graph.dispatch({&sample, 1}, 1010);
  CHECK_EQ(result.applied_count, 0);
  CHECK_EQ(result.pending_count, 0);

  sample = pressure_metric(1001.0F, 1020);
  result = graph.dispatch({&sample, 1}, 1020);
  CHECK_EQ(result.pending_count, 1);
  CHECK(result.has_next_action);
  CHECK_EQ(result.next_action_ms, 1050);

  sample = pressure_metric(1002.0F, 1030);
  result = graph.dispatch({&sample, 1}, 1030);
  CHECK_EQ(result.pending_count, 1);
  result = graph.dispatch({&sample, 1}, 1050);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(consumer.application_count(), 2);
  CHECK_EQ(consumer.last_update().metric.value.float32_value, doctest::Approx(1002.0F));

  consumer.leave_next_update_unchanged();
  sample = pressure_metric(1002.0F, 1070);
  result = graph.dispatch({&sample, 1}, 1100);
  CHECK_EQ(result.applied_count, 0);
  CHECK_EQ(result.unchanged_count, 1);
  CHECK_EQ(consumer.application_count(), 2);
  CHECK_EQ(consumer.input_diagnostics()[0].last_application, DriverInputApplication::unchanged);

  sample = pressure_metric(1003.0F, 1150, MetricQuality::valid, 99);
  result = graph.dispatch({&sample, 1}, 1150);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(consumer.input_diagnostics()[0].last_applied_provenance.source_instance_id, 99);
}

TEST_CASE("SGP4X-005 staged input is consumed without claiming a physical application") {
  FakeDriver consumer(1);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);
  consumer.stage_next_update();
  const Metric sample = pressure_metric(1'000.0F, 990);
  const auto staged = graph.dispatch({&sample, 1}, 1'000);
  CHECK_EQ(staged.staged_count, 1U);
  CHECK_EQ(staged.applied_count, 0U);
  CHECK_EQ(staged.pending_count, 0U);
  CHECK_FALSE(consumer.input_diagnostics()[0].has_last_applied);
  CHECK_EQ(graph.dispatch({&sample, 1}, 1'001).staged_count, 0U);
  CHECK_EQ(to_string(DriverInputApplication::staged), "staged");
}

TEST_CASE("driver input dispatcher reapplies unchanged runtime input after reinitialization") {
  FakeDriver consumer(1);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  const Metric sample = pressure_metric(1000.0F, 990);
  auto result = graph.dispatch({&sample, 1}, 1000);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(consumer.application_count(), 1);

  consumer.set_state(DriverState::initializing);
  result = graph.dispatch({&sample, 1}, 1010);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(result.pending_count, 0);
  CHECK_EQ(consumer.application_count(), 2);
}

TEST_CASE("driver input dispatcher rejects ineligible data without blocking other inputs") {
  FakeDriver failing(1);
  failing.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  FakeDriver healthy(2);
  healthy.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(failing), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(healthy), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  Metric sample = pressure_metric(1000.0F, 1000);
  failing.fail_next_update();
  auto result = graph.dispatch({&sample, 1}, 1000);
  CHECK_EQ(result.failed_count, 1);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(result.pending_count, 1);
  CHECK_EQ(failing.input_diagnostics()[0].state, DriverInputState::apply_failed);
  CHECK_EQ(healthy.input_diagnostics()[0].state, DriverInputState::active);

  sample = pressure_metric(1300.0F, 1010);
  result = graph.dispatch({&sample, 1}, 1010);
  CHECK_EQ(result.rejected_count, 2);
  CHECK_EQ(failing.last_update().state, DriverInputState::rejected);
  CHECK_EQ(healthy.last_update().state, DriverInputState::rejected);

  sample = pressure_metric(1000.0F, 1000);
  result = graph.dispatch({&sample, 1}, 1200);
  CHECK_EQ(failing.last_update().state, DriverInputState::stale);
  CHECK_EQ(healthy.last_update().state, DriverInputState::stale);

  result = graph.dispatch({}, 1201);
  CHECK_EQ(result.status, DriverInputGraphStatus::ok);
  CHECK_EQ(failing.last_update().state, DriverInputState::missing);
  CHECK_EQ(healthy.last_update().state, DriverInputState::missing);
}

TEST_CASE("driver input quality policy can explicitly accept degraded canonical data") {
  FakeDriver strict(1);
  strict.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  FakeDriver tolerant(2);
  tolerant.add_input(input_descriptor(CapabilityId::atmospheric_pressure,
                                      DriverInputRequirement::optional,
                                      DriverInputQualityPolicy::valid_or_degraded));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(strict), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(tolerant), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  const Metric sample = pressure_metric(1000.0F, 1000, MetricQuality::degraded);
  const DriverInputDispatchResult result = graph.dispatch({&sample, 1}, 1000);
  CHECK_EQ(result.rejected_count, 1);
  CHECK_EQ(result.applied_count, 1);
  CHECK_EQ(strict.last_update().state, DriverInputState::rejected);
  CHECK_EQ(tolerant.last_update().state, DriverInputState::pending);
  CHECK_EQ(tolerant.input_diagnostics()[0].state, DriverInputState::active);
}

TEST_CASE("driver input diagnostics snapshot is complete and self-contained") {
  FakeDriver consumer(0x42U);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);

  DriverInputDiagnosticsSnapshot snapshot{};
  CHECK_EQ(graph.diagnostics_snapshot(10U, snapshot), DriverInputDiagnosticsStatus::not_built);
  CHECK(snapshot.inputs.empty());
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  const Metric sample = pressure_metric(1'005.0F, 20U, MetricQuality::valid, 0x99U);
  CHECK_EQ(graph.dispatch({&sample, 1U}, 25U).applied_count, 1U);
  CHECK_EQ(graph.diagnostics_snapshot(30U, snapshot), DriverInputDiagnosticsStatus::ok);
  CHECK_EQ(snapshot.captured_ms, 30U);
  CHECK_EQ(snapshot.inputs.size(), 1U);
  if (snapshot.inputs.size() == 1U) {
    const DriverInputDiagnosticRecord& record = snapshot.inputs[0];
    CHECK_EQ(record.target.instance_id, 0x42U);
    CHECK_EQ(record.descriptor.capability, CapabilityId::atmospheric_pressure);
    CHECK_EQ(record.diagnostic.state, DriverInputState::active);
    CHECK_EQ(record.diagnostic.last_result.status, OperationStatus::ok);
    CHECK_EQ(record.diagnostic.last_result.context, OperationContext::runtime_input);
    CHECK(record.diagnostic.has_last_applied);
    CHECK_EQ(record.diagnostic.last_applied_ms, 25U);
    CHECK_EQ(record.diagnostic.last_applied_provenance.producer_id, "canonical_pressure");
    CHECK_EQ(record.diagnostic.last_applied_provenance.source_instance_id, 0x99U);
  }
}

TEST_CASE("driver input diagnostics rejects an inconsistent driver view") {
  FakeDriver consumer(1U);
  consumer.add_input(input_descriptor(CapabilityId::atmospheric_pressure));
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(consumer), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_external_producer(CapabilityId::atmospheric_pressure),
           DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);
  consumer.omit_input_diagnostics();

  DriverInputDiagnosticsSnapshot snapshot{};
  CHECK_EQ(graph.diagnostics_snapshot(100U, snapshot),
           DriverInputDiagnosticsStatus::inconsistent_driver_contract);
  CHECK(snapshot.inputs.empty());
}

TEST_CASE("driver input diagnostics accepts a built profile without inputs") {
  FakeDriver driver(1U);
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(driver), DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);

  DriverInputDiagnosticsSnapshot snapshot{};
  CHECK_EQ(graph.diagnostics_snapshot(123U, snapshot), DriverInputDiagnosticsStatus::ok);
  CHECK_EQ(snapshot.captured_ms, 123U);
  CHECK(snapshot.inputs.empty());
}

}  // namespace
