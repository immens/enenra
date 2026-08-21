#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "aqi/core/driver_input.h"
#include "aqi/sensors/sensirion_i2c.h"
#include "bme280_bmp280_driver.h"
#include "scd4x_driver.h"
#include "scd4x_protocol.h"

namespace {

constexpr std::uint64_t kScd41Serial = 0x1234ABCDEF01ULL;

class IntegrationBus final : public aqi::core::II2cBus {
 public:
  [[nodiscard]] aqi::core::IoResult write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (address != 0x62U || (bytes.size() != 2U && bytes.size() != 5U)) {
      return aqi::core::IoStatus::bus_error;
    }
    last_scd41_command_ = static_cast<std::uint16_t>(bytes[0]) << 8U | bytes[1];
    if (bytes.size() == 5U && last_scd41_command_ == 0xE000U) {
      const std::array<std::uint8_t, 2> value_bytes{bytes[2], bytes[3]};
      pressure_crc_valid_ = bytes[4] == aqi::sensors::sensirion::crc8(value_bytes);
      pressure_hpa_ = static_cast<std::uint16_t>(bytes[2]) << 8U | bytes[3];
      ++pressure_write_count_;
    }
    return aqi::core::IoStatus::ok;
  }

  [[nodiscard]] aqi::core::IoResult read(const std::uint8_t address,
                                         const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x62U) {
      return aqi::core::IoStatus::bus_error;
    }
    if (last_scd41_command_ == 0x202FU) {
      const std::array<std::uint16_t, 1> words{0x1000};
      return encode_words(words, bytes);
    }
    if (last_scd41_command_ == 0x3682U) {
      const std::array<std::uint16_t, 3> words{
          static_cast<std::uint16_t>(kScd41Serial >> 32U),
          static_cast<std::uint16_t>(kScd41Serial >> 16U),
          static_cast<std::uint16_t>(kScd41Serial),
      };
      return encode_words(words, bytes);
    }
    if (last_scd41_command_ == 0x2313U) {
      const std::array<std::uint16_t, 1> words{1};
      return encode_words(words, bytes);
    }
    return aqi::core::IoStatus::bus_error;
  }

  [[nodiscard]] aqi::core::IoResult write_read(
      const std::uint8_t address, const std::span<const std::uint8_t> request,
      const std::span<std::uint8_t> response) noexcept override {
    if (address != 0x76U || request.size() != 1U || request[0] != 0xD0U || response.size() != 1U) {
      return aqi::core::IoStatus::bus_error;
    }
    response[0] = 0x60;
    return aqi::core::IoStatus::ok;
  }

  [[nodiscard]] std::uint16_t pressure_hpa() const noexcept { return pressure_hpa_; }
  [[nodiscard]] std::uint8_t pressure_write_count() const noexcept { return pressure_write_count_; }
  [[nodiscard]] bool pressure_crc_valid() const noexcept { return pressure_crc_valid_; }

 private:
  template <std::size_t Size>
  [[nodiscard]] static aqi::core::IoStatus encode_words(
      const std::array<std::uint16_t, Size>& words, const std::span<std::uint8_t> bytes) noexcept {
    if (bytes.size() != Size * 3U) {
      return aqi::core::IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < Size; ++index) {
      const std::size_t offset = index * 3U;
      bytes[offset] = static_cast<std::uint8_t>(words[index] >> 8U);
      bytes[offset + 1] = static_cast<std::uint8_t>(words[index]);
      bytes[offset + 2] = aqi::sensors::sensirion::crc8({bytes.data() + offset, 2});
    }
    return aqi::core::IoStatus::ok;
  }

  std::uint16_t last_scd41_command_{};
  std::uint16_t pressure_hpa_{};
  std::uint8_t pressure_write_count_{};
  bool pressure_crc_valid_{};
};

[[nodiscard]] aqi::core::ISensorDriver* identify_bme280(
    aqi::sensors::Bme280Bmp280Provider& provider, IntegrationBus& bus) {
  auto result = provider.begin_probe({0, 0x76}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  return result.state == aqi::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

[[nodiscard]] aqi::core::ISensorDriver* identify_scd41(aqi::sensors::Scd4xProvider& provider,
                                                       IntegrationBus& bus) {
  auto result = provider.begin_probe({0, 0x62}, 0);
  for (std::size_t step = 0; step < 24 && result.state == aqi::core::ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result.state == aqi::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

}  // namespace

TEST_CASE("BME280 pressure reaches SCD41 only through the canonical input graph") {
  IntegrationBus bus;
  aqi::sensors::Bme280Bmp280Provider bme280_bmp280_provider;
  aqi::sensors::Scd4xProvider scd41_provider;
  aqi::core::ISensorDriver* const bme280_bmp280 = identify_bme280(bme280_bmp280_provider, bus);
  aqi::core::ISensorDriver* const scd41 = identify_scd41(scd41_provider, bus);
  CHECK_NE(bme280_bmp280, nullptr);
  CHECK_NE(scd41, nullptr);
  if (bme280_bmp280 == nullptr || scd41 == nullptr) {
    return;
  }
  CHECK_EQ(scd41->start(0).status, aqi::core::OperationStatus::ok);

  aqi::core::DriverInputGraph graph;
  CHECK_EQ(graph.register_driver(*scd41), aqi::core::DriverInputGraphStatus::ok);
  CHECK_EQ(graph.register_driver(*bme280_bmp280), aqi::core::DriverInputGraphStatus::ok);
  CHECK_EQ(graph.build().status, aqi::core::DriverInputGraphStatus::ok);
  CHECK_EQ(graph.ordered_drivers().size(), 2);
  if (graph.ordered_drivers().size() == 2) {
    CHECK_EQ(graph.ordered_drivers()[0], bme280_bmp280);
    CHECK_EQ(graph.ordered_drivers()[1], scd41);
  }

  const aqi::core::Metric canonical_pressure{
      .capability = aqi::core::CapabilityId::atmospheric_pressure,
      .value = aqi::core::MetricValue::from_float(1'013.4F),
      .timestamp_ms = 10,
      .quality = aqi::core::MetricQuality::valid,
      .reason = aqi::core::QualityReason::none,
      .kind = aqi::core::MetricKind::canonical,
      .provenance = {"bme280", bme280_bmp280->identity().instance_id,
                     aqi::core::capability_bit(aqi::core::CapabilityId::atmospheric_pressure)},
      .has_value = true,
  };
  const auto dispatch = graph.dispatch({&canonical_pressure, 1}, 10);
  CHECK_EQ(dispatch.applied_count, 1);
  CHECK_EQ(dispatch.failed_count, 0);
  CHECK_EQ(bus.pressure_write_count(), 1);
  CHECK_EQ(bus.pressure_hpa(), 1'013);
  CHECK(bus.pressure_crc_valid());
  CHECK_EQ(scd41->input_diagnostics()[0].last_applied_provenance.source_instance_id,
           bme280_bmp280->identity().instance_id);
}
