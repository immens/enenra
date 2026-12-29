#include <tuple>
#include <type_traits>

#include "enenra/core/driver_input.h"
#include "sensor_bus.h"
#include "station/source_preferences.h"

namespace contract {
namespace {
using namespace enenra::core;

// Keep owned copies so a driver mutating a descriptor in place cannot change the reference.
template <typename Descriptor, typename Copy>
auto snapshot(std::span<const Descriptor> entries, Copy copy) {
  std::vector<std::invoke_result_t<Copy, const Descriptor&>> result;
  for (const auto& entry : entries) result.push_back(copy(entry));
  return result;
}

auto describe(const ISensorDriver& driver) {
  auto outputs = snapshot(driver.capabilities(), [](const auto& d) {
    return std::tuple{d.capability, std::string(d.source_id), d.value_type, d.freshness_ms,
                      std::string(d.evidence_id)};
  });
  auto inputs = snapshot(driver.input_descriptors(), [](const auto& d) {
    return std::tuple{d.contract_version,
                      d.capability,
                      d.purpose,
                      d.requirement,
                      d.quality_policy,
                      d.maximum_age_ms,
                      d.minimum_application_interval_ms,
                      d.minimum_value,
                      d.maximum_value};
  });
  return std::pair{std::move(outputs), std::move(inputs)};
}

ProbeResult probe(ISensorDriverProvider& provider, ProbeEndpoint endpoint, SensorBus& bus,
                  MonotonicTimeMs& now) {
  auto result = provider.begin_probe(endpoint, now);
  for (unsigned i = 0; i < 24 && result.state == ProbeState::pending; ++i) {
    CHECK_GE(result.next_action_ms, now);
    now = result.next_action_ms;
    const auto before = bus.calls;
    result = provider.step_probe(bus, now);
    CHECK_LE(bus.calls - before, 2U);
  }
  CHECK_NE(result.state, ProbeState::pending);
  return result;
}

void check_fresh(ISensorDriver& driver) {
  CHECK_EQ(driver.state(), DriverState::detected);
  CHECK_FALSE(driver.diagnostics().has_success);
  CHECK_EQ(driver.input_diagnostics().size(), driver.input_descriptors().size());
  for (const auto& input : driver.input_diagnostics()) {
    CHECK_FALSE(input.has_last_applied);
    CHECK_EQ(input.state, DriverInputState::missing);
  }
}

struct Run {
  ISensorDriver& driver;
  SensorBus& bus;
  MonotonicTimeMs now;
  MonotonicTimeMs next{};

  DriverOperationResult step() {
    CHECK_GE(next, now);
    CHECK_LE(next - now, 60'000U);
    const auto before = bus.calls;
    if (next > now) {
      const auto early = driver.service(next - 1);
      CHECK(early.metrics.empty());
      CHECK_EQ(bus.calls, before);
    }
    now = next;
    const auto result = driver.service(now);
    CHECK_LE(bus.calls - before, 2U);
    CHECK_EQ(driver.diagnostics().state, driver.state());
    next = result.next_action_ms;
    return result;
  }

  bool acquire() {
    // SCD30 polls once per second throughout its two-minute warm-up.
    // Allow three calls per poll plus initialization and recovery.
    for (unsigned i = 0; i < 400; ++i) {
      const auto result = step();
      if (result.metrics.empty() || driver.state() != DriverState::operational) continue;
      const auto diagnostics = driver.diagnostics();
      CHECK(diagnostics.has_success);
      CHECK_EQ(diagnostics.last_success_ms, now);
      CHECK_EQ(diagnostics.consecutive_errors, 0U);
      CapabilityMask seen{};
      for (const auto& metric : result.metrics) {
        CHECK(metric.has_value);
        CHECK_EQ(metric.kind, MetricKind::raw);
        CHECK_EQ(metric.timestamp_ms, now);
        CHECK_EQ(metric.provenance.source_instance_id, driver.identity().instance_id);
        CHECK_EQ(metric.value.type, capability_descriptor(metric.capability).value_type);
        CHECK_EQ(seen & capability_bit(metric.capability), 0U);
        seen |= capability_bit(metric.capability);
      }
      CapabilityMask declared{};
      for (const auto& output : driver.capabilities())
        declared |= capability_bit(output.capability);
      CHECK_EQ(seen, declared);
      return true;
    }
    FAIL_CHECK("No operational sample within 400 service steps");
    return false;
  }

  void fault(SensorBus::Fault fault, unsigned count) {
    const auto previous = driver.diagnostics();
    const auto samples = bus.samples;
    bus.fault = fault;
    for (unsigned i = 0; i < 10 && bus.samples == samples; ++i) {
      const auto result = step();
      CHECK(result.metrics.empty());
    }
    bus.fault = SensorBus::Fault::none;
    CHECK_EQ(bus.samples, samples + 1);
    const auto diag = driver.diagnostics();
    CHECK_EQ(diag.acquisition_error_count, previous.acquisition_error_count + 1);
    CHECK_EQ(diag.consecutive_errors, count);
    CHECK(diag.has_acquisition_error);
    CHECK_EQ(diag.last_acquisition_error_ms, now);
    CHECK_EQ(diag.last_success_ms, previous.last_success_ms);
    const auto error = diag.last_acquisition_error;
    CHECK_EQ(error.context, OperationContext::measurement);
    if (fault == SensorBus::Fault::malformed) {
      CHECK((error.status == OperationStatus::checksum_mismatch ||
             error.status == OperationStatus::invalid_measurement ||
             error.status == OperationStatus::measurement_below_range ||
             error.status == OperationStatus::measurement_above_range));
    } else {
      CHECK_EQ(error.status, fault == SensorBus::Fault::timeout ? OperationStatus::timeout
                                                                : OperationStatus::nack);
      CHECK_EQ(error.detail, 0xBADU);
      CHECK((error.operation == IoOperation::read || error.operation == IoOperation::write_read));
    }
  }
};

void check_unsupported(Run& run) {
  const auto before = run.bus.calls;
  for (unsigned i = 1; i < static_cast<unsigned>(MaintenanceOperation::count); ++i) {
    const auto operation = static_cast<MaintenanceOperation>(i);
    const auto supported = run.driver.maintenance_operations();
    if (std::ranges::find(supported, operation) == supported.end()) {
      CHECK_EQ(run.driver.maintain(operation, run.now), OperationStatus::unsupported);
    }
  }
  CHECK_EQ(run.bus.calls, before);
  CHECK_EQ(run.driver.state(), DriverState::operational);
}

void inputs(Run& run) {
  auto& driver = run.driver;
  DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(driver), DriverInputGraphStatus::ok);
  std::vector<Metric> metrics;
  for (const auto& input : driver.input_descriptors()) {
    CHECK_EQ(input.contract_version, kDriverInputContractVersion);
    CHECK_EQ(input.requirement, DriverInputRequirement::optional);
    CHECK_EQ(input.purpose, DriverInputPurpose::runtime_compensation);
    CHECK_GT(input.maximum_age_ms, 0U);
    CHECK_EQ(graph.register_external_producer(input.capability), DriverInputGraphStatus::ok);
    Metric metric{.capability = input.capability,
                  .value = MetricValue::from_float(input.maximum_value + 1.0F),
                  .timestamp_ms = run.now,
                  .quality = MetricQuality::valid,
                  .reason = QualityReason::none,
                  .kind = input.capability == CapabilityId::absolute_humidity
                              ? MetricKind::derived
                              : MetricKind::canonical,
                  .provenance = {.producer_id = "fixture", .source_instance_id = 1234},
                  .has_value = true};
    const auto before = run.bus.calls;
    const auto bad = driver.update_input(
        {.capability = input.capability, .state = DriverInputState::pending, .metric = metric},
        run.now);
    CHECK_EQ(bad.state, DriverInputState::rejected);
    CHECK_EQ(bad.status, OperationStatus::invalid_argument);
    CHECK_EQ(run.bus.calls, before);
    metric.value = MetricValue::from_float((input.maximum_value + input.minimum_value) / 2);
    metrics.push_back(metric);
  }
  if (metrics.empty()) {
    const auto before = run.bus.calls;
    CHECK_EQ(driver.update_input({}, run.now).status, OperationStatus::unsupported);
    CHECK_EQ(run.bus.calls, before);
    return;
  }
  CHECK_EQ(graph.build().status, DriverInputGraphStatus::ok);
  const auto before = run.bus.calls;
  const auto result = graph.dispatch(metrics, run.now);
  CHECK_EQ(result.applied_count + result.staged_count, metrics.size());
  CHECK_EQ(run.bus.calls - before, result.applied_count);
  if (result.staged_count > 0) {
    CHECK(run.acquire());
  } else {
    const auto interval = driver.input_descriptors().front().minimum_application_interval_ms;
    CHECK_GT(interval, 1U);
    metrics.front().value.float32_value += 1;
    metrics.front().timestamp_ms++;
    const auto early = graph.dispatch(metrics, run.now + 1);
    CHECK_EQ(early.pending_count, 1U);
    CHECK_EQ(early.next_action_ms, run.now + interval);
    CHECK_EQ(run.bus.calls - before, result.applied_count);
  }
  for (const auto& diag : driver.input_diagnostics()) {
    CHECK(diag.has_last_applied);
    CHECK_EQ(diag.last_application, DriverInputApplication::applied);
    CHECK_EQ(diag.last_applied_provenance.source_instance_id, 1234U);
  }
}
}  // namespace

void Suite::verify(enenra::core::ISensorDriverProvider& provider, const Device& device) {
  using namespace enenra::core;
  INFO(device.model);
  SensorBus bus(device);
  MonotonicTimeMs now = 100;
  const ProbeEndpoint endpoint{0, device.address};
  CHECK(std::ranges::any_of(provider.endpoints(), [&](auto p) {
    return p.address == endpoint.address && p.bus_id == endpoint.bus_id;
  }));
  CHECK_EQ(provider.create(bus), nullptr);
  const auto absent = probe(provider, endpoint, bus, now);
  CHECK((absent.state == ProbeState::failed || absent.state == ProbeState::no_match));
  CHECK_EQ(provider.create(bus), nullptr);
  provider.reset();
  bus.present = true;
  const auto found = probe(provider, endpoint, bus, now);
  CHECK_EQ(found.state, ProbeState::matched);
  CHECK_EQ(found.identity.model, device.model);
  auto* driver = provider.create(bus);
  CHECK_NE(driver, nullptr);
  if (!driver) return;
  check_fresh(*driver);
  CHECK_EQ(driver->identity().instance_id, found.identity.instance_id);
  CHECK_EQ(driver->identity().address, device.address);
  const auto caps = driver->capabilities();
  const auto descriptors = driver->input_descriptors();
  const auto initial = describe(*driver);
  const auto check_descriptors = [&] {
    CHECK_EQ(driver->capabilities().data(), caps.data());
    CHECK_EQ(driver->input_descriptors().data(), descriptors.data());
    CHECK(describe(*driver) == initial);
  };
  CHECK_EQ(caps.size(), device.outputs);
  CHECK_EQ(descriptors.size(), device.inputs);
  for (const auto& cap : caps) {
    CHECK_FALSE(cap.source_id.empty());
    CHECK(enenra::station::profile::source_preference_rank(cap.capability, cap.source_id)
              .has_value());
    CHECK(sources.emplace(cap.source_id).second);
    CHECK_EQ(cap.value_type, capability_descriptor(cap.capability).value_type);
    CHECK_GT(cap.freshness_ms, 0U);
  }
  const auto before = bus.calls;
  Run run{*driver, bus, now, driver->start(now).next_action_ms};
  CHECK_LE(bus.calls - before, 2U);
  CHECK_EQ(driver->state(), DriverState::initializing);
  if (!run.acquire()) return;
  check_unsupported(run);
  inputs(run);
  check_descriptors();
  run.fault(SensorBus::Fault::malformed, 1);
  run.fault(SensorBus::Fault::timeout, 2);
  run.fault(SensorBus::Fault::nack, 3);
  CHECK_EQ(driver->state(), DriverState::degraded);
  check_descriptors();
  CHECK_GE(run.next, run.now + driver->timing_profile().recovery_delays_ms[0]);
  if (!run.acquire()) return;
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 3U);
  // The same compensation must reach the reinitialized sensor again.
  inputs(run);
  check_descriptors();
  const auto before_shutdown = bus.calls;
  CHECK_EQ(driver->shutdown(run.now).status, OperationStatus::ok);
  CHECK_LE(bus.calls - before_shutdown, 1U);
  CHECK_EQ(driver->state(), DriverState::unavailable);
  const auto stopped = bus.calls;
  const auto idle = driver->service(run.now);
  CHECK_EQ(idle.status, OperationStatus::invalid_state);
  CHECK(idle.metrics.empty());
  CHECK_EQ(bus.calls, stopped);
  check_descriptors();
  provider.reset();
  CHECK_EQ(provider.create(bus), nullptr);
  CHECK_EQ(probe(provider, endpoint, bus, run.now).state, ProbeState::matched);
  auto* fresh = provider.create(bus);
  CHECK_NE(fresh, nullptr);
  if (fresh) check_fresh(*fresh);
  provider.reset();
}
}  // namespace contract
