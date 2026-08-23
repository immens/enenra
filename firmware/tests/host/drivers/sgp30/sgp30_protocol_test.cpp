#include "sgp30_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

namespace {

TEST_CASE("SGP30 measurement decoder preserves wire order") {
  constexpr std::array<std::uint8_t, 6> frame{0x01, 0x90, 0x4C, 0x00, 0x0A, 0x5A};
  enenra::sensors::sgp30::Measurement measurement{};
  CHECK_EQ(enenra::sensors::sgp30::decode_measurement(frame, measurement),
           enenra::sensors::sensirion::DecodeStatus::ok);
  CHECK_EQ(measurement.equivalent_co2_ppm, 400);
  CHECK_EQ(measurement.total_voc_ppb, 10);
}

TEST_CASE("SGP30 absolute humidity uses unsigned 8.8 rounding and bounds") {
  std::uint16_t word{};
  CHECK_EQ(enenra::sensors::sgp30::encode_absolute_humidity(11.48F, word),
           enenra::sensors::sgp30::HumidityEncodingStatus::ok);
  CHECK_EQ(word, 2'939);

  CHECK_EQ(enenra::sensors::sgp30::encode_absolute_humidity(0.0F, word),
           enenra::sensors::sgp30::HumidityEncodingStatus::out_of_range);
  CHECK_EQ(enenra::sensors::sgp30::encode_absolute_humidity(256.0F, word),
           enenra::sensors::sgp30::HumidityEncodingStatus::out_of_range);
}

}  // namespace
