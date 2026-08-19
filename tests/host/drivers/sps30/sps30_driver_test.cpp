#include "sps30_driver.h"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "aqi/sensors/sensirion_i2c.h"

namespace {

using namespace aqi::core;

constexpr std::uint16_t kStartCommand = 0x0010;
constexpr std::uint16_t kStopCommand = 0x0104;
constexpr std::uint16_t kReadyCommand = 0x0202;
constexpr std::uint16_t kMeasurementCommand = 0x0300;
constexpr std::uint16_t kProductCommand = 0xD002;
constexpr std::uint16_t kSerialCommand = 0xD033;
constexpr std::uint64_t kSerialNumber = 0xABCD0123456789EFULL;
constexpr std::array<float, 10> kValues{1.0F,  2.0F,  3.0F,  4.0F,   20.0F,
                                        40.0F, 60.0F, 80.0F, 100.0F, 0.5F};

template <std::size_t Size>
[[nodiscard]] std::array<std::uint8_t, Size * 3> encode_words(
    const std::array<std::uint16_t, Size>& words) noexcept {
  std::array<std::uint8_t, Size * 3> frame{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    const auto encoded = aqi::sensors::sensirion::encode_word(words[index]);
    frame[index * 3] = encoded[0];
    frame[index * 3 + 1] = encoded[1];
    frame[index * 3 + 2] = encoded[2];
  }
  return frame;
}

template <std::size_t Size>
[[nodiscard]] auto encode_text(const std::array<std::uint8_t, Size>& text) noexcept {
  static_assert(Size % 2 == 0);
  std::array<std::uint16_t, Size / 2> words{};
  for (std::size_t index = 0; index < words.size(); ++index) {
    words[index] = static_cast<std::uint16_t>(text[index * 2]) << 8U | text[index * 2 + 1];
  }
  return encode_words(words);
}

[[nodiscard]] std::array<std::uint8_t, 60> measurement_frame(
    const std::array<float, 10>& values = kValues) noexcept {
  std::array<std::uint16_t, 20> words{};
  for (std::size_t index = 0; index < values.size(); ++index) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(values[index]);
    words[index * 2] = static_cast<std::uint16_t>(bits >> 16U);
    words[index * 2 + 1] = static_cast<std::uint16_t>(bits);
  }
  return encode_words(words);
}

class ScriptedI2cBus final : public II2cBus {
 public:
  enum class Kind : std::uint8_t { write, read };

  struct Step {
    Kind kind{Kind::write};
    IoStatus status{IoStatus::ok};
    std::array<std::uint8_t, 60> bytes{};
    std::size_t size{};
  };

  [[nodiscard]] bool expect_write(const std::uint16_t command,
                                  const IoStatus status = IoStatus::ok) noexcept {
    return expect_raw_write(aqi::sensors::sensirion::command_bytes(command), status);
  }

  [[nodiscard]] bool expect_raw_write(const std::span<const std::uint8_t> bytes,
                                      const IoStatus status = IoStatus::ok) noexcept {
    Step step{.kind = Kind::write, .status = status, .size = bytes.size()};
    if (step.size > step.bytes.size()) {
      return false;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  template <std::size_t Size>
  [[nodiscard]] bool expect_read(const std::array<std::uint8_t, Size>& bytes,
                                 const IoStatus status = IoStatus::ok) noexcept {
    Step step{.kind = Kind::read, .status = status, .size = bytes.size()};
    static_assert(Size <= Step{}.bytes.size());
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      step.bytes[index] = bytes[index];
    }
    return steps_.push_back(step);
  }

  [[nodiscard]] IoStatus write(const std::uint8_t address,
                               const std::span<const std::uint8_t> bytes) noexcept override {
    return consume(Kind::write, address, bytes);
  }

  [[nodiscard]] IoStatus read(const std::uint8_t address,
                              const std::span<std::uint8_t> bytes) noexcept override {
    if (address != 0x69 || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != Kind::read || step.size != bytes.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    if (step.status == IoStatus::ok) {
      for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = step.bytes[index];
      }
    }
    return step.status;
  }

  [[nodiscard]] IoStatus write_read(std::uint8_t, std::span<const std::uint8_t>,
                                    std::span<std::uint8_t>) noexcept override {
    matched_ = false;
    return IoStatus::bus_error;
  }

  [[nodiscard]] bool consumed() const noexcept { return next_ == steps_.size(); }
  [[nodiscard]] bool matched() const noexcept { return matched_; }

 private:
  [[nodiscard]] IoStatus consume(const Kind kind, const std::uint8_t address,
                                 const std::span<const std::uint8_t> bytes) noexcept {
    if (address != 0x69 || next_ >= steps_.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    const Step& step = steps_[next_++];
    if (step.kind != kind || step.size != bytes.size()) {
      matched_ = false;
      return IoStatus::bus_error;
    }
    for (std::size_t index = 0; index < bytes.size(); ++index) {
      if (step.bytes[index] != bytes[index]) {
        matched_ = false;
        return IoStatus::bus_error;
      }
    }
    return step.status;
  }

  BoundedVector<Step, 64> steps_{};
  std::size_t next_{};
  bool matched_{true};
};

[[nodiscard]] bool append_identity(ScriptedI2cBus& bus, const bool valid_product = true) noexcept {
  std::array<std::uint8_t, 8> product{'0', '0', '0', '8', '0', '0', '0', '0'};
  if (!valid_product) {
    product[3] = '7';
  }
  std::array<std::uint8_t, 32> serial{};
  constexpr std::array<std::uint8_t, 16> serial_text{'A', 'B', 'C', 'D', '0', '1', '2', '3',
                                                     '4', '5', '6', '7', '8', '9', 'E', 'F'};
  for (std::size_t index = 0; index < serial_text.size(); ++index) {
    serial[index] = serial_text[index];
  }
  return bus.expect_write(kProductCommand) && bus.expect_read(encode_text(product)) &&
         (valid_product ? bus.expect_write(kSerialCommand) && bus.expect_read(encode_text(serial))
                        : true);
}

[[nodiscard]] ProbeResult run_probe(aqi::sensors::Sps30Provider& provider,
                                    ScriptedI2cBus& bus) noexcept {
  ProbeResult result = provider.begin_probe({0, 0x69}, 0);
  for (std::size_t step = 0; step < 8 && result.state == ProbeState::pending; ++step) {
    result = provider.step_probe(bus, result.next_action_ms);
  }
  return result;
}

[[nodiscard]] ISensorDriver* identified_driver(aqi::sensors::Sps30Provider& provider,
                                               ScriptedI2cBus& bus) noexcept {
  if (!append_identity(bus) || run_probe(provider, bus).state != ProbeState::matched) {
    return nullptr;
  }
  return provider.create(bus);
}

[[nodiscard]] DriverOperationResult collect_measurement(
    ISensorDriver& driver, ScriptedI2cBus& bus, const MonotonicTimeMs now_ms,
    const bool ready = true, const std::array<float, 10>& values = kValues) noexcept {
  static_cast<void>(bus.expect_write(kReadyCommand));
  DriverOperationResult result = driver.service(now_ms);
  static_cast<void>(bus.expect_read(
      encode_words(std::array<std::uint16_t, 1>{static_cast<std::uint16_t>(ready ? 1U : 0U)})));
  if (ready) {
    static_cast<void>(bus.expect_write(kMeasurementCommand));
  }
  result = driver.service(now_ms);
  if (!ready) {
    return result;
  }
  static_cast<void>(bus.expect_read(measurement_frame(values)));
  return driver.service(now_ms);
}

TEST_CASE("SPS30 provider positively identifies product and serial") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus));
  const ProbeResult probe = run_probe(provider, bus);
  ISensorDriver* const driver = provider.create(bus);
  CHECK_EQ(probe.state, ProbeState::matched);
  CHECK_EQ(probe.identity.manufacturer_serial,
           aqi::core::ManufacturerSerial::from_numeric(kSerialNumber));
  CHECK_NE(driver, nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
  if (driver == nullptr) {
    return;
  }
  CHECK_EQ(driver->identity().driver_type, std::string_view{"sps30"});
  CHECK_EQ(driver->capabilities().size(), 10);
  CHECK_EQ(driver->capabilities()[1].capability, CapabilityId::pm_mass_concentration_2_5);
  CHECK_EQ(driver->capabilities()[3].capability, CapabilityId::pm_mass_concentration_10);
  CHECK_EQ(driver->capabilities()[9].capability, CapabilityId::typical_particle_size);
  CHECK_EQ(driver->capabilities()[0].priority, 30'000);
  CHECK_EQ(driver->capabilities()[0].freshness_ms, 3'000);
  CHECK(driver->input_descriptors().empty());
  CHECK(driver->maintenance_operations().empty());
  CHECK_EQ(driver->maintain(MaintenanceOperation::forced_recalibration, 0),
           OperationStatus::unsupported);
}

TEST_CASE("SPS30 provider rejects a different product") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  CHECK(append_identity(bus, false));
  CHECK_EQ(run_probe(provider, bus).state, ProbeState::no_match);
  CHECK_EQ(provider.create(bus), nullptr);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 publishes ten metrics atomically after data-ready and gates startup") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_raw_write(aqi::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);

  DriverOperationResult result = collect_measurement(*driver, bus, 1'000);
  CHECK_EQ(result.metrics.size(), 10);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::degraded);
  CHECK_EQ(result.metrics[0].reason, QualityReason::warming_up);
  CHECK_EQ(result.metrics[1].value.float32_value, 2.0F);
  CHECK_EQ(result.metrics[3].value.float32_value, 4.0F);
  CHECK_EQ(driver->state(), DriverState::initializing);

  result = collect_measurement(*driver, bus, 30'000);
  CHECK_EQ(result.metrics.size(), 10);
  CHECK_EQ(result.metrics[0].quality, MetricQuality::valid);
  CHECK_EQ(result.metrics[9].value.float32_value, 0.5F);
  CHECK_EQ(driver->state(), DriverState::operational);

  result = collect_measurement(*driver, bus, 31'000, false);
  CHECK_EQ(result.status, OperationStatus::not_ready);
  CHECK(result.metrics.empty());
  CHECK_EQ(driver->diagnostics().consecutive_errors, 0);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 applies common three-error stop-start recovery") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_raw_write(aqi::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(1'000).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  CHECK_EQ(driver->service(2'000).status, OperationStatus::timeout);
  CHECK(bus.expect_write(kReadyCommand, IoStatus::timeout));
  DriverOperationResult result = driver->service(3'000);
  CHECK_EQ(result.status, OperationStatus::timeout);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(result.next_action_ms, 4'000);

  CHECK(bus.expect_write(kStopCommand));
  result = driver->service(4'000);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 4'020);
  CHECK(bus.expect_raw_write(aqi::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  result = driver->service(4'020);
  CHECK_EQ(result.status, OperationStatus::pending);
  CHECK_EQ(result.next_action_ms, 4'040);
  result = driver->service(4'040);
  CHECK_EQ(result.status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::initializing);
  CHECK_EQ(result.next_action_ms, 5'020);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 measurement validation errors remain consecutive across ready responses") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_raw_write(aqi::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);

  std::array<float, 10> invalid_values = kValues;
  invalid_values[0] = 1'001.0F;
  DriverOperationResult result = collect_measurement(*driver, bus, 1'000, true, invalid_values);
  CHECK_EQ(result.status, OperationStatus::invalid_response);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 1);

  result = collect_measurement(*driver, bus, 2'000, true, invalid_values);
  CHECK_EQ(result.status, OperationStatus::invalid_response);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 2);

  result = collect_measurement(*driver, bus, 3'000, true, invalid_values);
  CHECK_EQ(result.status, OperationStatus::invalid_response);
  CHECK_EQ(driver->diagnostics().consecutive_errors, 3);
  CHECK_EQ(driver->state(), DriverState::degraded);
  CHECK_EQ(result.next_action_ms, 4'000);
  CHECK(bus.consumed());
  CHECK(bus.matched());
}

TEST_CASE("SPS30 shutdown stops measurement and provider registers statically") {
  aqi::sensors::Sps30Provider provider;
  ScriptedI2cBus bus;
  ISensorDriver* const driver = identified_driver(provider, bus);
  CHECK_NE(driver, nullptr);
  if (driver == nullptr) {
    return;
  }
  CHECK(bus.expect_raw_write(aqi::sensors::sensirion::command_with_word({kStartCommand, 0x0300})));
  CHECK_EQ(driver->start(0).status, OperationStatus::ok);
  CHECK(bus.expect_write(kStopCommand));
  CHECK_EQ(driver->shutdown(1).status, OperationStatus::ok);
  CHECK_EQ(driver->state(), DriverState::unavailable);
  CHECK(bus.consumed());
  CHECK(bus.matched());

  SensorProviderRegistry registry;
  CHECK_EQ(aqi::sensors::register_sps30_provider(registry), ProviderRegistryStatus::ok);
  CHECK_EQ(registry.providers().size(), 1);
}

}  // namespace
