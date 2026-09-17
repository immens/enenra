#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <string_view>

#include "enenra/core/build_identity.h"
#include "enenra/core/metric.h"
#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

TEST_CASE("host scaffold exposes the project identity") {
  static_assert(__cplusplus >= 202002L, "Project-owned host code requires C++20");

  constexpr std::string_view expected_name = "enenra";
  CHECK_EQ(enenra::core::project_name(), expected_name);
}

TEST_CASE("SGP4X-002 gas indices retain their own unit and exclude blackout zero") {
  using namespace enenra::core;
  for (const auto capability : {CapabilityId::voc_index, CapabilityId::nox_index}) {
    CHECK_EQ(capability_descriptor(capability).unit, CanonicalUnit::index_points);
    CHECK_EQ(to_string(capability_descriptor(capability).unit), "index_points");
    CHECK_FALSE(metric_value_is_valid_for_capability(capability, MetricValue::from_uint32(0)));
    CHECK(metric_value_is_valid_for_capability(capability, MetricValue::from_uint32(1)));
    CHECK(metric_value_is_valid_for_capability(capability, MetricValue::from_uint32(500)));
    CHECK_FALSE(metric_value_is_valid_for_capability(capability, MetricValue::from_uint32(501)));
    CHECK_FALSE(metric_value_is_valid_for_capability(capability, MetricValue::from_float(100)));
  }
}

TEST_CASE("SFA4X-002 formaldehyde has an independent ppb scalar contract") {
  using namespace enenra::core;
  CHECK_EQ(capability_descriptor(CapabilityId::formaldehyde).unit,
           CanonicalUnit::parts_per_billion);
  CHECK_EQ(to_string(CapabilityId::formaldehyde), "formaldehyde");
  CHECK(metric_value_is_valid_for_capability(CapabilityId::formaldehyde,
                                             MetricValue::from_float(0.0F)));
  CHECK_FALSE(metric_value_is_valid_for_capability(CapabilityId::formaldehyde,
                                                   MetricValue::from_float(-0.1F)));
  CHECK_FALSE(metric_value_is_valid_for_capability(CapabilityId::formaldehyde,
                                                   MetricValue::from_uint32(1U)));
}

TEST_CASE("host composition exposes one complete sensor capacity profile") {
  CHECK_EQ(enenra::core::kSensorProviderCapacity, 8);
  CHECK_EQ(enenra::core::kSensorDriverCapacity, 8);
  CHECK_EQ(enenra::core::kSensorEndpointCapacity, 11);
  CHECK_EQ(enenra::core::kSensorSourceCapacity, 26);
  CHECK_EQ(enenra::core::kDriverInputCapacity, 5);
  CHECK_EQ(enenra::core::kExternalInputProducerCapacity, 5);
  CHECK_EQ(enenra::core::kAcceptedInventoryCapacity, 8);
}

TEST_CASE("monotonic arithmetic saturates instead of wrapping deadlines") {
  using enenra::core::monotonic_deadline_after;
  using enenra::core::monotonic_elapsed;
  using enenra::core::MonotonicTimeMs;

  constexpr MonotonicTimeMs maximum = std::numeric_limits<MonotonicTimeMs>::max();
  CHECK_EQ(monotonic_deadline_after(0, 0), 0);
  CHECK_EQ(monotonic_deadline_after(1'000, 250), 1'250);
  CHECK_EQ(monotonic_deadline_after(maximum - 10, 10), maximum);
  CHECK_EQ(monotonic_deadline_after(maximum - 10, 11), maximum);
  CHECK_EQ(monotonic_elapsed(1'250, 1'000), 250);
  CHECK_EQ(monotonic_elapsed(1'000, 1'250), maximum);
}

TEST_CASE("I2C transport operation and detail survive common error mapping") {
  constexpr std::uint32_t native_detail = 0xA5A5'0107U;
  const enenra::core::OperationError error = enenra::core::map_io_error(
      {enenra::core::IoStatus::nack, native_detail, enenra::core::IoOperation::read},
      enenra::core::OperationContext::measurement);

  CHECK_EQ(error.status, enenra::core::OperationStatus::nack);
  CHECK_EQ(error.context, enenra::core::OperationContext::measurement);
  CHECK_EQ(error.operation, enenra::core::IoOperation::read);
  CHECK_EQ(enenra::core::to_string(error.operation), "read");
  CHECK_EQ(error.detail, native_detail);
}
