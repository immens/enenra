#include "aqi/core/station_model.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

namespace {

using aqi::core::AttentionSnapshot;
using aqi::core::CapabilityId;
using aqi::core::DriverIdentity;
using aqi::core::DriverState;
using aqi::core::Metric;
using aqi::core::MetricKind;
using aqi::core::MetricProvenance;
using aqi::core::MetricQuality;
using aqi::core::MetricValue;
using aqi::core::QualityReason;
using aqi::core::StationModel;
using aqi::core::StationModelStatus;

[[nodiscard]] constexpr DriverIdentity identity(const std::uint64_t instance_id) noexcept {
  return {
      .driver_type = "fake_sensor",
      .manufacturer = "Test",
      .model = "Fake",
      .manufacturer_serial = aqi::core::ManufacturerSerial::from_numeric(instance_id),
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

  model.begin(1'000, attention);
  CHECK_EQ(model.current(), nullptr);
  CHECK_EQ(model.add_device(identity(11), {.state = DriverState::operational}),
           StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(22), {.state = DriverState::degraded}),
           StationModelStatus::ok);
  CHECK_EQ(model.add_canonical(canonical_temperature(23.5F)), StationModelStatus::ok);
  CHECK_EQ(model.finish(2U, 1U), StationModelStatus::ok);

  const aqi::core::StationSnapshot* const snapshot = model.current();
  CHECK(snapshot != nullptr);
  if (snapshot == nullptr) {
    return;
  }
  CHECK_EQ(snapshot->created_at_ms, 1'000);
  CHECK_EQ(snapshot->devices.size(), 2);
  CHECK_EQ(snapshot->canonical_metrics.size(), 1);
  CHECK(snapshot->attention.overall.has_level);
  const aqi::core::StationDeviceSnapshot* const device = snapshot->find_device(22);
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
  model.begin(1'000, {});
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::ok);
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::duplicate_device);
  CHECK_EQ(model.current(), nullptr);
  CHECK_EQ(model.finish(1U, 0U), StationModelStatus::invalid_state);

  model.begin(2'000, {});
  Metric invalid = canonical_temperature(23.5F);
  invalid.kind = MetricKind::raw;
  CHECK_EQ(model.add_canonical(invalid), StationModelStatus::invalid_metric);
  CHECK_EQ(model.current(), nullptr);

  model.begin(3'000, {});
  CHECK_EQ(model.add_canonical(canonical_temperature(23.5F)), StationModelStatus::ok);
  CHECK_EQ(model.add_canonical(canonical_temperature(24.0F)), StationModelStatus::duplicate_metric);
  CHECK_EQ(model.current(), nullptr);
}

TEST_CASE("station model rejects an incomplete generation") {
  StationModel model;
  model.begin(1'000, {});
  CHECK_EQ(model.add_device(identity(11), {}), StationModelStatus::ok);
  CHECK_EQ(model.finish(1U, 1U), StationModelStatus::incomplete_snapshot);
  CHECK_EQ(model.current(), nullptr);
}

TEST_CASE("station model enforces the fixed device bound and replaces prior generations") {
  StationModel model;
  model.begin(1'000, {});
  for (std::size_t index = 0; index < aqi::core::kSensorDriverCapacity; ++index) {
    CHECK_EQ(model.add_device(identity(index + 1U), {}), StationModelStatus::ok);
  }
  CHECK_EQ(model.add_device(identity(aqi::core::kSensorDriverCapacity + 1U), {}),
           StationModelStatus::device_capacity_exceeded);
  CHECK_EQ(model.current(), nullptr);

  model.begin(2'000, {});
  CHECK_EQ(model.add_device(identity(99), {.state = DriverState::operational}),
           StationModelStatus::ok);
  CHECK_EQ(model.finish(1U, 0U), StationModelStatus::ok);
  const aqi::core::StationSnapshot* const snapshot = model.current();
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
