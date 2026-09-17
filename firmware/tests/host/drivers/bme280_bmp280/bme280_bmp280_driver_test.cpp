#include "bme280_bmp280_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

class ScriptedBus final : public enenra::core::II2cBus {
 public:
  enum class Kind : std::uint8_t { write, write_read };

  struct Step {
    Kind kind{Kind::write};
    enenra::core::IoStatus status{enenra::core::IoStatus::ok};
    std::uint32_t detail{};
    std::uint8_t address{};
    std::array<std::uint8_t, 2> request{};
    std::size_t request_size{};
    std::array<std::uint8_t, 26> response{};
    std::size_t response_size{};
  };

  [[nodiscard]] bool expect_write(const std::uint8_t address, const std::uint8_t reg,
                                  const std::uint8_t value,
                                  const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                  const std::uint32_t detail = 0) {
    Step step{.kind = Kind::write, .status = status, .detail = detail, .address = address};
    step.request = {reg, value};
    step.request_size = 2;
    return steps_.push_back(step);
  }

  template <std::size_t Size>
  [[nodiscard]] bool expect_read(const std::uint8_t address, const std::uint8_t reg,
                                 const std::array<std::uint8_t, Size>& response,
                                 const enenra::core::IoStatus status = enenra::core::IoStatus::ok,
                                 const std::uint32_t detail = 0) {
    static_assert(Size <= 26);
    Step step{.kind = Kind::write_read, .status = status, .detail = detail, .address = address};
    step.request[0] = reg;
    step.request_size = 1;
    step.response_size = Size;
    for (std::size_t index = 0; index < Size; ++index) {
      step.response[index] = response[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] enenra::core::IoResult write(
      const std::uint8_t address, const std::span<const std::uint8_t> bytes) noexcept override {
    if (next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write || step.address != address || step.request_size != bytes.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      if (step.request[index] != bytes[index]) {
        matched_ = false;
        return enenra::core::IoStatus::bus_error;
      }
    }
    return {step.status, step.detail};
  }

  [[nodiscard]] enenra::core::IoResult read(std::uint8_t,
                                            std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return enenra::core::IoStatus::bus_error;
  }

  [[nodiscard]] enenra::core::IoResult write_read(
      const std::uint8_t address, const std::span<const std::uint8_t> request,
      const std::span<std::uint8_t> response) noexcept override {
    if (next_ >= steps_.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::write_read || step.address != address ||
        step.request_size != request.size() || step.response_size != response.size()) {
      matched_ = false;
      return enenra::core::IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < request.size(); ++index) {
      if (step.request[index] != request[index]) {
        matched_ = false;
        return enenra::core::IoStatus::bus_error;
      }
    }
    if (step.status == enenra::core::IoStatus::ok) {
      for (std::size_t index = 0; index < response.size(); ++index) {
        response[index] = step.response[index];
      }
    }
    return {step.status, step.detail};
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  enenra::core::BoundedVector<Step, 64> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

void put_word(std::array<std::uint8_t, 26>& bytes, const std::size_t offset,
              const std::uint16_t value) {
  bytes[offset] = static_cast<std::uint8_t>(value & 0xFFU);
  bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8U);
}

[[nodiscard]] std::array<std::uint8_t, 26> calibration_bytes() {
  std::array<std::uint8_t, 26> bytes{};
  put_word(bytes, 0, 27'504);
  put_word(bytes, 2, 26'435);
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

[[nodiscard]] enenra::core::ISensorDriver* identify(enenra::sensors::Bme280Bmp280Provider& provider,
                                                    ScriptedBus& bus, const std::uint8_t chip_id,
                                                    const std::uint8_t address = 0x76) {
  const std::array<std::uint8_t, 1> response{chip_id};
  if (!bus.expect_read(address, 0xD0, response)) {
    return nullptr;
  }
  auto result = provider.begin_probe({0, address}, 0);
  result = provider.step_probe(bus, result.next_action_ms);
  return result.state == enenra::core::ProbeState::matched ? provider.create(bus) : nullptr;
}

[[nodiscard]] bool append_bme_measurement(ScriptedBus& bus) {
  const std::array<std::uint8_t, 7> humidity_calibration{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  const std::array<std::uint8_t, 8> measurement{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00, 0x75, 0x30};
  return bus.expect_write(0x76, 0xE0, 0xB6) && bus.expect_read(0x76, 0x88, calibration_bytes()) &&
         bus.expect_read(0x76, 0xE1, humidity_calibration) && bus.expect_write(0x76, 0xF2, 0x01) &&
         bus.expect_write(0x76, 0xF5, 0x00) && bus.expect_write(0x76, 0xF4, 0x25) &&
         bus.expect_read(0x76, 0xF7, measurement);
}

[[nodiscard]] enenra::core::DriverOperationResult run_one_measurement(
    enenra::core::ISensorDriver& driver) {
  enenra::core::DriverOperationResult result = driver.start(0);
  for (std::size_t step = 0; step < 12 && result.metrics.empty(); ++step) {
    result = driver.service(result.next_action_ms);
  }
  return result;
}

}  // namespace

TEST_CASE("Bosch provider requires positive chip identity and exposes fallback identity") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  CHECK_EQ(provider.endpoints().size(), 2);
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().model, "BME280");
  CHECK_FALSE(driver->identity().manufacturer_serial.has_value());
  CHECK_EQ(driver->identity().address, 0x76);
  CHECK_NE(driver->identity().instance_id, 0);
  CHECK_EQ(driver->capabilities().size(), 3);
  CHECK(driver->input_descriptors().empty());
  CHECK(driver->input_diagnostics().empty());
  CHECK(driver->maintenance_operations().empty());
  CHECK_EQ(driver->state(), enenra::core::DriverState::detected);

  enenra::sensors::Bme280Bmp280Provider mismatch_provider;
  ScriptedBus mismatch_bus;
  const std::array<std::uint8_t, 1> unknown{0x61};
  CHECK(mismatch_bus.expect_read(0x76, 0xD0, unknown));
  auto mismatch = mismatch_provider.begin_probe({0, 0x76}, 0);
  mismatch = mismatch_provider.step_probe(mismatch_bus, 0);
  CHECK_EQ(mismatch.state, enenra::core::ProbeState::no_match);
  CHECK_EQ(mismatch_provider.create(mismatch_bus), nullptr);
}

TEST_CASE("BME280 driver emits the accepted three-capability forced-mode sample") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(append_bme_measurement(bus));
  const auto result = run_one_measurement(*driver);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 3);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (result.metrics.size() != 3) {
    return;
  }
  CHECK_EQ(result.metrics[0].capability, enenra::core::CapabilityId::temperature);
  CHECK_EQ(result.metrics[1].capability, enenra::core::CapabilityId::relative_humidity);
  CHECK_EQ(result.metrics[2].capability, enenra::core::CapabilityId::atmospheric_pressure);
  CHECK_EQ(result.metrics[0].quality, enenra::core::MetricQuality::valid);
  CHECK(result.metrics[2].value.float32_value > 1'006.0F);
  CHECK(result.metrics[2].value.float32_value < 1'007.0F);
  CHECK_EQ(driver->timing_profile().readiness_poll_ms, 12);
  CHECK_EQ(driver->timing_profile().expected_update_ms, 1'000);
  CHECK_EQ(driver->timing_profile().warmup_ms, 0);
  CHECK_EQ(driver->timing_profile().consecutive_errors_before_recovery, 3);
  CHECK_EQ(driver->maintain(enenra::core::MaintenanceOperation::forced_recalibration, 0),
           enenra::core::OperationStatus::unsupported);
}

TEST_CASE("BME280 driver reports a raw unavailable sentinel separately") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }

  const std::array<std::uint8_t, 7> humidity_calibration{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  const std::array<std::uint8_t, 8> unavailable{0x80, 0x00, 0x00, 0x80, 0x00, 0x00, 0x80, 0x00};
  CHECK(bus.expect_write(0x76, 0xE0, 0xB6));
  CHECK(bus.expect_read(0x76, 0x88, calibration_bytes()));
  CHECK(bus.expect_read(0x76, 0xE1, humidity_calibration));
  CHECK(bus.expect_write(0x76, 0xF2, 0x01));
  CHECK(bus.expect_write(0x76, 0xF5, 0x00));
  CHECK(bus.expect_write(0x76, 0xF4, 0x25));
  CHECK(bus.expect_read(0x76, 0xF7, unavailable));
  CHECK(bus.expect_read(0x76, 0xF2, std::array<std::uint8_t, 4>{0x01, 0x08, 0x25, 0x00}));
  CHECK(bus.expect_read(0x76, 0xF7, unavailable));

  enenra::core::DriverOperationResult result = driver->start(0);
  for (std::size_t step = 0; step < 4; ++step) {
    result = driver->service(result.next_action_ms);
  }
  const enenra::core::MonotonicTimeMs triggered_ms = result.next_action_ms;
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.next_action_ms, triggered_ms + 12);
  result = driver->service(result.next_action_ms);

  CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().last_acquisition_error.status,
           enenra::core::OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().last_acquisition_error.context,
           enenra::core::OperationContext::measurement);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 1);
  const auto captured = driver->diagnostics().first_raw_unavailable;
  CHECK(captured.present);
  CHECK_EQ(captured.occurred_ms, triggered_ms + 12);
  CHECK_EQ(captured.trigger_to_read_ms, 12);
  CHECK_EQ(captured.unavailable_mask, 0x07);
  CHECK_EQ(captured.raw_pressure, 0x80000);
  CHECK_EQ(captured.raw_temperature, 0x80000);
  CHECK_EQ(captured.raw_humidity, 0x8000);
  CHECK_EQ(captured.register_start, 0xF2);
  CHECK_EQ(captured.register_read_status, enenra::core::IoStatus::ok);
  CHECK_EQ(captured.register_values[0], 0x01);
  CHECK_EQ(captured.register_values[1], 0x08);
  CHECK_EQ(captured.register_values[2], 0x25);
  const auto& trace = *driver->raw_unavailable_trace();
  CHECK_EQ(trace.first.config_reg, 0x00);
  CHECK_EQ(trace.first.frame_size, 8);
  CHECK_EQ(trace.first.raw_frame[0], 0x80);
  CHECK_EQ(trace.first.repeat_read_status, enenra::core::IoStatus::ok);
  CHECK_EQ(trace.first.repeat_unavailable_mask, 0x07);
  CHECK_FALSE(trace.first.previous_accepted_present);
  CHECK_EQ(trace.raw_unavailable_count, 1);
  CHECK_EQ(trace.recent_raw_unavailable_count, 1);

  const std::array<std::uint8_t, 8> humidity_unavailable{0x65, 0x5A, 0xC0, 0x7E,
                                                         0xED, 0x00, 0x80, 0x00};
  CHECK(bus.expect_write(0x76, 0xF4, 0x25));
  CHECK(bus.expect_read(0x76, 0xF7, humidity_unavailable));
  CHECK(bus.expect_read(0x76, 0xF2, std::array<std::uint8_t, 4>{0x01, 0x00, 0x24, 0x00}));
  const std::array<std::uint8_t, 8> valid{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00, 0x75, 0x30};
  CHECK(bus.expect_read(0x76, 0xF7, valid));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
  CHECK_EQ(driver->diagnostics().acquisition_error_count, 2);
  CHECK_EQ(driver->diagnostics().first_raw_unavailable.occurred_ms, captured.occurred_ms);
  CHECK_EQ(driver->diagnostics().first_raw_unavailable.unavailable_mask, 0x07);
  CHECK_EQ(trace.last.original.unavailable_mask, 0x04);
  CHECK_EQ(trace.last.repeat_unavailable_mask, 0x00);
  CHECK_EQ(trace.raw_unavailable_count, 2);
  CHECK_EQ(trace.raw_unavailable_field_counts[0], 1);
  CHECK_EQ(trace.raw_unavailable_field_counts[1], 1);
  CHECK_EQ(trace.raw_unavailable_field_counts[2], 2);
  CHECK_EQ(trace.recent_raw_unavailable_count, 2);
  CHECK_FALSE(trace.recent_raw_unavailable[1].repeated_frame_equal);

  CHECK(bus.expect_write(0x76, 0xF4, 0x25));
  CHECK(bus.expect_read(0x76, 0xF7, valid));
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(driver->diagnostics().first_raw_unavailable.occurred_ms, captured.occurred_ms);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE(
    "Bosch first raw-unavailable capture retains a failed register read without hiding "
    "acquisition") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  const std::array<std::uint8_t, 7> humidity_calibration{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  const std::array<std::uint8_t, 8> unavailable{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00, 0x80, 0x00};
  CHECK(bus.expect_write(0x76, 0xE0, 0xB6));
  CHECK(bus.expect_read(0x76, 0x88, calibration_bytes()));
  CHECK(bus.expect_read(0x76, 0xE1, humidity_calibration));
  CHECK(bus.expect_write(0x76, 0xF2, 0x01));
  CHECK(bus.expect_write(0x76, 0xF5, 0x00));
  CHECK(bus.expect_write(0x76, 0xF4, 0x25));
  CHECK(bus.expect_read(0x76, 0xF7, unavailable));
  CHECK(bus.expect_read(0x76, 0xF2, std::array<std::uint8_t, 4>{}, enenra::core::IoStatus::timeout,
                        0x1234));
  CHECK(bus.expect_read(0x76, 0xF7, unavailable, enenra::core::IoStatus::nack, 0x55));

  enenra::core::DriverOperationResult result = driver->start(0);
  for (std::size_t step = 0; step < 6; ++step) {
    result = driver->service(result.next_action_ms);
  }
  CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
  const auto health = driver->diagnostics();
  CHECK_EQ(health.last_acquisition_error.status, enenra::core::OperationStatus::not_ready);
  CHECK_EQ(health.first_raw_unavailable.unavailable_mask, 0x04);
  CHECK_EQ(health.first_raw_unavailable.register_read_status, enenra::core::IoStatus::timeout);
  CHECK_EQ(health.first_raw_unavailable.register_read_detail, 0x1234);
  const auto& trace = *driver->raw_unavailable_trace();
  CHECK_EQ(trace.first.repeat_read_status, enenra::core::IoStatus::nack);
  CHECK_EQ(trace.first.repeat_read_detail, 0x55);
  CHECK_EQ(trace.last.repeat_read_status, enenra::core::IoStatus::nack);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE(
    "Bosch bounded fault trace keeps first, latest, previous good and eight recent signatures") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  constexpr std::array<std::uint8_t, 8> valid{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00, 0x75, 0x30};
  constexpr std::array<std::uint8_t, 8> unavailable{0x65, 0x5A, 0xC0, 0x80, 0x00, 0x00, 0x75, 0x30};
  CHECK(append_bme_measurement(bus));
  for (std::size_t index = 0U; index < 9U; ++index) {
    CHECK(bus.expect_write(0x76, 0xF4, 0x25));
    CHECK(bus.expect_read(0x76, 0xF7, unavailable));
    CHECK(bus.expect_read(0x76, 0xF2, std::array<std::uint8_t, 4>{0x01, 0x00, 0x24, 0x00}));
    CHECK(bus.expect_read(0x76, 0xF7, index % 2U == 0U ? unavailable : valid));
    if (index % 2U == 1U) {
      CHECK(bus.expect_write(0x76, 0xF4, 0x25));
      CHECK(bus.expect_read(0x76, 0xF7, valid));
    }
  }
  auto result = run_one_measurement(*driver);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  for (std::size_t index = 0U; index < 9U; ++index) {
    result = driver->service(result.next_action_ms);
    result = driver->service(result.next_action_ms);
    CHECK_EQ(result.status, enenra::core::OperationStatus::not_ready);
    CHECK(result.metrics.empty());
    if (index % 2U == 1U) {
      result = driver->service(result.next_action_ms);
      result = driver->service(result.next_action_ms);
      CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
    }
  }
  const auto health = driver->diagnostics();
  CHECK_EQ(health.acquisition_error_count, 9U);
  const auto& trace = *driver->raw_unavailable_trace();
  CHECK_EQ(trace.raw_unavailable_count, 9U);
  CHECK_EQ(trace.raw_unavailable_field_counts[0], 0U);
  CHECK_EQ(trace.raw_unavailable_field_counts[1], 9U);
  CHECK_EQ(trace.raw_unavailable_field_counts[2], 0U);
  CHECK_EQ(trace.raw_unavailable_overwrite_count, 1U);
  CHECK_EQ(trace.recent_raw_unavailable_count, 8U);
  CHECK(trace.first.previous_accepted_present);
  CHECK_EQ(trace.first.previous_accepted_frame, valid);
  CHECK_EQ(trace.first.raw_frame, unavailable);
  CHECK_EQ(trace.first.repeated_frame, unavailable);
  CHECK_EQ(trace.last.raw_frame, unavailable);
  CHECK_EQ(trace.last.repeated_frame, unavailable);
  CHECK(trace.first.original.occurred_ms < trace.recent_raw_unavailable.front().occurred_ms);
  CHECK_EQ(trace.last.original.occurred_ms, trace.recent_raw_unavailable[7].occurred_ms);
  CHECK_FALSE(trace.recent_raw_unavailable[0].repeated_frame_equal);
  CHECK(trace.recent_raw_unavailable[7].repeated_frame_equal);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  provider.reset();
  CHECK_FALSE(driver->diagnostics().first_raw_unavailable.present);
  CHECK_EQ(driver->raw_unavailable_trace()->raw_unavailable_count, 0U);
}

TEST_CASE("BMP280 driver never exposes or emits humidity") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x58, 0x77);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().model, "BMP280");
  const std::array<std::uint8_t, 6> measurement{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00};
  CHECK(bus.expect_write(0x77, 0xE0, 0xB6));
  CHECK(bus.expect_read(0x77, 0x88, calibration_bytes()));
  CHECK(bus.expect_write(0x77, 0xF5, 0x00));
  CHECK(bus.expect_write(0x77, 0xF4, 0x25));
  CHECK(bus.expect_read(0x77, 0xF7, measurement));
  const auto result = run_one_measurement(*driver);
  CHECK_EQ(driver->capabilities().size(), 2);
  CHECK_EQ(result.metrics.size(), 2);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (result.metrics.size() != 2) {
    return;
  }
  CHECK_EQ(result.metrics[0].capability, enenra::core::CapabilityId::temperature);
  CHECK_EQ(result.metrics[1].capability, enenra::core::CapabilityId::atmospheric_pressure);
}

TEST_CASE("Bosch driver enters bounded recovery after three acquisition errors") {
  enenra::sensors::Bme280Bmp280Provider provider;
  ScriptedBus bus;
  enenra::core::ISensorDriver* const driver = identify(provider, bus, 0x60);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(append_bme_measurement(bus));
  auto result = run_one_measurement(*driver);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);

  const std::array<std::uint8_t, 8> ignored{};
  constexpr std::uint32_t kNativeTimeoutDetail = 0xA505U;
  for (std::size_t error = 0; error < 3; ++error) {
    CHECK(bus.expect_write(0x76, 0xF4, 0x25));
    CHECK(bus.expect_read(0x76, 0xF7, ignored, enenra::core::IoStatus::timeout,
                          error == 0 ? kNativeTimeoutDetail : 0U));
    result = driver->service(result.next_action_ms);
    const enenra::core::MonotonicTimeMs read_time_ms = result.next_action_ms;
    result = driver->service(result.next_action_ms);
    if (error == 0) {
      CHECK_EQ(result.events[0].error.detail, kNativeTimeoutDetail);
      CHECK_EQ(driver->diagnostics().last_error.detail, kNativeTimeoutDetail);
    }
    if (error == 2) {
      CHECK_EQ(result.next_action_ms, read_time_ms + 1'000);
    }
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 3);

  const std::array<std::uint8_t, 7> humidity_calibration{0x6A, 0x01, 0x00, 0x14, 0x2E, 0x03, 0xE2};
  const std::array<std::uint8_t, 8> measurement{0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00, 0x75, 0x30};
  CHECK(bus.expect_write(0x76, 0xE0, 0xB6));
  CHECK(bus.expect_read(0x76, 0x88, calibration_bytes()));
  CHECK(bus.expect_read(0x76, 0xE1, humidity_calibration));
  CHECK(bus.expect_write(0x76, 0xF2, 0x01));
  CHECK(bus.expect_write(0x76, 0xF5, 0x00));
  CHECK(bus.expect_write(0x76, 0xF4, 0x25));
  CHECK(bus.expect_read(0x76, 0xF7, measurement));

  result = driver->service(result.next_action_ms);
  CHECK_EQ(driver->state(), enenra::core::DriverState::degraded);
  for (std::size_t step = 0; step < 4; ++step) {
    result = driver->service(result.next_action_ms);
  }
  CHECK_EQ(driver->state(), enenra::core::DriverState::initializing);
  result = driver->service(result.next_action_ms);
  result = driver->service(result.next_action_ms);
  CHECK_EQ(result.status, enenra::core::OperationStatus::ok);
  CHECK_EQ(result.metrics.size(), 3);
  CHECK_EQ(driver->state(), enenra::core::DriverState::operational);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}
