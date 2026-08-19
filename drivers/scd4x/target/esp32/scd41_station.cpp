#include "aqi/sensors/scd41_station.h"

#include <array>
#include <cinttypes>
#include <cstdint>
#include <span>
#include <string_view>

#include "aqi/core/aggregator.h"
#include "aqi/core/attention.h"
#include "aqi/core/evaluator.h"
#include "aqi/core/sensor_driver.h"
#include "aqi/core/sensor_registry.h"
#include "aqi/core/station_model.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scd41_driver.h"
#include "sdkconfig.h"

namespace aqi::sensors {
namespace {

constexpr char kLogTag[] = "scd41_station";
constexpr int kTransactionTimeoutMs = 100;
constexpr core::ProbeEndpoint kReferenceProbeEndpoint{0, 0x62};

[[nodiscard]] core::MonotonicTimeMs monotonic_ms() noexcept {
  return static_cast<core::MonotonicTimeMs>(esp_timer_get_time() / 1'000);
}

void wait_until(const core::MonotonicTimeMs deadline_ms) noexcept {
  const core::MonotonicTimeMs now_ms = monotonic_ms();
  if (deadline_ms <= now_ms) {
    return;
  }
  const core::MonotonicTimeMs duration_ms = deadline_ms - now_ms;
  const TickType_t ticks = pdMS_TO_TICKS(duration_ms);
  vTaskDelay(ticks == 0 ? 1 : ticks);
}

[[nodiscard]] core::IoStatus map_esp_status(const esp_err_t status) noexcept {
  if (status == ESP_OK) {
    return core::IoStatus::ok;
  }
  if (status == ESP_ERR_TIMEOUT) {
    return core::IoStatus::timeout;
  }
  if (status == ESP_ERR_NOT_FOUND) {
    return core::IoStatus::nack;
  }
  return core::IoStatus::bus_error;
}

class EspI2cBus final : public core::II2cBus {
 public:
  // ESP-IDF logging macros expand to nested control flow that inflates this metric.
  // NOLINTNEXTLINE(readability-function-cognitive-complexity)
  [[nodiscard]] bool initialize() noexcept {
    i2c_master_bus_config_t bus_config{};
    bus_config.i2c_port = I2C_NUM_0;
    bus_config.sda_io_num = static_cast<gpio_num_t>(CONFIG_AQI_SENSOR_I2C_SDA_GPIO);
    bus_config.scl_io_num = static_cast<gpio_num_t>(CONFIG_AQI_SENSOR_I2C_SCL_GPIO);
    bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_config.glitch_ignore_cnt = 7;
    bus_config.flags.enable_internal_pullup = CONFIG_AQI_SENSOR_I2C_INTERNAL_PULLUPS;

    esp_err_t status = i2c_new_master_bus(&bus_config, &bus_);
    if (status != ESP_OK) {
      ESP_LOGE(kLogTag, "I2C bus initialization failed: %s", esp_err_to_name(status));
      return false;
    }

    i2c_device_config_t device_config{};
    device_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device_config.device_address = 0x62;
    device_config.scl_speed_hz = CONFIG_AQI_SENSOR_I2C_CLOCK_HZ;
    status = i2c_master_bus_add_device(bus_, &device_config, &device_);
    if (status != ESP_OK) {
      ESP_LOGE(kLogTag, "SCD41 I2C endpoint initialization failed: %s", esp_err_to_name(status));
      shutdown();
      return false;
    }
    return true;
  }

  // ESP-IDF logging macros expand to nested control flow that inflates this metric.
  // NOLINTNEXTLINE(readability-function-cognitive-complexity)
  void shutdown() noexcept {
    if (device_ != nullptr) {
      const esp_err_t status = i2c_master_bus_rm_device(device_);
      if (status != ESP_OK) {
        ESP_LOGW(kLogTag, "I2C endpoint cleanup failed: %s", esp_err_to_name(status));
      }
      device_ = nullptr;
    }
    if (bus_ != nullptr) {
      const esp_err_t status = i2c_del_master_bus(bus_);
      if (status != ESP_OK) {
        ESP_LOGW(kLogTag, "I2C bus cleanup failed: %s", esp_err_to_name(status));
      }
      bus_ = nullptr;
    }
  }

  [[nodiscard]] core::IoStatus write(const std::uint8_t address,
                                     const std::span<const std::uint8_t> bytes) noexcept override {
    if (device_ == nullptr || address != 0x62) {
      return core::IoStatus::bus_error;
    }
    return map_esp_status(
        i2c_master_transmit(device_, bytes.data(), bytes.size(), kTransactionTimeoutMs));
  }

  [[nodiscard]] core::IoStatus read(const std::uint8_t address,
                                    const std::span<std::uint8_t> bytes) noexcept override {
    if (device_ == nullptr || address != 0x62) {
      return core::IoStatus::bus_error;
    }
    return map_esp_status(
        i2c_master_receive(device_, bytes.data(), bytes.size(), kTransactionTimeoutMs));
  }

 private:
  i2c_master_bus_handle_t bus_{};
  i2c_master_dev_handle_t device_{};
};

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_event(const core::DiagnosticEvent& event) noexcept {
  switch (event.id) {
    case core::DiagnosticEventId::acquisition_error:
      ESP_LOGW(kLogTag, "event=sensor.acquisition_error status=%u consecutive=%" PRIu32,
               static_cast<unsigned>(event.status), event.detail);
      break;
    case core::DiagnosticEventId::recovery_started:
      ESP_LOGW(kLogTag, "event=sensor.recovery_started");
      break;
    case core::DiagnosticEventId::recovery_succeeded:
      ESP_LOGI(kLogTag, "event=sensor.recovery_succeeded warmup=restarted");
      break;
    case core::DiagnosticEventId::recovery_failed:
      ESP_LOGW(kLogTag, "event=sensor.recovery_failed cycle=%" PRIu32, event.detail);
      break;
    case core::DiagnosticEventId::driver_failed:
      ESP_LOGE(kLogTag, "event=sensor.driver_failed reprobe=rate_limited");
      break;
    case core::DiagnosticEventId::identified:
    case core::DiagnosticEventId::measurement_accepted:
    case core::DiagnosticEventId::shutdown:
    case core::DiagnosticEventId::none:
      break;
  }
}

void log_source_change(const core::CanonicalResult& result) noexcept {
  if (!result.source_changed) {
    return;
  }
  ESP_LOGI(kLogTag,
           "event=aggregator.source_changed capability=%.*s previous=0x%012" PRIX64
           " current=0x%012" PRIX64,
           static_cast<int>(core::to_string(result.metric.capability).size()),
           core::to_string(result.metric.capability).data(), result.previous_source_instance_id,
           result.metric.provenance.source_instance_id);
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_snapshot(const core::StationSnapshot& snapshot) noexcept {
  const std::string_view co2_quality = core::to_string(snapshot.carbon_dioxide.quality);
  const std::string_view co2_reason = core::to_string(snapshot.carbon_dioxide.reason);
  const std::string_view temperature_quality = core::to_string(snapshot.temperature.quality);
  const std::string_view temperature_reason = core::to_string(snapshot.temperature.reason);
  const std::string_view humidity_quality = core::to_string(snapshot.relative_humidity.quality);
  const std::string_view humidity_reason = core::to_string(snapshot.relative_humidity.reason);
  const std::string_view factor = core::to_string(snapshot.attention.dominant_factor);
  const std::string_view action = core::to_string(snapshot.attention.primary_action);
  const std::string_view action_message = core::action_text(snapshot.attention.primary_action);
  const std::string_view driver_state = core::to_string(snapshot.sensor_health.state);

  ESP_LOGI(kLogTag,
           "event=station.snapshot.values serial=0x%012" PRIX64
           " state=%.*s last_success_ms=%" PRIu64 " last_error=%u retry=%" PRIu32
           " recovery=%u CO2=%.0fppm/%.*s/%.*s T=%.2fC/%.*s/%.*s "
           "RH=%.2f%%/%.*s/%.*s",
           snapshot.sensor_identity.serial_number, static_cast<int>(driver_state.size()),
           driver_state.data(), snapshot.sensor_health.last_success_ms,
           static_cast<unsigned>(snapshot.sensor_health.last_error),
           snapshot.sensor_health.consecutive_errors,
           static_cast<unsigned>(snapshot.sensor_health.recovery_cycle),
           snapshot.carbon_dioxide.value.float32_value, static_cast<int>(co2_quality.size()),
           co2_quality.data(), static_cast<int>(co2_reason.size()), co2_reason.data(),
           snapshot.temperature.value.float32_value, static_cast<int>(temperature_quality.size()),
           temperature_quality.data(), static_cast<int>(temperature_reason.size()),
           temperature_reason.data(), snapshot.relative_humidity.value.float32_value,
           static_cast<int>(humidity_quality.size()), humidity_quality.data(),
           static_cast<int>(humidity_reason.size()), humidity_reason.data());

  const core::ConditionResult& co2 = snapshot.attention.co2;
  const core::ConditionResult& comfort = snapshot.attention.comfort;
  const core::ConditionResult& overall = snapshot.attention.overall;
  ESP_LOGI(kLogTag,
           "event=station.snapshot.attention CO2=%.*s/%.*s/%.*s comfort=%.*s/%.*s/%.*s "
           "overall=%.*s/%.*s/%.*s factor=%.*s action_id=%.*s action_text=\"%.*s\"",
           static_cast<int>(core::to_string(co2.level).size()), core::to_string(co2.level).data(),
           static_cast<int>(core::to_string(co2.quality).size()),
           core::to_string(co2.quality).data(),
           static_cast<int>(core::to_string(co2.reason).size()), core::to_string(co2.reason).data(),
           static_cast<int>(core::to_string(comfort.level).size()),
           core::to_string(comfort.level).data(),
           static_cast<int>(core::to_string(comfort.quality).size()),
           core::to_string(comfort.quality).data(),
           static_cast<int>(core::to_string(comfort.reason).size()),
           core::to_string(comfort.reason).data(),
           static_cast<int>(core::to_string(overall.level).size()),
           core::to_string(overall.level).data(),
           static_cast<int>(core::to_string(overall.quality).size()),
           core::to_string(overall.quality).data(),
           static_cast<int>(core::to_string(overall.reason).size()),
           core::to_string(overall.reason).data(), static_cast<int>(factor.size()), factor.data(),
           static_cast<int>(action.size()), action.data(), static_cast<int>(action_message.size()),
           action_message.data());
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool configure_aggregator(core::Aggregator& aggregator,
                                        const core::ISensorDriver& driver) noexcept {
  for (const core::SourceCapabilityDescriptor& capability : driver.capabilities()) {
    const core::AggregatorStatus status =
        aggregator.add_source(capability, driver.identity().instance_id);
    if (status != core::AggregatorStatus::ok) {
      ESP_LOGE(kLogTag, "Invalid source profile for %.*s: status=%u",
               static_cast<int>(core::to_string(capability.capability).size()),
               core::to_string(capability.capability).data(), static_cast<unsigned>(status));
      return false;
    }
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool configure_evaluator_pipeline(core::EvaluatorPipeline& pipeline,
                                                core::AttentionEvaluator& evaluator) noexcept {
  constexpr std::array<core::CapabilityId, 3> external_inputs{
      core::CapabilityId::carbon_dioxide,
      core::CapabilityId::temperature,
      core::CapabilityId::relative_humidity,
  };
  core::PipelineStatus status = pipeline.add(evaluator);
  if (status == core::PipelineStatus::ok) {
    status = pipeline.build(external_inputs);
  }
  if (status != core::PipelineStatus::ok) {
    ESP_LOGE(kLogTag, "event=evaluator.pipeline_build_failed status=%u",
             static_cast<unsigned>(status));
    return false;
  }
  return true;
}

[[nodiscard]] bool configure_sensor_providers(core::SensorProviderRegistry& registry) noexcept {
  const core::ProviderRegistryStatus status = register_scd41_provider(registry);
  if (status != core::ProviderRegistryStatus::ok) {
    ESP_LOGE(kLogTag, "event=sensor.registry_registration_failed status=%u",
             static_cast<unsigned>(status));
    return false;
  }
  return true;
}

// The ESP-IDF main task has a deliberately small stack. The bounded source
// registry and presentation snapshot are long-lived station state, so keep
// them in fixed static storage rather than consuming the task stack or heap.
struct StationRuntime {
  EspI2cBus bus{};
  core::SensorProviderRegistry sensor_providers{};
  core::Aggregator aggregator{};
  core::AttentionEvaluator evaluator;
  core::EvaluatorPipeline evaluator_pipeline{};
  core::ProviderProbeResult probe{};
  core::DriverOperationResult operation{};
  core::CanonicalResult co2{};
  core::CanonicalResult temperature{};
  core::CanonicalResult humidity{};
  std::array<core::Metric, 3> canonical_inputs{};
  core::StationSnapshot snapshot{};
};

}  // namespace

// ESP-IDF logging and lifecycle cleanup make this target-only orchestration
// intentionally more branch-heavy than the host-tested domain components.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void run_scd41_station() noexcept {
  static StationRuntime runtime;

  ESP_LOGI(kLogTag,
           "Starting SCD41 walking skeleton: SDA=GPIO%d SCL=GPIO%d clock=%dHz "
           "internal_pullups=%s",
           CONFIG_AQI_SENSOR_I2C_SDA_GPIO, CONFIG_AQI_SENSOR_I2C_SCL_GPIO,
           CONFIG_AQI_SENSOR_I2C_CLOCK_HZ,
           CONFIG_AQI_SENSOR_I2C_INTERNAL_PULLUPS ? "enabled" : "disabled");

  if (!runtime.bus.initialize()) {
    return;
  }

  if (!configure_sensor_providers(runtime.sensor_providers)) {
    runtime.bus.shutdown();
    return;
  }
  runtime.probe = runtime.sensor_providers.begin_probe(kReferenceProbeEndpoint, monotonic_ms());
  while (runtime.probe.probe.state == core::ProbeState::pending) {
    wait_until(runtime.probe.probe.next_action_ms);
    runtime.probe = runtime.sensor_providers.step_probe(runtime.bus, monotonic_ms());
  }
  if (runtime.probe.probe.state != core::ProbeState::matched) {
    ESP_LOGE(kLogTag, "SCD41 positive identification failed: probe_state=%u status=%u",
             static_cast<unsigned>(runtime.probe.probe.state),
             static_cast<unsigned>(runtime.probe.probe.status));
    runtime.bus.shutdown();
    return;
  }

  core::ISensorDriver* const driver = runtime.sensor_providers.create(runtime.bus);
  if (driver == nullptr) {
    ESP_LOGE(kLogTag, "SCD41 provider did not create an instance after a positive match");
    runtime.bus.shutdown();
    return;
  }
  ESP_LOGI(kLogTag, "Identified SCD41 at 0x%02X, serial=0x%012" PRIX64 " ASC=%s",
           driver->identity().address, driver->identity().serial_number,
           driver->diagnostics().automatic_self_calibration_enabled ? "enabled" : "disabled");

  if (!configure_aggregator(runtime.aggregator, *driver)) {
    runtime.bus.shutdown();
    return;
  }
  if (!configure_evaluator_pipeline(runtime.evaluator_pipeline, runtime.evaluator)) {
    runtime.bus.shutdown();
    return;
  }
  runtime.operation = driver->start(monotonic_ms());
  if (runtime.operation.status != core::OperationStatus::ok) {
    ESP_LOGE(kLogTag, "SCD41 start failed: status=%u",
             static_cast<unsigned>(runtime.operation.status));
  }

  while (true) {
    wait_until(runtime.operation.next_action_ms);
    const core::MonotonicTimeMs now_ms = monotonic_ms();
    runtime.operation = driver->service(now_ms);
    runtime.aggregator.set_driver_state(driver->identity().instance_id, driver->state());
    for (const core::DiagnosticEvent& current_event : runtime.operation.events.values()) {
      log_event(current_event);
    }

    bool accepted_measurement = false;
    for (const core::Metric& metric : runtime.operation.metrics.values()) {
      const core::AggregatorStatus status = runtime.aggregator.ingest(metric);
      if (status != core::AggregatorStatus::ok) {
        ESP_LOGE(kLogTag, "Rejected raw metric %.*s: aggregator_status=%u",
                 static_cast<int>(core::to_string(metric.capability).size()),
                 core::to_string(metric.capability).data(), static_cast<unsigned>(status));
      } else {
        accepted_measurement = true;
      }
    }

    runtime.co2 = runtime.aggregator.canonical(core::CapabilityId::carbon_dioxide, now_ms);
    runtime.temperature = runtime.aggregator.canonical(core::CapabilityId::temperature, now_ms);
    runtime.humidity = runtime.aggregator.canonical(core::CapabilityId::relative_humidity, now_ms);
    log_source_change(runtime.co2);
    log_source_change(runtime.temperature);
    log_source_change(runtime.humidity);

    runtime.canonical_inputs = {
        runtime.co2.metric,
        runtime.temperature.metric,
        runtime.humidity.metric,
    };
    const core::PipelineStatus pipeline_status =
        runtime.evaluator_pipeline.evaluate(runtime.canonical_inputs, now_ms);
    if (pipeline_status != core::PipelineStatus::ok) {
      ESP_LOGE(kLogTag, "event=evaluator.pipeline_failed status=%u",
               static_cast<unsigned>(pipeline_status));
      continue;
    }

    // Assign the static snapshot in place. Aggregate assignment would create a
    // roughly 1 KiB temporary on the 3584-byte ESP-IDF main-task stack.
    runtime.snapshot.created_at_ms = now_ms;
    runtime.snapshot.sensor_identity = driver->identity();
    runtime.snapshot.sensor_health = driver->diagnostics();
    runtime.snapshot.carbon_dioxide = runtime.co2.metric;
    runtime.snapshot.temperature = runtime.temperature.metric;
    runtime.snapshot.relative_humidity = runtime.humidity.metric;
    runtime.snapshot.attention = runtime.evaluator.last_snapshot();
    if (accepted_measurement) {
      log_snapshot(runtime.snapshot);
    }
  }
}

}  // namespace aqi::sensors
