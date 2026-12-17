#include "bme280_bmp280_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

void put_word(std::array<std::uint8_t, 26>& bytes, const std::size_t offset,
              const std::uint16_t value) {
  bytes[offset] = static_cast<std::uint8_t>(value & 0xFFU);
  bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8U);
}

[[nodiscard]] std::array<std::uint8_t, 26> datasheet_calibration() {
  std::array<std::uint8_t, 26> bytes{};
  put_word(bytes, 0, 27'504);
  put_word(bytes, 2, static_cast<std::uint16_t>(26'435));
  put_word(bytes, 4, static_cast<std::uint16_t>(-1'000));
  put_word(bytes, 6, 36'477);
  put_word(bytes, 8, static_cast<std::uint16_t>(-10'685));
  put_word(bytes, 10, 3'024);
  put_word(bytes, 12, 2'855);
  put_word(bytes, 14, 140);
  put_word(bytes, 16, static_cast<std::uint16_t>(-7));
  put_word(bytes, 18, 15'500);
  put_word(bytes, 20, static_cast<std::uint16_t>(-14'600));
  put_word(bytes, 22, 6'000);
  bytes[25] = 75;
  return bytes;
}

}  // namespace

TEST_CASE("Bosch chip IDs distinguish BME280 and BMP280") {
  using enenra::sensors::bme280_bmp280::Variant;
  CHECK_EQ(enenra::sensors::bme280_bmp280::variant_from_chip_id(0x60), Variant::bme280);
  CHECK_EQ(enenra::sensors::bme280_bmp280::variant_from_chip_id(0x56), Variant::bmp280);
  CHECK_EQ(enenra::sensors::bme280_bmp280::variant_from_chip_id(0x57), Variant::bmp280);
  CHECK_EQ(enenra::sensors::bme280_bmp280::variant_from_chip_id(0x58), Variant::bmp280);
  CHECK_EQ(enenra::sensors::bme280_bmp280::variant_from_chip_id(0x61), Variant::unknown);
}

TEST_CASE("Bosch parser reproduces the datasheet temperature and pressure vector") {
  using namespace enenra::sensors::bme280_bmp280;
  Calibration calibration{};
  const auto bytes = datasheet_calibration();
  CHECK_EQ(parse_temperature_pressure_calibration(bytes, calibration), DecodeStatus::ok);
  CHECK_EQ(calibration.t1, 27'504);
  CHECK_EQ(calibration.t2, 26'435);
  CHECK_EQ(calibration.t3, -1'000);
  CHECK_EQ(calibration.p1, 36'477);
  CHECK_EQ(calibration.p2, -10'685);

  const std::array<std::uint8_t, 6> frame{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00};
  RawMeasurement raw{};
  CHECK_EQ(parse_measurement(frame, Variant::bmp280, raw), DecodeStatus::ok);
  CHECK_EQ(raw.pressure, 415'148);
  CHECK_EQ(raw.temperature, 519'888);

  Measurement measurement{};
  CHECK_EQ(compensate(raw, calibration, Variant::bmp280, measurement), DecodeStatus::ok);
  CHECK_EQ(measurement.temperature_centi_celsius, 2'508);
  CHECK(measurement.pressure_pa_x100 >= 10'065'300U);
  CHECK(measurement.pressure_pa_x100 <= 10'065'400U);
  CHECK_FALSE(measurement.has_humidity);
}

TEST_CASE("Bosch compensation bounds raw codes and extreme calibration products") {
  using namespace enenra::sensors::bme280_bmp280;
  Calibration trim{.t1 = 1'000, .t2 = 100, .t3 = 10, .p1 = 36'000};
  RawMeasurement raw{.pressure = 415'148, .temperature = 0xFFFFF};
  Measurement measurement{};
  for (const auto variant : {Variant::bmp280, Variant::bme280}) {
    CHECK_EQ(compensate(raw, trim, variant, measurement), DecodeStatus::ok);
    CHECK_EQ(measurement.temperature_centi_celsius, 135);
  }
  trim.t2 = -32'768;
  trim.t3 = -32'768;
  CHECK_EQ(compensate(raw, trim, Variant::bmp280, measurement), DecodeStatus::invalid_measurement);
  raw.temperature = 0;
  trim.t1 = 65'535;
  trim.t3 = 32'767;
  CHECK_EQ(compensate(raw, trim, Variant::bmp280, measurement), DecodeStatus::invalid_measurement);
  trim = {.t1 = 1, .p1 = 65'535, .p2 = -32'768};
  CHECK_EQ(compensate(raw, trim, Variant::bmp280, measurement), DecodeStatus::invalid_measurement);
  trim = {.t1 = 1, .p1 = 1, .p9 = 32'767};
  CHECK_EQ(compensate(raw, trim, Variant::bmp280, measurement), DecodeStatus::invalid_measurement);
  raw.temperature = 0x100000;
  CHECK_EQ(compensate(raw, trim, Variant::bmp280, measurement), DecodeStatus::invalid_measurement);
}

TEST_CASE("Bosch humidity calibration uses the packed signed fields") {
  using namespace enenra::sensors::bme280_bmp280;
  Calibration calibration{};
  const std::array<std::uint8_t, 7> bytes{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  CHECK_EQ(parse_humidity_calibration(bytes, calibration), DecodeStatus::ok);
  CHECK_EQ(calibration.h2, 362);
  CHECK_EQ(calibration.h3, 0);
  CHECK_EQ(calibration.h4, 334);
  CHECK_EQ(calibration.h5, 50);
  CHECK_EQ(calibration.h6, -30);
}

TEST_CASE("humidity compensation keeps a wide intermediate for high H2") {
  using namespace enenra::sensors::bme280_bmp280;
  Calibration calibration{};
  CHECK_EQ(parse_temperature_pressure_calibration(datasheet_calibration(), calibration),
           DecodeStatus::ok);
  const std::array<std::uint8_t, 7> bytes{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  CHECK_EQ(parse_humidity_calibration(bytes, calibration), DecodeStatus::ok);
  RawMeasurement raw{.pressure = 415'148U, .temperature = 519'888U, .humidity = 35'000U};
  Measurement measurement{};
  CHECK_EQ(compensate(raw, calibration, Variant::bme280, measurement), DecodeStatus::ok);
  CHECK_EQ(measurement.humidity_percent_x1024, 73'636U);
  calibration.h2 = 1'386;
  CHECK_EQ(compensate(raw, calibration, Variant::bme280, measurement), DecodeStatus::ok);
  CHECK_EQ(measurement.humidity_percent_x1024, 102'400U);
}

TEST_CASE("Bosch parser rejects invalid sizes and calibration but preserves raw codes") {
  using namespace enenra::sensors::bme280_bmp280;
  Calibration calibration{};
  const std::array<std::uint8_t, 25> short_calibration{};
  CHECK_EQ(parse_temperature_pressure_calibration(short_calibration, calibration),
           DecodeStatus::size_mismatch);

  std::array<std::uint8_t, 26> invalid_calibration{};
  CHECK_EQ(parse_temperature_pressure_calibration(invalid_calibration, calibration),
           DecodeStatus::invalid_calibration);

  const std::array<std::uint8_t, 6> sentinel{0x80, 0x00, 0x00, 0x80, 0x00, 0x00};
  RawMeasurement raw{};
  CHECK_EQ(parse_measurement(sentinel, Variant::bmp280, raw), DecodeStatus::ok);
  CHECK_EQ(raw.pressure, 0x80000U);
  CHECK_EQ(raw.temperature, 0x80000U);
  CHECK_EQ(parse_measurement(sentinel, Variant::bme280, raw), DecodeStatus::size_mismatch);
}
