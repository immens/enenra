#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <string_view>

#include "aqi/core/build_identity.h"
#include "aqi/core/metric.h"
#include "aqi/core/profile_capacity.h"
#include "aqi/core/sensor_driver.h"

TEST_CASE("host scaffold exposes the project identity") {
  static_assert(__cplusplus >= 202002L, "Project-owned host code requires C++20");

  constexpr std::string_view expected_name = "esp32-aqi-station";
  CHECK_EQ(aqi::core::project_name(), expected_name);
}

TEST_CASE("host composition exposes one complete sensor capacity profile") {
  CHECK_EQ(aqi::core::kSensorProviderCapacity, 5);
  CHECK_EQ(aqi::core::kSensorDriverCapacity, 5);
  CHECK_EQ(aqi::core::kSensorEndpointCapacity, 6);
  CHECK_EQ(aqi::core::kSensorSourceCapacity, 21);
  CHECK_EQ(aqi::core::kDriverInputCapacity, 3);
  CHECK_EQ(aqi::core::kExternalInputProducerCapacity, 3);
  CHECK_EQ(aqi::core::kAcceptedInventoryCapacity, 5);
}

TEST_CASE("monotonic arithmetic saturates instead of wrapping deadlines") {
  using aqi::core::monotonic_deadline_after;
  using aqi::core::monotonic_elapsed;
  using aqi::core::MonotonicTimeMs;

  constexpr MonotonicTimeMs maximum = std::numeric_limits<MonotonicTimeMs>::max();
  CHECK_EQ(monotonic_deadline_after(0, 0), 0);
  CHECK_EQ(monotonic_deadline_after(1'000, 250), 1'250);
  CHECK_EQ(monotonic_deadline_after(maximum - 10, 10), maximum);
  CHECK_EQ(monotonic_deadline_after(maximum - 10, 11), maximum);
  CHECK_EQ(monotonic_elapsed(1'250, 1'000), 250);
  CHECK_EQ(monotonic_elapsed(1'000, 1'250), maximum);
}

TEST_CASE("I2C transport detail survives common error mapping") {
  constexpr std::uint32_t native_detail = 0xA5A5'0107U;
  const aqi::core::OperationError error = aqi::core::map_io_error(
      {aqi::core::IoStatus::nack, native_detail}, aqi::core::OperationContext::measurement);

  CHECK_EQ(error.status, aqi::core::OperationStatus::nack);
  CHECK_EQ(error.context, aqi::core::OperationContext::measurement);
  CHECK_EQ(error.detail, native_detail);
}
