#include "scd4x_protocol.h"

#include <doctest/doctest.h>

// Hardware-confidence coverage for SRS DRV-003 and SEC-001. This wire-parser
// test is not the mock-I2C driver coverage required by TEST-003/TEST-009.
namespace {

TEST_CASE("SCD4x raw measurement conversion uses fixed-point output") {
  const auto measurement = enenra::sensors::scd4x::convert_measurement({
      .co2_ppm = 400,
      .temperature = 26214,
      .relative_humidity = 32768,
  });
  CHECK_EQ(measurement.co2_ppm, 400);
  CHECK_EQ(measurement.temperature_milli_celsius, 24998);
  CHECK_EQ(measurement.relative_humidity_milli_percent, 50000);
}

TEST_CASE("SCD4x variant decoding follows the manufacturer family identifiers") {
  using enenra::sensors::scd4x::Variant;
  CHECK_EQ(enenra::sensors::scd4x::variant_from_raw(0x0440), Variant::scd40);
  CHECK_EQ(enenra::sensors::scd4x::variant_from_raw(0x1440), Variant::scd41);
  CHECK_EQ(enenra::sensors::scd4x::variant_from_raw(0x2440), Variant::scd42);
  CHECK_EQ(enenra::sensors::scd4x::variant_from_raw(0x5441), Variant::scd43);
  CHECK_EQ(enenra::sensors::scd4x::variant_from_raw(0x3440), Variant::unknown);

  CHECK_EQ(enenra::sensors::scd4x::model_name(Variant::scd43), "SCD43");
  CHECK_EQ(enenra::sensors::scd4x::producer_id(Variant::scd42), "scd42");
}

}  // namespace
