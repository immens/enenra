#include "scd4x_protocol.h"

#include <doctest/doctest.h>

// Hardware-confidence coverage for SRS DRV-003 and SEC-001. This wire-parser
// test is not the mock-I2C driver coverage required by TEST-003/TEST-009.
namespace {

TEST_CASE("SCD4x raw measurement conversion uses fixed-point output") {
  const auto measurement = aqi::sensors::scd4x::convert_measurement({
      .co2_ppm = 400,
      .temperature = 26214,
      .relative_humidity = 32768,
  });
  CHECK_EQ(measurement.co2_ppm, 400);
  CHECK_EQ(measurement.temperature_milli_celsius, 24998);
  CHECK_EQ(measurement.relative_humidity_milli_percent, 50000);
}

}  // namespace
