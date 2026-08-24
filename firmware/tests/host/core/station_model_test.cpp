#include "enenra/core/station_model.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

namespace {

using enenra::core::AttentionSnapshot;
using enenra::core::CapabilityId;
using enenra::core::DriverIdentity;
using enenra::core::DriverState;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricProvenance;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::QualityReason;
using enenra::core::StationModel;
using enenra::core::StationModelStatus;

[[nodiscard]] constexpr DriverIdentity identity(const std::uint64_t instance_id) noexcept {
  return {
      .driver_type = "fake_sensor",
      .manufacturer = "Test",
      .model = "Fake",
      .manufacturer_serial = enenra::core::ManufacturerSerial::from_numeric(instance_id),
      .firmware_version = {},
      .bus_id = 0,
      .address = 0x40,
      .instance_id = instance_id,
  };
}

[[nodiscard]] constexpr Metric canonical_temperature(const float value) noexcept {
  return {
      .capability = CapabilityId::temperature,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 900,
      .quality = MetricQuality::degraded,
      .reason = QualityReason::warming_up,
      .kind = MetricKind::canonical,
      .provenance = MetricProvenance{"fake_sensor", 11, 0},
      .has_value = true,
  };
}

}  // namespace

TEST_CASE("station model publishes one complete multi-device generation") {
  StationModel model;
  AttentionSnapshot attention{};
  attention.evaluated_at_ms = 1'000;
  attention.overall.has_level = true;

  CHECK_EQ(model.begin(
               {.generation = 7U,
                .created_at_ms = 1'000,
                .expected_capabilities = enenra::core::capability_bit(CapabilityId::temperature)},
               attention),
           StationModelStatus::ok);
  CHECK_EQ(model.current(), nullptr);
  CHECK_EQ(model.add_device(identity(11), {.state = DriverState::operational}),
           StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(22), {.state = DriverState::degraded}),
           StationModelStatus::ok);
  CHECK_EQ(model.add_canonical(canonical_temperature(23.5F)), StationModelStatus::ok);
  CHECK_EQ(model.finish(2U, 1U), StationModelStatus::ok);

  const enenra::core::StationSnapshot* const snapshot = model.current();
  CHECK(snapshot != nullptr);
  if (snapshot == nullptr) {
    return;
  }
  CHECK_EQ(snapshot->generation, 7U);
  CHECK_EQ(snapshot->created_at_ms, 1'000);
  CHECK_EQ(snapshot->devices.size(), 2);
  CHECK_EQ(snapshot->canonical_metrics.size(), 1);
  CHECK(snapshot->attention.overall.has_level);
  const enenra::core::StationDeviceSnapshot* const device = snapshot->find_device(22);
  CHECK(device != nullptr);
  const Metric* const temperature = snapshot->find_canonical(CapabilityId::temperature);
  CHECK(temperature != nullptr);
  if (device == nullptr || temperature == nullptr) {
    return;
  }
  CHECK_EQ(device->health.state, DriverState::degraded);
  CHECK_EQ(temperature->quality, MetricQuality::degraded);
  CHECK_EQ(temperature->reason, QualityReason::warming_up);
  CHECK_EQ(temperature->provenance.source_instance_id, 11);
}

TEST_CASE("station model rejects duplicate and invalid input without publishing partial data") {
  StationModel model;
  CHECK_EQ(model.begin({.created_at_ms = 1'000}, {}), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::duplicate_device);
  CHECK_EQ(model.current(), nullptr);
  CHECK_EQ(model.finish(1U, 0U), StationModelStatus::invalid_state);

  CHECK_EQ(model.begin(
               {.created_at_ms = 2'000,
                .expected_capabilities = enenra::core::capability_bit(CapabilityId::temperature)},
               {}),
           StationModelStatus::ok);
  Metric invalid = canonical_temperature(23.5F);
  invalid.kind = MetricKind::raw;
  CHECK_EQ(model.add_canonical(invalid), StationModelStatus::invalid_metric);
  CHECK_EQ(model.current(), nullptr);

  CHECK_EQ(model.begin(
               {.created_at_ms = 3'000,
                .expected_capabilities = enenra::core::capability_bit(CapabilityId::temperature)},
               {}),
           StationModelStatus::ok);
  CHECK_EQ(model.add_canonical(canonical_temperature(23.5F)), StationModelStatus::ok);
  CHECK_EQ(model.add_canonical(canonical_temperature(24.0F)), StationModelStatus::duplicate_metric);
  CHECK_EQ(model.current(), nullptr);
}

TEST_CASE("station model rejects an incomplete generation") {
  StationModel model;
  CHECK_EQ(model.begin({.created_at_ms = 1'000}, {}), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::ok);
  CHECK_EQ(model.finish(1U, 1U), StationModelStatus::incomplete_snapshot);
  CHECK_EQ(model.current(), nullptr);
}

TEST_CASE("station model enforces the fixed device bound and replaces prior generations") {
  StationModel model;
  CHECK_EQ(model.begin({.created_at_ms = 1'000}, {}), StationModelStatus::ok);
  for (std::size_t index = 0; index < enenra::core::kAcceptedInventoryCapacity; ++index) {
    CHECK_EQ(model.add_device(identity(index + 1U), {}), StationModelStatus::ok);
  }
  CHECK_EQ(model.add_device(identity(enenra::core::kAcceptedInventoryCapacity + 1U), {}),
           StationModelStatus::device_capacity_exceeded);
  CHECK_EQ(model.current(), nullptr);

  CHECK_EQ(model.begin({.created_at_ms = 2'000}, {}), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(99), {.state = DriverState::operational}),
           StationModelStatus::ok);
  CHECK_EQ(model.finish(1U, 0U), StationModelStatus::ok);
  const enenra::core::StationSnapshot* const snapshot = model.current();
  CHECK(snapshot != nullptr);
  if (snapshot == nullptr) {
    return;
  }
  CHECK_EQ(snapshot->created_at_ms, 2'000);
  CHECK_EQ(snapshot->devices.size(), 1);
  CHECK_EQ(snapshot->canonical_metrics.size(), 0);

  model.invalidate();
  CHECK_EQ(model.current(), nullptr);
}

TEST_CASE("station model retains accepted missing hardware and its expected capability") {
  StationModel model;
  const enenra::core::CapabilityMask expected =
      enenra::core::capability_bit(CapabilityId::temperature);
  CHECK_EQ(model.begin({.created_at_ms = 1'000, .expected_capabilities = expected}, {}),
           StationModelStatus::ok);
  enenra::core::DriverDiagnosticSnapshot unavailable{};
  unavailable.state = DriverState::unavailable;
  unavailable.last_error = enenra::core::operation_error(enenra::core::OperationStatus::no_match,
                                                         enenra::core::OperationContext::identity);
  CHECK_EQ(model.add_device(identity(11), unavailable), StationModelStatus::ok);
  Metric metric = canonical_temperature(0.0F);
  metric.has_value = false;
  metric.quality = MetricQuality::unavailable;
  metric.reason = QualityReason::input_unavailable;
  CHECK_EQ(model.add_canonical(metric), StationModelStatus::ok);
  CHECK_EQ(model.finish(1U, 1U), StationModelStatus::ok);

  const enenra::core::StationSnapshot* const snapshot = model.current();
  CHECK(snapshot != nullptr);
  if (snapshot == nullptr) {
    return;
  }
  CHECK_EQ(snapshot->expected_capabilities, expected);
  CHECK_EQ(snapshot->devices[0].health.state, DriverState::unavailable);
  CHECK_EQ(snapshot->canonical_metrics[0].quality, MetricQuality::unavailable);
}

TEST_CASE("station model keeps a missing-device fault when a fallback source is current") {
  StationModel model;
  const enenra::core::CapabilityMask expected =
      enenra::core::capability_bit(CapabilityId::temperature);
  CHECK_EQ(model.begin({.created_at_ms = 1'000, .expected_capabilities = expected}, {}),
           StationModelStatus::ok);
  enenra::core::DriverDiagnosticSnapshot unavailable{};
  unavailable.state = DriverState::unavailable;
  unavailable.last_error = enenra::core::operation_error(enenra::core::OperationStatus::no_match,
                                                         enenra::core::OperationContext::identity);
  CHECK_EQ(model.add_device(identity(11), unavailable), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(22), {.state = DriverState::operational}),
           StationModelStatus::ok);
  Metric fallback = canonical_temperature(22.5F);
  fallback.quality = MetricQuality::valid;
  fallback.reason = QualityReason::none;
  fallback.provenance.source_instance_id = 22;
  CHECK_EQ(model.add_canonical(fallback), StationModelStatus::ok);
  CHECK_EQ(model.finish(2U, 1U), StationModelStatus::ok);

  const enenra::core::StationSnapshot* const snapshot = model.current();
  CHECK(snapshot != nullptr);
  if (snapshot == nullptr) {
    return;
  }
  const auto* const missing = snapshot->find_device(11);
  const auto* const temperature = snapshot->find_canonical(CapabilityId::temperature);
  CHECK(missing != nullptr);
  CHECK(temperature != nullptr);
  if (missing == nullptr || temperature == nullptr) {
    return;
  }
  CHECK_EQ(missing->health.state, DriverState::unavailable);
  CHECK_EQ(temperature->quality, MetricQuality::valid);
  CHECK_EQ(temperature->provenance.source_instance_id, 22);
}
