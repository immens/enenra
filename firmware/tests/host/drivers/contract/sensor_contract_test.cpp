#include <doctest/doctest.h>

#include "bme280_bmp280_driver.h"
#include "bmp58x_driver.h"
#include "scd30_driver.h"
#include "scd4x_driver.h"
#include "sensor_bus.h"
#include "sfa4x_driver.h"
#include "sgp30_driver.h"
#include "sgp4x_driver.h"
#include "sht4x_driver.h"
#include "sps30_driver.h"
#include "station/source_preferences.h"

namespace contract {
using namespace enenra::sensors;

TEST_CASE("TEST-012 every provider satisfies DRV-022 and covers the full source catalogue") {
  Suite suite;
  const Bytes calibration{112, 107, 67, 103, 24,  252, 125, 142, 67,  214, 208, 11, 39,
                          11,  140, 0,  249, 255, 140, 60,  248, 198, 112, 23,  0,  75};
  Bme280Bmp280Provider bosch;
  suite.verify(bosch,
               {"BME280",
                0x76,
                3,
                0,
                {0xF7, {0x65, 0x5A, 0xC0, 0x7E, 0xED, 0, 0x75, 0x30}},
                {{0xD0, {0x60}}, {0x88, calibration}, {0xE1, {0x6A, 1, 0, 0x14, 0x2E, 3, 0xE2}}}});
  suite.verify(bosch, {"BMP280",
                       0x77,
                       2,
                       0,
                       {0xF7, {0x65, 0x5A, 0xC0, 0x7E, 0xED, 0}},
                       {{0xD0, {0x58}}, {0x88, calibration}}});
  Bmp58xProvider bmp58x;
  suite.verify(bmp58x, {"BMP58x",
                        0x47,
                        2,
                        0,
                        {0x1D, {0, 0x80, 0x18, 0x40, 0xF3, 0x62}},
                        {{0x01, {0x50}}, {0x27, {1, 2}}}});

  Scd30Provider scd30;
  suite.verify(scd30, {"SCD30",
                       0x61,
                       3,
                       1,
                       {0x0300, floats({800.5F, 23.25F, 45.5F})},
                       {{0xD100, words({0x032A})},
                        {0xD033, text("0123456789ABCDEF0123456789ABCDEF", 32)},
                        {0x4600, words({2})},
                        {0x5306, words({0})},
                        {0x0202, words({1})}}});
  Scd4xProvider scd4x;
  for (const auto& [name, variant] :
       {std::pair{"SCD40", 0x0440}, {"SCD41", 0x1440}, {"SCD42", 0x2440}, {"SCD43", 0x5441}}) {
    suite.verify(scd4x, {name,
                         0x62,
                         3,
                         1,
                         {0xEC05, words({800, 26214, 32768})},
                         {{0x202F, words({static_cast<std::uint16_t>(variant)})},
                          {0x3682, words({1, 2, 3})},
                          {0x2313, words({1})},
                          {0xE4B8, words({1})}}});
  }

  Sgp30Provider sgp30;
  suite.verify(sgp30, {"SGP30",
                       0x58,
                       2,
                       1,
                       {0x2008, words({450, 10})},
                       {{0x3682, words({1, 2, 3})}, {0x202F, words({0x0020})}}});
  Sgp4xProvider sgp4x;
  suite.verify(sgp4x,
               {"SGP40", 0x59, 1, 2, {0x260F, words({25000})}, {{0x3682, words({1, 2, 3})}}});
  suite.verify(sgp4x, {"SGP41",
                       0x59,
                       2,
                       2,
                       {0x2619, words({25000, 15000})},
                       {{0x3682, words({1, 2, 3})}, {0x2612, words({0})}}});

  Sht4xProvider sht4x;
  suite.verify(
      sht4x,
      {"SHT4x", 0x44, 2, 0, {0xFD, words({26214, 29360})}, {{0x89, words({0x1234, 0xABCD})}}});
  Sfa4xProvider sfa4x;
  suite.verify(
      sfa4x, {"SFA40", 0x5D, 1, 0, {0xC0EB, words({300, 0, 0, 0})}, {{0x02CE, words({1, 2, 3})}}});
  Sps30Provider sps30;
  suite.verify(sps30, {"SPS30",
                       0x69,
                       10,
                       0,
                       {0x0300, floats({1, 2, 3, 4, 20, 40, 60, 80, 100, 0.5F})},
                       {{0xD002, text("00080000", 8)},
                        {0xD033, text("ABCD0123456789EF", 32)},
                        {0xD206, words({0, 0})},
                        {0x0202, words({1})}}});

  for (const auto& entry : enenra::station::profile::kSourcePreferences) {
    INFO(entry.source_id);
    CHECK(suite.sources.contains(std::string(entry.source_id)));
  }
}
}  // namespace contract
