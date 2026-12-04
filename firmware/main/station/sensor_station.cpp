#include "station/sensor_station.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "diagnostics/cycle_log_format.h"
#include "enenra/auth/owner_auth.h"
#include "enenra/core/aggregator.h"
#include "enenra/core/attention.h"
#include "enenra/core/configuration.h"
#include "enenra/core/driver_input.h"
#include "enenra/core/evaluator.h"
#include "enenra/core/inventory.h"
#include "enenra/core/inventory_diagnostics.h"
#include "enenra/core/maintenance.h"
#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/core/significant_events.h"
#include "enenra/core/station_model.h"
#include "enenra/core/system_control.h"
#include "enenra/core/system_health.h"
#include "enenra/history/trend_history.h"
#include "enenra/location/location_configuration.h"
#include "enenra/mqtt/mqtt_configuration.h"
#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/network/network_configuration.h"
#include "enenra/network/network_configuration_transaction.h"
#include "enenra/network/network_runtime.h"
#include "enenra/platform/platform_diagnostics.h"
#include "enenra/presentation/rgb_led.h"
#include "enenra/time/system_time.h"
#include "enenra/time/time_configuration.h"
#include "enenra/weather/weather.h"
#include "enenra/weather/weather_configuration.h"
#include "enenra/web/status_runtime.h"
#include "platform/configuration_nvs.h"
#include "platform/display/waveshare_29318_display.h"
#include "platform/esp_i2c_bus.h"
#include "platform/esp_weather_provider.h"
#include "platform/inventory_nvs.h"
#include "platform/mqtt_adapter/esp_mqtt_platform.h"
#include "platform/network/esp_wifi_platform.h"
#include "platform/owner_credential_nvs.h"
#include "platform/owner_password_crypto.h"
#include "platform/posix_wall_clock_platform.h"
#include "platform/project_nvs_partition.h"
#if CONFIG_ENENRA_DRIVER_VEML7700
#include "enenra/peripherals/veml7700.h"
#endif
#if CONFIG_ENENRA_OUTPUT_SSD1306
#include "platform/ssd1306_u8g2.h"
#endif
#include "station/source_preferences.h"
#include "station/station_profile.h"
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
#include "enenra/sensors/bme280_bmp280_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
#include "enenra/sensors/bmp58x_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
#include "enenra/sensors/scd4x_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
#include "enenra/sensors/scd30_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
#include "enenra/evaluation/absolute_humidity.h"
#include "enenra/sensors/sgp30_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
#include "enenra/sensors/sgp4x_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
#include "enenra/sensors/sfa4x_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
#include "enenra/sensors/sht4x_registration.h"
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
#include "enenra/sensors/sps30_registration.h"
#endif
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace enenra::station {
namespace {

constexpr char kStationLogTag[] = "station";
constexpr char kAggregatorLogTag[] = "aggregator";
constexpr char kEvaluatorLogTag[] = "evaluator";
constexpr char kDriverInputLogTag[] = "driver_input";
constexpr char kHistoryLogTag[] = "history";
constexpr char kNetworkLogTag[] = "network";
constexpr char kPhaseCanonical[] = "canonical";
constexpr char kPhaseEvaluation[] = "evaluation";
constexpr char kPhaseInput[] = "input";
constexpr char kPhaseLifecycle[] = "lifecycle";
constexpr char kPhaseRaw[] = "raw";
constexpr char kPhaseSnapshot[] = "snapshot";
constexpr char kPhaseSource[] = "source";
constexpr core::MonotonicTimeMs kMaximumSchedulerSleepMs = 60'000;
constexpr core::MonotonicTimeMs kSnapshotLogIntervalMs = 5'000;
constexpr core::MonotonicTimeMs kNetworkServiceIntervalMs = 100;

#if !CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY
#error "The maintained target requires external BSS memory for bounded bulk volatile storage"
#endif

EXT_RAM_BSS_ATTR history::TrendHistoryStorage trend_history_storage;
EXT_RAM_BSS_ATTR weather::WeatherStorage weather_storage;
EXT_RAM_BSS_ATTR WeatherTransportStorage weather_transport_storage;
EXT_RAM_BSS_ATTR mqtt::MqttPayloadStorage mqtt_payload_storage;
EXT_RAM_BSS_ATTR mqtt::MqttPayloadStorage mqtt_transport_payload_storage;

enum class BulkStorageStatus : std::uint8_t {
  ready,
  psram_unavailable,
  placement_invalid,
};

[[nodiscard]] BulkStorageStatus bulk_storage_status() noexcept {
  if (!esp_psram_is_initialized()) {
    return BulkStorageStatus::psram_unavailable;
  }
  return esp_ptr_external_ram(&trend_history_storage) && esp_ptr_external_ram(&weather_storage) &&
                 esp_ptr_external_ram(&weather_transport_storage) &&
                 esp_ptr_external_ram(&mqtt_payload_storage) &&
                 esp_ptr_external_ram(&mqtt_transport_payload_storage)
             ? BulkStorageStatus::ready
             : BulkStorageStatus::placement_invalid;
}

[[nodiscard]] constexpr std::string_view to_string(const BulkStorageStatus status) noexcept {
  switch (status) {
    case BulkStorageStatus::ready:
      return "ready";
    case BulkStorageStatus::psram_unavailable:
      return "psram_unavailable";
    case BulkStorageStatus::placement_invalid:
      return "placement_invalid";
  }
  return "placement_invalid";
}

// Monotonic scheduling and compile-time diagnostic selection.
struct CycleId {
  std::uint64_t value{};
};

[[nodiscard]] constexpr CycleId next_cycle_id(const CycleId current) noexcept {
  return {.value =
              current.value == std::numeric_limits<std::uint64_t>::max() ? 1U : current.value + 1U};
}

[[nodiscard]] constexpr bool capability_available(const core::CapabilityMask capabilities,
                                                  const core::CapabilityId capability) noexcept {
  return (capabilities & core::capability_bit(capability)) != 0U;
}

[[nodiscard]] constexpr bool diagnostic_tag_selected(const std::string_view tags,
                                                     const std::string_view tag) noexcept {
  if (tags == "all") {
    return true;
  }
  std::size_t begin = 0;
  while (begin < tags.size()) {
    const std::size_t separator = tags.find(',', begin);
    const std::size_t end = separator == std::string_view::npos ? tags.size() : separator;
    if (tags.substr(begin, end - begin) == tag) {
      return true;
    }
    if (separator == std::string_view::npos) {
      break;
    }
    begin = separator + 1;
  }
  return false;
}

static_assert(diagnostic_tag_selected("scd4x,aggregator", "scd4x"));
static_assert(diagnostic_tag_selected("scd4x,aggregator", "aggregator"));
static_assert(!diagnostic_tag_selected("scd4x,aggregator", "bme280_bmp280"));
static_assert(diagnostic_tag_selected("all", "future_owner"));

#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
constexpr std::string_view kDiagnosticLogTags{ENENRA_DIAGNOSTIC_LOG_TAGS};
constexpr bool kAggregatorDebugEnabled =
    diagnostic_tag_selected(kDiagnosticLogTags, kAggregatorLogTag);
constexpr bool kEvaluatorDebugEnabled =
    diagnostic_tag_selected(kDiagnosticLogTags, kEvaluatorLogTag);
constexpr bool kStationDebugEnabled = diagnostic_tag_selected(kDiagnosticLogTags, kStationLogTag);
constexpr bool kDriverInputDebugEnabled =
    diagnostic_tag_selected(kDiagnosticLogTags, kDriverInputLogTag);
constexpr bool kNetworkDebugEnabled = diagnostic_tag_selected(kDiagnosticLogTags, kNetworkLogTag);
constexpr std::array<const char*, 10> kProjectDiagnosticTags{{
    kStationLogTag,
    kAggregatorLogTag,
    kEvaluatorLogTag,
    kDriverInputLogTag,
    kHistoryLogTag,
    kNetworkLogTag,
    "web_status",
    "rgb",
    "ssd1306",
    "display",
}};

void configure_diagnostic_log_levels() noexcept {
  for (const char* const tag : kProjectDiagnosticTags) {
    if (diagnostic_tag_selected(kDiagnosticLogTags, tag)) {
      esp_log_level_set(tag, ESP_LOG_DEBUG);
    }
  }
}

void configure_driver_diagnostic_log_level(const char* const driver_type) noexcept {
  if (diagnostic_tag_selected(kDiagnosticLogTags, driver_type)) {
    esp_log_level_set(driver_type, ESP_LOG_DEBUG);
  }
}
#endif

[[nodiscard]] core::MonotonicTimeMs monotonic_ms() noexcept {
  return static_cast<core::MonotonicTimeMs>(esp_timer_get_time() / 1'000);
}

[[nodiscard]] std::uint64_t monotonic_us() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time());
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void record_significant_event(core::SignificantEventRing& ring,
                              const core::SignificantEvent& event) noexcept {
  const bool recorded = web::status_server_running()
                            ? web::append_significant_event(event)
                            : ring.append(event) == core::SignificantEventRingStatus::ok;
  if (!recorded) {
    ESP_LOGE(kStationLogTag, "event=diagnostics.significant_event_append_failed kind=%.*s",
             static_cast<int>(core::to_string(event.kind).size()),
             core::to_string(event.kind).data());
  }
}

void wait_until(const core::MonotonicTimeMs deadline_ms) noexcept {
  const core::MonotonicTimeMs now_ms = monotonic_ms();
  if (deadline_ms <= now_ms) {
    return;
  }
  const core::MonotonicTimeMs duration_ms =
      std::min(deadline_ms - now_ms, kMaximumSchedulerSleepMs);
  const TickType_t ticks = pdMS_TO_TICKS(duration_ms);
  vTaskDelay(ticks == 0 ? 1 : ticks);
}

// Structured diagnostic projection. These helpers observe common contracts only.
// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_event(core::SignificantEventRing& ring, const core::DriverIdentity& identity,
               const core::DiagnosticEvent& event,
               const core::DriverDiagnosticSnapshot& diagnostics, const CycleId cycle_id) noexcept {
  const std::string_view model = identity.model;
  const std::string_view status = core::to_string(event.error.status);
  const std::string_view context = core::to_string(event.error.context);
  const std::string_view io_operation = core::to_string(event.error.operation);
  core::SignificantEventKind significant_kind = core::SignificantEventKind::none;
  switch (event.id) {
    case core::DiagnosticEventId::recovery_started:
      significant_kind = core::SignificantEventKind::recovery_started;
      break;
    case core::DiagnosticEventId::recovery_succeeded:
      significant_kind = core::SignificantEventKind::recovery_succeeded;
      break;
    case core::DiagnosticEventId::recovery_failed:
      significant_kind = core::SignificantEventKind::recovery_failed;
      break;
    case core::DiagnosticEventId::driver_failed:
      significant_kind = core::SignificantEventKind::sensor_failed;
      break;
    case core::DiagnosticEventId::device_fault:
      significant_kind = core::SignificantEventKind::sensor_device_fault;
      break;
    case core::DiagnosticEventId::none:
    case core::DiagnosticEventId::identified:
    case core::DiagnosticEventId::measurement_accepted:
    case core::DiagnosticEventId::measurement_accuracy_not_guaranteed:
    case core::DiagnosticEventId::acquisition_error:
    case core::DiagnosticEventId::measurement_rejected:
    case core::DiagnosticEventId::device_status_read_failed:
    case core::DiagnosticEventId::shutdown:
      break;
  }
  if (significant_kind != core::SignificantEventKind::none) {
    record_significant_event(ring, {.timestamp_ms = event.timestamp_ms,
                                    .subject_instance_id = identity.instance_id,
                                    .error = event.error,
                                    .kind = significant_kind});
  }
  switch (event.id) {
    case core::DiagnosticEventId::acquisition_error:
      ESP_LOGW(
          identity.driver_type,
          ENENRA_CYCLE_LOG_PREFIX "event=sensor.acquisition_error model=%.*s instance=0x%012" PRIX64
                                  " event_ms=%" PRIu64
                                  " status=%.*s context=%.*s io_operation=%.*s detail=0x%08" PRIX32
                                  " consecutive_errors=%" PRIu32,
          cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
          identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()), status.data(),
          static_cast<int>(context.size()), context.data(), static_cast<int>(io_operation.size()),
          io_operation.data(), event.error.detail, diagnostics.consecutive_errors);
      break;
    case core::DiagnosticEventId::measurement_rejected:
      ESP_LOGW(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.measurement_rejected model=%.*s instance=0x%012" PRIX64
               " event_ms=%" PRIu64 " status=%.*s context=%.*s value_index=%" PRIu32
               " value=%.9g value_bits=0x%08" PRIX32 " consecutive_errors=%" PRIu32,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(), event.error.detail,
               static_cast<double>(std::bit_cast<float>(event.event_detail)), event.event_detail,
               diagnostics.consecutive_errors);
      break;
    case core::DiagnosticEventId::measurement_accuracy_not_guaranteed:
      ESP_LOGW(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.measurement_accuracy_not_guaranteed model=%.*s"
               " instance=0x%012" PRIX64 " event_ms=%" PRIu64
               " status=%.*s context=%.*s value_index=%" PRIu32
               " value=%.9g value_bits=0x%08" PRIX32 " lifecycle_state=%.*s",
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(), event.error.detail,
               static_cast<double>(std::bit_cast<float>(event.event_detail)), event.event_detail,
               static_cast<int>(core::to_string(diagnostics.state).size()),
               core::to_string(diagnostics.state).data());
      break;
    case core::DiagnosticEventId::recovery_started:
      ESP_LOGW(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.recovery_started model=%.*s instance=0x%012" PRIX64
               " event_ms=%" PRIu64
               " status=%.*s context=%.*s io_operation=%.*s detail=0x%08" PRIX32,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(),
               static_cast<int>(io_operation.size()), io_operation.data(), event.error.detail);
      break;
    case core::DiagnosticEventId::recovery_succeeded:
      ESP_LOGI(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.recovery_succeeded model=%.*s instance=0x%012" PRIX64
               " event_ms=%" PRIu64,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms);
      break;
    case core::DiagnosticEventId::recovery_failed:
      ESP_LOGW(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.recovery_failed model=%.*s instance=0x%012" PRIX64 " event_ms=%" PRIu64
               " status=%.*s context=%.*s io_operation=%.*s"
               " detail=0x%08" PRIX32 " recovery_cycle=%" PRIu32,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(),
               static_cast<int>(io_operation.size()), io_operation.data(), event.error.detail,
               event.event_detail);
      break;
    case core::DiagnosticEventId::driver_failed:
      ESP_LOGE(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.driver_failed model=%.*s instance=0x%012" PRIX64 " event_ms=%" PRIu64
               " status=%.*s context=%.*s io_operation=%.*s"
               " detail=0x%08" PRIX32 " reprobe=rate_limited",
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(),
               static_cast<int>(io_operation.size()), io_operation.data(), event.error.detail);
      break;
    case core::DiagnosticEventId::device_status_read_failed:
      ESP_LOGW(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX
               "event=sensor.device_status_read_failed model=%.*s instance=0x%012" PRIX64
               " event_ms=%" PRIu64
               " status=%.*s context=%.*s io_operation=%.*s detail=0x%08" PRIX32,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(),
               static_cast<int>(io_operation.size()), io_operation.data(), event.error.detail);
      break;
    case core::DiagnosticEventId::device_fault:
      ESP_LOGE(identity.driver_type,
               ENENRA_CYCLE_LOG_PREFIX "event=sensor.device_fault model=%.*s instance=0x%012" PRIX64
                                       " event_ms=%" PRIu64
                                       " status=%.*s context=%.*s raw_status=0x%08" PRIX32,
               cycle_id.value, kPhaseLifecycle, static_cast<int>(model.size()), model.data(),
               identity.instance_id, event.timestamp_ms, static_cast<int>(status.size()),
               status.data(), static_cast<int>(context.size()), context.data(), event.error.detail);
      break;
    case core::DiagnosticEventId::identified:
    case core::DiagnosticEventId::measurement_accepted:
    case core::DiagnosticEventId::shutdown:
    case core::DiagnosticEventId::none:
      break;
  }
}

void log_source_change(core::SignificantEventRing& ring, const core::CanonicalResult& result,
                       const core::MonotonicTimeMs now_ms, const CycleId cycle_id) noexcept {
  if (!result.source_changed) {
    return;
  }
  core::SignificantEventKind event_kind = core::SignificantEventKind::source_selected;
  if (result.selected_source_instance_id == 0U) {
    event_kind = core::SignificantEventKind::source_unavailable;
  } else if (result.using_fallback) {
    event_kind = core::SignificantEventKind::source_fallback;
  } else if (result.previous_source_instance_id != 0U &&
             result.previous_source_instance_id != result.preferred_source_instance_id) {
    event_kind = core::SignificantEventKind::source_restored;
  }
  record_significant_event(ring, {.timestamp_ms = now_ms,
                                  .subject_instance_id = result.selected_source_instance_id,
                                  .related_instance_id = result.previous_source_instance_id,
                                  .preferred_instance_id = result.preferred_source_instance_id,
                                  .kind = event_kind,
                                  .capability = result.metric.capability});
  ESP_LOGI(kAggregatorLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=aggregator.source_changed capability=%.*s previous=0x%012" PRIX64
           " current=0x%012" PRIX64,
           cycle_id.value, kPhaseSource,
           static_cast<int>(core::to_string(result.metric.capability).size()),
           core::to_string(result.metric.capability).data(), result.previous_source_instance_id,
           result.metric.provenance.source_instance_id);
}

[[nodiscard]] core::MonotonicTimeMs metric_age_ms(const core::Metric& metric,
                                                  const core::MonotonicTimeMs now_ms) noexcept {
  return core::monotonic_elapsed(now_ms, metric.timestamp_ms);
}

[[nodiscard]] float numeric_metric_value(const core::Metric& metric) noexcept {
  return metric.value.type == core::ValueType::uint32
             ? static_cast<float>(metric.value.uint32_value)
             : metric.value.float32_value;
}

[[nodiscard]] const core::Metric* find_metric(const std::span<const core::Metric> metrics,
                                              const core::CapabilityId capability) noexcept {
  const auto found = std::ranges::find_if(metrics, [capability](const core::Metric& metric) {
    return metric.capability == capability;
  });
  return found == metrics.end() ? nullptr : &*found;
}

#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
[[nodiscard]] bool should_log_derived_metric(const core::Metric& metric,
                                             const core::Metric& previous,
                                             const bool has_previous) noexcept {
  if (!has_previous) {
    return true;
  }
  if (!metric.has_value && !previous.has_value) {
    return metric.capability != previous.capability || metric.quality != previous.quality ||
           metric.reason != previous.reason || metric.kind != previous.kind ||
           metric.provenance.producer_id != previous.provenance.producer_id;
  }
  return metric.capability != previous.capability || metric.value.type != previous.value.type ||
         numeric_metric_value(metric) != numeric_metric_value(previous) ||
         metric.timestamp_ms != previous.timestamp_ms || metric.quality != previous.quality ||
         metric.reason != previous.reason || metric.kind != previous.kind ||
         metric.provenance.producer_id != previous.provenance.producer_id ||
         metric.provenance.source_instance_id != previous.provenance.source_instance_id ||
         metric.provenance.contributor_mask != previous.provenance.contributor_mask ||
         metric.provenance.additional_source_instance_ids !=
             previous.provenance.additional_source_instance_ids ||
         metric.has_value != previous.has_value;
}
#endif

#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_debug_derived_metric(const core::Metric& metric, const core::MonotonicTimeMs now_ms,
                              const CycleId cycle_id) noexcept {
  if constexpr (!kEvaluatorDebugEnabled) {
    static_cast<void>(metric);
    static_cast<void>(now_ms);
    static_cast<void>(cycle_id);
    return;
  }
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  const std::string_view unit = core::to_string(descriptor.unit);
  const std::string_view quality = core::to_string(metric.quality);
  const std::string_view reason = core::to_string(metric.reason);
  if (!metric.has_value) {
    ESP_LOGD(
        kEvaluatorLogTag,
        ENENRA_CYCLE_LOG_PREFIX
        "event=evaluator.derived capability=%.*s value=none unit=%.*s quality=%.*s reason=%.*s "
        "producer=%.*s",
        cycle_id.value, kPhaseEvaluation, static_cast<int>(descriptor.stable_id.size()),
        descriptor.stable_id.data(), static_cast<int>(unit.size()), unit.data(),
        static_cast<int>(quality.size()), quality.data(), static_cast<int>(reason.size()),
        reason.data(), static_cast<int>(metric.provenance.producer_id.size()),
        metric.provenance.producer_id.data());
    return;
  }
  ESP_LOGD(kEvaluatorLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=evaluator.derived capability=%.*s value=%.3f unit=%.*s quality=%.*s reason=%.*s "
           "sample_ms=%" PRIu64 " age_ms=%" PRIu64 " producer=%.*s source_1=0x%012" PRIX64
           " source_2=0x%012" PRIX64,
           cycle_id.value, kPhaseEvaluation, static_cast<int>(descriptor.stable_id.size()),
           descriptor.stable_id.data(), numeric_metric_value(metric), static_cast<int>(unit.size()),
           unit.data(), static_cast<int>(quality.size()), quality.data(),
           static_cast<int>(reason.size()), reason.data(), metric.timestamp_ms,
           metric_age_ms(metric, now_ms), static_cast<int>(metric.provenance.producer_id.size()),
           metric.provenance.producer_id.data(), metric.provenance.source_instance_id,
           metric.provenance.additional_source_instance_ids[0]);
}
#endif

[[nodiscard]] std::string_view condition_level_or_none(
    const core::ConditionResult& condition) noexcept {
  return condition.has_level ? core::to_string(condition.level) : std::string_view{"none"};
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_device_metric(const core::DriverIdentity& identity, const core::Metric& metric,
                       const core::MonotonicTimeMs now_ms, const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if (!diagnostic_tag_selected(kDiagnosticLogTags, identity.driver_type)) {
    return;
  }
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  const std::string_view capability = descriptor.stable_id;
  const std::string_view unit = core::to_string(descriptor.unit);
  const std::string_view quality = core::to_string(metric.quality);
  const std::string_view reason = core::to_string(metric.reason);
  ESP_LOGD(identity.driver_type,
           ENENRA_CYCLE_LOG_PREFIX
           "event=sensor.measurement model=%.*s instance=0x%012" PRIX64
           " capability=%.*s value=%.3f unit=%.*s quality=%.*s reason=%.*s sample_ms=%" PRIu64
           " age_ms=%" PRIu64,
           cycle_id.value, kPhaseRaw, static_cast<int>(identity.model.size()),
           identity.model.data(), identity.instance_id, static_cast<int>(capability.size()),
           capability.data(), numeric_metric_value(metric), static_cast<int>(unit.size()),
           unit.data(), static_cast<int>(quality.size()), quality.data(),
           static_cast<int>(reason.size()), reason.data(), metric.timestamp_ms,
           metric_age_ms(metric, now_ms));
#else
  static_cast<void>(identity);
  static_cast<void>(metric);
  static_cast<void>(now_ms);
  static_cast<void>(cycle_id);
#endif
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_debug_canonical_metric(const core::Metric& metric, const core::MonotonicTimeMs now_ms,
                                const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if constexpr (!kAggregatorDebugEnabled) {
    static_cast<void>(metric);
    static_cast<void>(now_ms);
    static_cast<void>(cycle_id);
    return;
  }
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  const std::string_view capability = descriptor.stable_id;
  const std::string_view unit = core::to_string(descriptor.unit);
  const std::string_view quality = core::to_string(metric.quality);
  const std::string_view reason = core::to_string(metric.reason);
  if (!metric.has_value) {
    ESP_LOGD(kAggregatorLogTag,
             ENENRA_CYCLE_LOG_PREFIX
             "event=aggregator.current.metric capability=%.*s value=none unit=%.*s quality=%.*s "
             "reason=%.*s source=none",
             cycle_id.value, kPhaseCanonical, static_cast<int>(capability.size()),
             capability.data(), static_cast<int>(unit.size()), unit.data(),
             static_cast<int>(quality.size()), quality.data(), static_cast<int>(reason.size()),
             reason.data());
    return;
  }
  ESP_LOGD(
      kAggregatorLogTag,
      ENENRA_CYCLE_LOG_PREFIX
      "event=aggregator.current.metric capability=%.*s value=%.3f unit=%.*s quality=%.*s "
      "reason=%.*s sample_ms=%" PRIu64 " age_ms=%" PRIu64 " source=0x%012" PRIX64 " producer=%.*s",
      cycle_id.value, kPhaseCanonical, static_cast<int>(capability.size()), capability.data(),
      numeric_metric_value(metric), static_cast<int>(unit.size()), unit.data(),
      static_cast<int>(quality.size()), quality.data(), static_cast<int>(reason.size()),
      reason.data(), metric.timestamp_ms, metric_age_ms(metric, now_ms),
      metric.provenance.source_instance_id, static_cast<int>(metric.provenance.producer_id.size()),
      metric.provenance.producer_id.data());
#else
  static_cast<void>(metric);
  static_cast<void>(now_ms);
  static_cast<void>(cycle_id);
#endif
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_canonical_metric(const core::Metric& metric, const core::MonotonicTimeMs now_ms,
                          const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if constexpr (!kAggregatorDebugEnabled) {
    static_cast<void>(metric);
    static_cast<void>(now_ms);
    static_cast<void>(cycle_id);
    return;
  }
  const core::CapabilityDescriptor& descriptor = core::capability_descriptor(metric.capability);
  const std::string_view capability = descriptor.stable_id;
  const std::string_view unit = core::to_string(descriptor.unit);
  const std::string_view quality = core::to_string(metric.quality);
  const std::string_view reason = core::to_string(metric.reason);
  if (!metric.has_value) {
    ESP_LOGD(kAggregatorLogTag,
             ENENRA_CYCLE_LOG_PREFIX
             "event=aggregator.snapshot.metric capability=%.*s value=none unit=%.*s quality=%.*s "
             "reason=%.*s source=none",
             cycle_id.value, kPhaseCanonical, static_cast<int>(capability.size()),
             capability.data(), static_cast<int>(unit.size()), unit.data(),
             static_cast<int>(quality.size()), quality.data(), static_cast<int>(reason.size()),
             reason.data());
    return;
  }
  ESP_LOGD(
      kAggregatorLogTag,
      ENENRA_CYCLE_LOG_PREFIX
      "event=aggregator.snapshot.metric capability=%.*s value=%.3f unit=%.*s quality=%.*s "
      "reason=%.*s sample_ms=%" PRIu64 " age_ms=%" PRIu64 " source=0x%012" PRIX64 " producer=%.*s",
      cycle_id.value, kPhaseCanonical, static_cast<int>(capability.size()), capability.data(),
      numeric_metric_value(metric), static_cast<int>(unit.size()), unit.data(),
      static_cast<int>(quality.size()), quality.data(), static_cast<int>(reason.size()),
      reason.data(), metric.timestamp_ms, metric_age_ms(metric, now_ms),
      metric.provenance.source_instance_id, static_cast<int>(metric.provenance.producer_id.size()),
      metric.provenance.producer_id.data());
#else
  static_cast<void>(metric);
  static_cast<void>(now_ms);
  static_cast<void>(cycle_id);
#endif
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_attention_snapshot(const core::AttentionSnapshot& attention,
                            const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if constexpr (!kEvaluatorDebugEnabled) {
    static_cast<void>(attention);
    static_cast<void>(cycle_id);
    return;
  }
  const core::ConditionResult& co2 = attention.co2;
  const core::ConditionResult& particulate = attention.particulate;
  const core::ConditionResult& voc = attention.voc;
  const core::ConditionResult& nox = attention.nox;
  const core::ConditionResult& comfort = attention.comfort;
  const core::ConditionResult& overall = attention.overall;
  const std::string_view co2_level = condition_level_or_none(co2);
  const std::string_view particulate_level = condition_level_or_none(particulate);
  const std::string_view voc_level = condition_level_or_none(voc);
  const std::string_view nox_level = condition_level_or_none(nox);
  const std::string_view comfort_level = condition_level_or_none(comfort);
  const std::string_view overall_level = condition_level_or_none(overall);
  const std::string_view factor = core::to_string(attention.dominant_factor);
  const std::string_view action = core::to_string(attention.primary_action);
  const std::string_view action_message = core::action_text(attention.primary_action);
  ESP_LOGD(
      kEvaluatorLogTag,
      ENENRA_CYCLE_LOG_PREFIX "event=evaluator.snapshot profile=%.*s evaluated_ms=%" PRIu64
                              " co2=%.*s/%.*s/%.*s particulate=%.*s/%.*s/%.*s "
                              "voc=%.*s/%.*s/%.*s nox=%.*s/%.*s/%.*s "
                              "comfort=%.*s/%.*s/%.*s overall=%.*s/%.*s/%.*s factor=%.*s "
                              "action_id=%.*s action_text=\"%.*s\"",
      cycle_id.value, kPhaseEvaluation,
      static_cast<int>(core::AttentionEvaluator::kProfileId.size()),
      core::AttentionEvaluator::kProfileId.data(), attention.evaluated_at_ms,
      static_cast<int>(co2_level.size()), co2_level.data(),
      static_cast<int>(core::to_string(co2.quality).size()), core::to_string(co2.quality).data(),
      static_cast<int>(core::to_string(co2.reason).size()), core::to_string(co2.reason).data(),
      static_cast<int>(particulate_level.size()), particulate_level.data(),
      static_cast<int>(core::to_string(particulate.quality).size()),
      core::to_string(particulate.quality).data(),
      static_cast<int>(core::to_string(particulate.reason).size()),
      core::to_string(particulate.reason).data(), static_cast<int>(voc_level.size()),
      voc_level.data(), static_cast<int>(core::to_string(voc.quality).size()),
      core::to_string(voc.quality).data(), static_cast<int>(core::to_string(voc.reason).size()),
      core::to_string(voc.reason).data(), static_cast<int>(nox_level.size()), nox_level.data(),
      static_cast<int>(core::to_string(nox.quality).size()), core::to_string(nox.quality).data(),
      static_cast<int>(core::to_string(nox.reason).size()), core::to_string(nox.reason).data(),
      static_cast<int>(comfort_level.size()), comfort_level.data(),
      static_cast<int>(core::to_string(comfort.quality).size()),
      core::to_string(comfort.quality).data(),
      static_cast<int>(core::to_string(comfort.reason).size()),
      core::to_string(comfort.reason).data(), static_cast<int>(overall_level.size()),
      overall_level.data(), static_cast<int>(core::to_string(overall.quality).size()),
      core::to_string(overall.quality).data(),
      static_cast<int>(core::to_string(overall.reason).size()),
      core::to_string(overall.reason).data(), static_cast<int>(factor.size()), factor.data(),
      static_cast<int>(action.size()), action.data(), static_cast<int>(action_message.size()),
      action_message.data());
#else
  static_cast<void>(attention);
  static_cast<void>(cycle_id);
#endif
}

// Static topology and pipeline construction.
// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool configure_aggregator(core::Aggregator& aggregator,
                                        const core::ISensorDriver& driver) noexcept {
  for (const core::SourceCapabilityDescriptor& capability : driver.capabilities()) {
    const auto preference_rank =
        profile::source_preference_rank(capability.capability, capability.source_id);
    if (!preference_rank.has_value()) {
      ESP_LOGE(kAggregatorLogTag, "Missing source preference for %.*s",
               static_cast<int>(capability.source_id.size()), capability.source_id.data());
      return false;
    }
    const core::AggregatorStatus status =
        aggregator.add_source(capability, driver.identity().instance_id, *preference_rank);
    if (status != core::AggregatorStatus::ok) {
      ESP_LOGE(kAggregatorLogTag, "Invalid source profile for %.*s: status=%u",
               static_cast<int>(core::to_string(capability.capability).size()),
               core::to_string(capability.capability).data(), static_cast<unsigned>(status));
      return false;
    }
  }
  return true;
}

constexpr auto kEvaluatorExternalInputs = std::to_array<core::CapabilityId>({
    core::CapabilityId::carbon_dioxide,
    core::CapabilityId::total_volatile_organic_compounds,
    core::CapabilityId::temperature,
    core::CapabilityId::relative_humidity,
    core::CapabilityId::pm_mass_concentration_2_5,
    core::CapabilityId::pm_mass_concentration_10,
    core::CapabilityId::voc_index,
    core::CapabilityId::nox_index,
    core::CapabilityId::formaldehyde,
});

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool configure_evaluator_pipeline(
    core::EvaluatorPipeline& pipeline, core::AttentionEvaluator& attention_evaluator,
    core::IEvaluator* const runtime_input_evaluator) noexcept {
  core::PipelineStatus status = core::PipelineStatus::ok;
  if (runtime_input_evaluator != nullptr) {
    status = pipeline.add(*runtime_input_evaluator);
  }
  if (status == core::PipelineStatus::ok) {
    status = pipeline.add(attention_evaluator);
  }
  if (status == core::PipelineStatus::ok) {
    status = pipeline.build(kEvaluatorExternalInputs);
  }
  if (status != core::PipelineStatus::ok) {
    ESP_LOGE(kEvaluatorLogTag, "event=evaluator.pipeline_build_failed status=%u",
             static_cast<unsigned>(status));
    return false;
  }
  return true;
}

[[nodiscard]] bool inventory_contains_family(const core::AcceptedInventory& inventory,
                                             const std::string_view family) noexcept {
  return std::ranges::any_of(
      inventory.devices.values(),
      [family](const core::InventoryDevice& item) { return item.driver_type.view() == family; });
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool configure_sensor_providers(core::SensorProviderRegistry& registry,
                                              const core::AcceptedInventory* const accepted,
                                              const bool expose_all_compiled) noexcept {
  std::size_t expected_provider_count = 0U;
#if CONFIG_ENENRA_DRIVER_SCD4X
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "scd4x"))) {
    const core::ProviderRegistryStatus status = sensors::register_scd4x_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=scd4x status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "bmp58x"))) {
    const core::ProviderRegistryStatus status = sensors::register_bmp58x_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=bmp58x status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "sht4x"))) {
    const core::ProviderRegistryStatus status = sensors::register_sht4x_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=sht4x status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "scd30"))) {
    const core::ProviderRegistryStatus status = sensors::register_scd30_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=scd30 status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "bme280_bmp280"))) {
    const core::ProviderRegistryStatus status = sensors::register_bme280_bmp280_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag,
               "event=sensor.registry_registration_failed family=bme280_bmp280 status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "sgp30"))) {
    const core::ProviderRegistryStatus status = sensors::register_sgp30_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=sgp30 status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "sgp4x"))) {
    const core::ProviderRegistryStatus status = sensors::register_sgp4x_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=sgp4x status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "sfa4x"))) {
    const core::ProviderRegistryStatus status = sensors::register_sfa4x_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=sfa4x status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
  if (expose_all_compiled ||
      (accepted != nullptr && inventory_contains_family(*accepted, "sps30"))) {
    const core::ProviderRegistryStatus status = sensors::register_sps30_provider(registry);
    if (status != core::ProviderRegistryStatus::ok) {
      ESP_LOGE(kStationLogTag, "event=sensor.registry_registration_failed family=sps30 status=%u",
               static_cast<unsigned>(status));
      return false;
    }
    ++expected_provider_count;
  }
#endif
  if (registry.providers().size() != expected_provider_count) {
    ESP_LOGE(kStationLogTag, "event=sensor.registry_profile_mismatch registered=%u configured=%u",
             static_cast<unsigned>(registry.providers().size()),
             static_cast<unsigned>(expected_provider_count));
    return false;
  }
  return true;
}

struct DriverSlot {
  core::ISensorDriver* driver{};
  core::DriverOperationResult operation{};
  core::DriverState last_logged_state{core::DriverState::unavailable};
};

class StationConfigurationApplier final : public core::IConfigurationApplier {
 public:
  StationConfigurationApplier(presentation::RgbStatusOutput& output,
                              time::WallClockService& wall_clock,
                              mqtt::MqttTelemetry& mqtt_telemetry,
                              core::AttentionEvaluator& attention_evaluator) noexcept
      : output_(&output),
        wall_clock_(&wall_clock),
        mqtt_telemetry_(&mqtt_telemetry),
        attention_evaluator_(&attention_evaluator) {}

  [[nodiscard]] bool apply(const core::ConfigurationSnapshot& snapshot) noexcept override {
    std::uint8_t value{};
    if (!core::read_configuration_u8(snapshot, core::SettingId::indicator_brightness_level,
                                     value) ||
        value > static_cast<std::uint8_t>(presentation::IndicatorBrightnessLevel::bright) ||
        !time::read_configured_time_zone(snapshot, time_zone_scratch_) ||
        mqtt::read_mqtt_configuration(snapshot, mqtt_configuration_scratch_) !=
            mqtt::ConfigurationStatus::ok ||
        !core::read_attention_profile(snapshot, attention_profile_scratch_)) {
      return false;
    }
    if (wall_clock_->apply_time_zone(time_zone_scratch_.view()) !=
        time::TimeZoneApplyStatus::applied) {
      return false;
    }
    if (!mqtt_telemetry_->apply_configuration(mqtt_configuration_scratch_, monotonic_ms())) {
      return false;
    }
    output_->set_brightness_level(static_cast<presentation::IndicatorBrightnessLevel>(value),
                                  monotonic_ms());
    if (attention_profile_scratch_ != attention_evaluator_->profile()) {
      attention_evaluator_->configure_profile(attention_profile_scratch_, snapshot.generation);
    } else {
      attention_evaluator_->set_profile_generation(snapshot.generation);
    }
    return true;
  }

 private:
  presentation::RgbStatusOutput* output_{};
  time::WallClockService* wall_clock_{};
  mqtt::MqttTelemetry* mqtt_telemetry_{};
  core::AttentionEvaluator* attention_evaluator_{};
  time::TimeZoneName time_zone_scratch_{};
  mqtt::MqttConfiguration mqtt_configuration_scratch_{};
  core::AttentionProfile attention_profile_scratch_{};
};

// Keep the bounded lifetime orchestration state in static storage rather than on the station/main
// stack. Declaration order also preserves the non-owning constructor dependencies between adjacent
// members; minimizing padding by reordering those owners would make their lifetime contract less
// explicit. NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding)
struct StationRuntime {
  ProjectNvsPartition project_storage;
  NvsOwnerCredentialStorage owner_credential_storage{project_storage};
  PsaOwnerPasswordCrypto owner_password_crypto{};
  auth::OwnerCredentialService owner_credential_service{owner_credential_storage,
                                                        owner_password_crypto};
  NvsInventoryStorage inventory_storage{project_storage};
  core::InventoryRepository inventory_repository{inventory_storage};
  presentation::RgbStatusOutput rgb_output{};
  PosixWallClockPlatform wall_clock_platform{};
  time::WallClockService wall_clock{wall_clock_platform};
  WeatherProvider weather_provider{weather_transport_storage};
  weather::WeatherService weather_service{weather_provider, weather_storage};
  EspMqttPlatform mqtt_platform{mqtt_transport_payload_storage};
  mqtt::MqttTelemetry mqtt_telemetry{mqtt_platform, mqtt_payload_storage, {}};
  core::AttentionEvaluator attention_evaluator;
  core::ConfigurationRegistry configuration_registry{};
  NvsConfigurationStorage configuration_storage{project_storage};
  core::ConfigurationRepository configuration_repository{configuration_registry,
                                                         configuration_storage};
  StationConfigurationApplier configuration_applier{rgb_output, wall_clock, mqtt_telemetry,
                                                    attention_evaluator};
  core::ConfigurationService configuration_service{configuration_registry, configuration_repository,
                                                   configuration_applier};
  EspI2cBus bus{profile::kSensorI2cBusHardware, profile::kI2cEndpointProfiles};
  core::SensorProviderRegistry sensor_providers{};
  core::SensorProviderRegistry rescan_sensor_providers{};
  core::SystemControl system_control{};
  core::InventoryDiagnosticsSnapshot inventory_diagnostics{};
  core::DriverInputGraph input_graph{};
  core::DriverInputDiagnosticsSnapshot driver_input_diagnostics{};
  core::Aggregator aggregator{};
#if CONFIG_ENENRA_DRIVER_SGP30
  evaluation::AbsoluteHumidityEvaluator absolute_humidity_evaluator{};
#endif
  core::EvaluatorPipeline evaluator_pipeline{};
  core::StationModel station_model{};
  history::TrendHistoryService trend_history{trend_history_storage};
  core::SignificantEventRing significant_events{};
  EspWifiPlatform network_platform;
  EspNetworkEntropy network_entropy{};
  network::NetworkRuntime network_runtime{network_platform, network_entropy};
  network::NetworkConfigurationTransaction network_configuration_transaction{network_runtime,
                                                                             configuration_service};
  web::ConfigurationMutationSubmissionRequest configuration_mutation_request{};
  web::ConfigurationMutationExecutionResult configuration_result{};
  bool configuration_result_pending{};
  std::array<core::SettingUpdate, core::kConfigurationSettingCapacity> configuration_update_views{};
  network::StationNetworkConfiguration network_configuration{};
  web::NetworkConfigurationSubmissionRequest network_configuration_request{};
  web::InventoryControlSubmissionRequest inventory_control_request{};
  web::MaintenanceSubmissionRequest maintenance_request{};
  network::DeviceNetworkNames network_names{};
  weather::WeatherSnapshot weather_snapshot{};
  time::WallClockSnapshot web_time_snapshot{};
  core::MonotonicTimeMs network_next_service_ms{std::numeric_limits<core::MonotonicTimeMs>::max()};
  std::uint32_t last_sntp_event_revision{};
  std::uint64_t last_network_configuration_terminal_operation_id{};
  bool network_started{};
  core::SystemHealthSnapshot system_health{};
  core::StationLoopDiagnostics station_loop_diagnostics{};
  bool inventory_reconciliation_attempted{};
  bool inventory_diagnostics_available{};
  core::MaintenanceDiagnosticsSnapshot maintenance_diagnostics{};
  core::MaintenanceDiagnostic active_maintenance_diagnostic{};
  bool maintenance_diagnostics_dirty{true};
  bool maintenance_active{};
  EspI2cMasterBus system_bus{profile::kSystemI2cBusHardware};
  Waveshare29318Display display{};
#if CONFIG_ENENRA_DRIVER_VEML7700
  EspI2cEndpoint light_endpoint{};
  peripherals::Veml7700 light{};
#endif
#if CONFIG_ENENRA_OUTPUT_SSD1306
  Ssd1306U8g2Output ssd1306_output{};
#endif
  core::ProviderProbeResult probe{};
  std::array<DriverSlot, core::kSensorDriverCapacity> drivers{};
  core::BoundedVector<core::ISensorDriver*, core::kSensorDriverCapacity> discovered_drivers{};
  core::AcceptedInventory discovered_inventory{};
  core::InventoryReconciliation inventory_reconciliation{};
  std::size_t driver_count{};
  core::CapabilityMask expected_capabilities{};
  core::CanonicalResult co2{};
  core::CanonicalResult tvoc{};
  core::CanonicalResult voc_index{};
  core::CanonicalResult nox_index{};
  core::CanonicalResult equivalent_co2{};
  core::CanonicalResult temperature{};
  core::CanonicalResult humidity{};
  core::CanonicalResult pressure{};
  core::CanonicalResult formaldehyde{};
  std::array<core::CanonicalResult, profile::kParticulateCapabilities.size()> particulate{};
  std::array<core::Metric, kEvaluatorExternalInputs.size()> evaluator_inputs{};
  core::BoundedVector<core::Metric, core::kDriverInputCapacity> driver_inputs{};
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  core::Metric last_logged_absolute_humidity{};
#endif
  core::MonotonicTimeMs input_next_action_ms{};
  core::MonotonicTimeMs last_snapshot_log_ms{};
  CycleId cycle_id{};
  bool has_input_next_action{};
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  bool has_logged_absolute_humidity{};
#endif
};

void log_inventory_diagnostics_failure(
    const core::InventoryDiagnosticsBuildStatus status) noexcept {
  const std::string_view status_name = core::to_string(status);
  ESP_LOGE(kStationLogTag, "event=inventory.diagnostics_failed status=%.*s",
           static_cast<int>(status_name.size()), status_name.data());
}

void publish_inventory_diagnostics_current(StationRuntime& runtime,
                                           const core::MonotonicTimeMs now_ms) noexcept {
  const core::SystemControlSnapshot control = runtime.system_control.snapshot();
  const core::AcceptedInventory* observed = nullptr;
  core::InventoryObservationKind kind = core::InventoryObservationKind::current_discovery;
  if (control.has_proposal) {
    observed = runtime.system_control.proposal();
    kind = core::InventoryObservationKind::rescan_proposal;
  } else if (runtime.inventory_reconciliation_attempted) {
    observed = &runtime.discovered_inventory;
  }
  const core::InventoryDiagnosticsBuildStatus status = core::build_inventory_diagnostics_snapshot(
      {.captured_ms = now_ms,
       .load = runtime.inventory_repository.load_status(),
       .storage_detail = runtime.inventory_repository.last_storage_detail(),
       .accepted = runtime.inventory_repository.current(),
       .observed = observed,
       .observation_kind = kind,
       .control = control},
      runtime.inventory_diagnostics);
  runtime.inventory_diagnostics_available = status == core::InventoryDiagnosticsBuildStatus::ok;
  if (!runtime.inventory_diagnostics_available) {
    web::publish_inventory_diagnostics(nullptr);
    log_inventory_diagnostics_failure(status);
    return;
  }
  web::publish_inventory_diagnostics(&runtime.inventory_diagnostics);
}

void publish_inventory_control_state(StationRuntime& runtime,
                                     const core::MonotonicTimeMs now_ms) noexcept {
  if (!runtime.inventory_diagnostics_available) {
    publish_inventory_diagnostics_current(runtime, now_ms);
    return;
  }
  runtime.inventory_diagnostics.captured_ms = now_ms;
  runtime.inventory_diagnostics.control = runtime.system_control.snapshot();
  web::publish_inventory_diagnostics(&runtime.inventory_diagnostics);
}

[[nodiscard]] bool same_maintenance_diagnostic(const core::MaintenanceDiagnostic& left,
                                               const core::MaintenanceDiagnostic& right) noexcept {
  return left.operation == right.operation && left.state == right.state &&
         left.last_result.status == right.last_result.status &&
         left.last_result.context == right.last_result.context &&
         left.last_result.operation == right.last_result.operation &&
         left.last_result.detail == right.last_result.detail &&
         left.requested_ms == right.requested_ms && left.started_ms == right.started_ms &&
         left.completed_ms == right.completed_ms && left.deadline_ms == right.deadline_ms &&
         left.available == right.available && left.outcome_uncertain == right.outcome_uncertain;
}

void publish_maintenance_diagnostics_current(StationRuntime& runtime,
                                             const core::MonotonicTimeMs now_ms) noexcept {
  const core::MaintenanceDiagnosticsStatus status = core::build_maintenance_diagnostics(
      runtime.discovered_drivers.values(), now_ms, runtime.maintenance_diagnostics);
  runtime.maintenance_diagnostics_dirty = false;
  if (status != core::MaintenanceDiagnosticsStatus::ok) {
    web::publish_maintenance_diagnostics(nullptr);
    const std::string_view status_name = core::to_string(status);
    ESP_LOGE(kStationLogTag, "event=maintenance.diagnostics_failed status=%.*s",
             static_cast<int>(status_name.size()), status_name.data());
    return;
  }
  web::publish_maintenance_diagnostics(&runtime.maintenance_diagnostics);
}

void record_maintenance_event(StationRuntime& runtime, const core::SignificantEventKind kind,
                              const core::OperationError error,
                              const core::MonotonicTimeMs now_ms) noexcept {
  record_significant_event(runtime.significant_events,
                           {.timestamp_ms = now_ms,
                            .subject_instance_id = runtime.maintenance_request.instance_id,
                            .error = error,
                            .kind = kind,
                            .maintenance_operation = runtime.maintenance_request.operation});
}

[[nodiscard]] bool read_active_maintenance_diagnostic(
    const StationRuntime& runtime, core::MaintenanceDiagnostic& output) noexcept {
  for (std::size_t index = 0U; index < runtime.driver_count; ++index) {
    const DriverSlot& slot = runtime.drivers[index];
    if (slot.driver != nullptr &&
        slot.driver->identity().instance_id == runtime.maintenance_request.instance_id) {
      output = slot.driver->diagnostics().maintenance;
      return true;
    }
  }
  return false;
}

void update_configuration_health_after_mutation(
    StationRuntime& runtime, const web::ConfigurationMutationStatus status) noexcept {
  core::ConfigurationHealth& health = runtime.system_health.configuration;
  const core::ConfigurationSnapshot* const active = runtime.configuration_service.current();
  health.generation = active == nullptr ? 0U : active->generation;
  health.load = runtime.configuration_repository.load_status();
  health.storage_detail = runtime.configuration_repository.last_storage_detail();
  if (status == web::ConfigurationMutationStatus::applied) {
    health.status = core::SystemSubsystemStatus::healthy;
  } else if (status == web::ConfigurationMutationStatus::rollback_failed) {
    health.status = core::SystemSubsystemStatus::failed;
  } else if (status == web::ConfigurationMutationStatus::apply_failed ||
             status == web::ConfigurationMutationStatus::persistence_failed_rolled_back) {
    health.status = core::SystemSubsystemStatus::degraded;
  } else {
    return;
  }
  ++runtime.system_health.revision;
}

// Keep the snapshot return frame separate from the committed configuration decode.
[[gnu::noinline]] void publish_weather_snapshot(StationRuntime& runtime,
                                                const core::MonotonicTimeMs now_ms) noexcept {
  runtime.weather_snapshot = runtime.weather_service.snapshot(now_ms);
  web::publish_weather(runtime.weather_snapshot);
}

// Apply weather only after commit so a failed write leaves the active acquisition and cache intact.
// ESP-IDF logging expands the error report into several nested level checks.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[gnu::noinline]] void apply_committed_weather(StationRuntime& runtime,
                                               const core::ConfigurationSnapshot* active) noexcept {
  if (active == nullptr) {
    return;
  }
  const auto now_ms = monotonic_ms();
  weather::WeatherConfiguration configuration{};
  if (!weather::read_weather_configuration(*active, configuration) ||
      !runtime.weather_service.apply_configuration(configuration, now_ms)) {
    ESP_LOGE(kStationLogTag, "event=weather.committed_configuration_invalid");
    return;
  }
  publish_weather_snapshot(runtime, now_ms);
}

void publish_configuration_receipt(StationRuntime& runtime) noexcept {
  const auto& result = runtime.configuration_result;
  if (result.status == web::ConfigurationMutationStatus::applied &&
      !web::publish_configuration(runtime.configuration_service.current())) {
    return;
  }
  if (!web::publish_system_health(runtime.system_health)) {
    return;
  }
  runtime.configuration_result_pending = !web::publish_configuration_mutation_result(
      runtime.configuration_mutation_request.request_id, result.status, result.resulting_revision);
}

// Executes at most one fixed-capacity request in the station task so HTTP never mutates runtime
// configuration or NVS directly. NOLINTNEXTLINE(readability-function-cognitive-complexity)
void service_configuration_mutation(StationRuntime& runtime) noexcept {
  web::ConfigurationMutationSubmissionRequest& request = runtime.configuration_mutation_request;
  if (runtime.configuration_result_pending) {
    publish_configuration_receipt(runtime);
    return;
  }
  request = {};
  if (!web::take_configuration_mutation_request(request)) {
    return;
  }

  const web::ConfigurationMutationExecutionResult executed = web::execute_configuration_mutation(
      runtime.configuration_service, request, runtime.configuration_update_views);
  const core::ConfigurationSnapshot* const active = runtime.configuration_service.current();
  if (executed.status == web::ConfigurationMutationStatus::applied) {
    apply_committed_weather(runtime, active);
  }
  update_configuration_health_after_mutation(runtime, executed.status);
  runtime.configuration_result = executed;
  runtime.configuration_result_pending = true;
  publish_configuration_receipt(runtime);
  if (executed.status == web::ConfigurationMutationStatus::applied) {
    ESP_LOGI(kStationLogTag,
             "event=configuration.applied request_id=%" PRIu64 " resulting_revision=%" PRIu64
             " updates=%u",
             request.request_id, executed.resulting_revision,
             static_cast<unsigned>(request.updates.entries.size()));
  } else {
    ESP_LOGW(kStationLogTag,
             "event=configuration.rejected request_id=%" PRIu64 " expected_revision=%" PRIu64
             " resulting_revision=%" PRIu64 " status=%s",
             request.request_id, request.expected_revision, executed.resulting_revision,
             to_string(executed.status));
  }
  request.updates.clear();
}

void service_inventory_control_request(StationRuntime& runtime,
                                       const core::MonotonicTimeMs now_ms) noexcept {
  web::InventoryControlSubmissionRequest& request = runtime.inventory_control_request;
  request = {};
  if (!web::take_inventory_control_request(request)) {
    return;
  }
  const web::InventoryControlExecutionStatus status = web::execute_inventory_control_request(
      runtime.system_control, runtime.inventory_repository.current(), request);
  web::publish_inventory_control_result(request.request_id, status);
  const std::string_view command = web::to_string(request.command);
  const std::string_view result = web::to_string(status);
  const esp_log_level_t level =
      status == web::InventoryControlExecutionStatus::accepted ? ESP_LOG_INFO : ESP_LOG_WARN;
  ESP_LOG_LEVEL(level, kStationLogTag,
                "event=inventory_control.request_processed command=%.*s request_id=%" PRIu64
                " expected_generation=%" PRIu64 " status=%.*s",
                static_cast<int>(command.size()), command.data(), request.request_id,
                request.expected_generation, static_cast<int>(result.size()), result.data());
  if (status == web::InventoryControlExecutionStatus::accepted) {
    publish_inventory_control_state(runtime, now_ms);
  }
}

void log_maintenance_transition(const web::MaintenanceSubmissionRequest& request,
                                const core::MaintenanceDiagnostic& diagnostic) noexcept {
  const std::string_view operation = core::to_string(request.operation);
  const std::string_view state = core::to_string(diagnostic.state);
  const std::string_view status = core::to_string(diagnostic.last_result.status);
  const std::string_view context = core::to_string(diagnostic.last_result.context);
  const std::string_view io_operation = core::to_string(diagnostic.last_result.operation);
  const esp_log_level_t level =
      diagnostic.state == core::MaintenanceState::failed ? ESP_LOG_ERROR : ESP_LOG_INFO;
  ESP_LOG_LEVEL(level, kStationLogTag,
                "event=maintenance.state_changed request_id=%" PRIu64 " instance=0x%016" PRIX64
                " operation=%.*s state=%.*s status=%.*s"
                " context=%.*s io_operation=%.*s detail=0x%08" PRIX32 " requested_ms=%" PRIu64
                " started_ms=%" PRIu64 " completed_ms=%" PRIu64 " deadline_ms=%" PRIu64
                " outcome_uncertain=%d",
                request.request_id, request.instance_id, static_cast<int>(operation.size()),
                operation.data(), static_cast<int>(state.size()), state.data(),
                static_cast<int>(status.size()), status.data(), static_cast<int>(context.size()),
                context.data(), static_cast<int>(io_operation.size()), io_operation.data(),
                diagnostic.last_result.detail, diagnostic.requested_ms, diagnostic.started_ms,
                diagnostic.completed_ms, diagnostic.deadline_ms,
                diagnostic.outcome_uncertain ? 1 : 0);
}

[[nodiscard]] core::OperationStatus maintenance_admission_status(
    StationRuntime& runtime, const web::MaintenanceSubmissionRequest& request,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (runtime.maintenance_active) {
    return core::OperationStatus::busy;
  }
  if (runtime.system_control.action() != core::SystemControlAction::none) {
    return core::OperationStatus::invalid_state;
  }
  return core::request_maintenance(runtime.discovered_drivers.values(), request.instance_id,
                                   request.operation, now_ms, request.parameters);
}

void publish_maintenance_unavailable(StationRuntime& runtime,
                                     const web::MaintenanceSubmissionRequest& request,
                                     const core::OperationStatus status,
                                     const core::MonotonicTimeMs now_ms) noexcept {
  web::publish_maintenance_admission(request.request_id, status, now_ms);
  const core::OperationError error =
      core::operation_error(status, core::OperationContext::maintenance);
  record_maintenance_event(runtime, core::SignificantEventKind::maintenance_unavailable, error,
                           now_ms);
  const std::string_view operation = core::to_string(request.operation);
  const std::string_view status_name = core::to_string(status);
  ESP_LOGW(kStationLogTag,
           "event=maintenance.request_unavailable request_id=%" PRIu64 " instance=0x%016" PRIX64
           " operation=%.*s status=%.*s",
           request.request_id, request.instance_id, static_cast<int>(operation.size()),
           operation.data(), static_cast<int>(status_name.size()), status_name.data());
}

void publish_maintenance_accepted(StationRuntime& runtime,
                                  const web::MaintenanceSubmissionRequest& request,
                                  const core::MaintenanceDiagnostic& diagnostic,
                                  const core::MonotonicTimeMs now_ms) noexcept {
  web::publish_maintenance_admission(request.request_id, core::OperationStatus::pending, now_ms);
  runtime.maintenance_active = true;
  runtime.active_maintenance_diagnostic = diagnostic;
  web::publish_maintenance_progress(request.request_id, diagnostic);
  record_maintenance_event(runtime, core::SignificantEventKind::maintenance_accepted,
                           diagnostic.last_result, now_ms);
  log_maintenance_transition(request, diagnostic);
}

void service_maintenance_request(StationRuntime& runtime,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  web::MaintenanceSubmissionRequest request{};
  if (!web::take_maintenance_request(request)) {
    return;
  }
  runtime.maintenance_request = request;
  runtime.maintenance_diagnostics_dirty = true;
  const core::OperationStatus status = maintenance_admission_status(runtime, request, now_ms);
  if (status != core::OperationStatus::pending) {
    publish_maintenance_unavailable(runtime, request, status, now_ms);
    return;
  }

  core::MaintenanceDiagnostic diagnostic{};
  if (!read_active_maintenance_diagnostic(runtime, diagnostic)) {
    publish_maintenance_unavailable(runtime, request, core::OperationStatus::no_match, now_ms);
    return;
  }
  publish_maintenance_accepted(runtime, request, diagnostic, now_ms);
}

void service_active_maintenance(StationRuntime& runtime,
                                const core::MonotonicTimeMs now_ms) noexcept {
  if (!runtime.maintenance_active) {
    return;
  }
  core::MaintenanceDiagnostic current{};
  if (!read_active_maintenance_diagnostic(runtime, current)) {
    current = {
        .operation = runtime.maintenance_request.operation,
        .state = core::MaintenanceState::failed,
        .last_result = core::operation_error(core::OperationStatus::no_match,
                                             core::OperationContext::maintenance),
        .requested_ms = runtime.active_maintenance_diagnostic.requested_ms,
        .completed_ms = now_ms,
    };
  }
  if (same_maintenance_diagnostic(current, runtime.active_maintenance_diagnostic)) {
    return;
  }
  web::publish_maintenance_progress(runtime.maintenance_request.request_id, current);
  runtime.maintenance_diagnostics_dirty = true;

  core::SignificantEventKind kind = core::SignificantEventKind::none;
  switch (current.state) {
    case core::MaintenanceState::accepted:
      kind = core::SignificantEventKind::maintenance_accepted;
      break;
    case core::MaintenanceState::running:
      kind = core::SignificantEventKind::maintenance_running;
      break;
    case core::MaintenanceState::succeeded:
      kind = core::SignificantEventKind::maintenance_succeeded;
      break;
    case core::MaintenanceState::failed:
      kind = core::SignificantEventKind::maintenance_failed;
      break;
    case core::MaintenanceState::unavailable:
    case core::MaintenanceState::idle:
      kind = core::SignificantEventKind::maintenance_unavailable;
      break;
  }
  if (current.state != runtime.active_maintenance_diagnostic.state &&
      kind != core::SignificantEventKind::none) {
    record_maintenance_event(runtime, kind, current.last_result, now_ms);
    log_maintenance_transition(runtime.maintenance_request, current);
  }
  runtime.active_maintenance_diagnostic = current;
  if (current.state == core::MaintenanceState::succeeded ||
      current.state == core::MaintenanceState::failed ||
      current.state == core::MaintenanceState::unavailable ||
      current.state == core::MaintenanceState::idle) {
    runtime.maintenance_active = false;
  }
}

void publish_network_bootstrap(StationRuntime& runtime,
                               const core::MonotonicTimeMs now_ms) noexcept {
  const auto bootstrap = runtime.network_runtime.bootstrap_presentation();
  runtime.display.publish_bootstrap(bootstrap, runtime.network_platform.captive_address());
#if CONFIG_ENENRA_OUTPUT_SSD1306
  runtime.ssd1306_output.publish_bootstrap(&bootstrap, now_ms);
#else
  static_cast<void>(now_ms);
#endif
}

// The two event inputs remain one ordered arbitration step; ESP-IDF logging macros inflate the
// static complexity reported for this bounded function.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void service_system_time(StationRuntime& runtime, const core::MonotonicTimeMs now_ms) noexcept {
  const network::NetworkRuntimeSnapshot network_state = runtime.network_runtime.snapshot();
  bool changed = false;
  bool manual_processed = false;
  if (network_state.sntp_event_revision != runtime.last_sntp_event_revision) {
    runtime.last_sntp_event_revision = network_state.sntp_event_revision;
    if (network_state.sntp_state == network::SntpSynchronizationState::synchronized &&
        network_state.last_sntp_success_unix_seconds > 0) {
      changed = runtime.wall_clock.observe_synchronization({
          .source = time::WallClockSource::sntp,
          .utc_unix_seconds = network_state.last_sntp_success_unix_seconds,
          .observed_ms = now_ms,
      });
    } else if (network_state.sntp_state == network::SntpSynchronizationState::failed) {
      changed = runtime.wall_clock.observe_failure({
          .source = time::WallClockSource::sntp,
          .detail = network_state.last_sntp_failure_detail,
          .observed_ms = now_ms,
      });
    }
  }

  web::ManualTimeSubmissionRequest manual_request{};
  if (web::take_manual_time_request(manual_request, now_ms)) {
    manual_processed = true;
    const time::ManualTimeSynchronizationResult result =
        runtime.wall_clock.synchronize_manual(manual_request.utc_unix_seconds, now_ms);
    web::publish_manual_time_result(manual_request.request_id, result, now_ms);
    changed = true;
    const std::string_view status = time::to_string(result.status);
    const esp_log_level_t level = result.status == time::ManualTimeSynchronizationStatus::applied
                                      ? ESP_LOG_INFO
                                      : ESP_LOG_WARN;
    ESP_LOG_LEVEL(level, kStationLogTag,
                  "event=system_time.manual_synchronization request_id=%" PRIu64
                  " status=%.*s utc_unix_seconds=%" PRId64 " detail=0x%08" PRIX32,
                  manual_request.request_id, static_cast<int>(status.size()), status.data(),
                  manual_request.utc_unix_seconds, result.detail);
  }
  const time::WallClockSnapshot snapshot = runtime.wall_clock.snapshot(now_ms);
  web::publish_system_time(snapshot);
  if (!changed || manual_processed) {
    return;
  }
  const std::string_view result = time::to_string(snapshot.last_result);
  const esp_log_level_t level = snapshot.last_result == time::WallClockSynchronizationResult::failed
                                    ? ESP_LOG_WARN
                                    : ESP_LOG_INFO;
  ESP_LOG_LEVEL(level, kStationLogTag,
                "event=system_time.synchronization result=%.*s source=%.*s "
                "utc_unix_seconds=%" PRId64 " detail=0x%08" PRIX32,
                static_cast<int>(result.size()), result.data(),
                static_cast<int>(time::to_string(snapshot.last_attempt_source).size()),
                time::to_string(snapshot.last_attempt_source).data(), snapshot.utc_unix_seconds,
                snapshot.last_detail);
}

// ESP-IDF logging macros expand into nested level checks.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[gnu::noinline]] void publish_network_operation(StationRuntime& runtime) noexcept {
  const network::NetworkConfigurationOperationSnapshot& operation =
      runtime.network_configuration_transaction.snapshot();
  if ((operation.state == network::NetworkConfigurationOperationState::succeeded ||
       operation.state == network::NetworkConfigurationOperationState::failed) &&
      operation.operation_id != 0U &&
      operation.operation_id != runtime.last_network_configuration_terminal_operation_id) {
    const std::string_view status = network::to_string(operation.status);
    if (operation.state == network::NetworkConfigurationOperationState::succeeded) {
      const core::ConfigurationSnapshot* const configuration =
          runtime.configuration_service.current();
      if (configuration != nullptr) {
        if (runtime.system_health.configuration.generation != configuration->generation) {
          update_configuration_health_after_mutation(runtime,
                                                     web::ConfigurationMutationStatus::applied);
        }
        if (!web::publish_configuration(configuration) ||
            !web::publish_system_health(runtime.system_health)) {
          return;
        }
        static_cast<void>(
            network::read_network_configuration(*configuration, runtime.network_configuration));
      }
      ESP_LOGI(kStationLogTag,
               "event=network.configuration_succeeded operation_id=%" PRIu64
               " resulting_revision=%" PRIu64,
               operation.operation_id, operation.resulting_generation);
    } else {
      const std::string_view platform_failure = network::to_string(operation.platform_failure);
      ESP_LOGW(kStationLogTag,
               "event=network.configuration_failed operation_id=%" PRIu64
               " status=%.*s platform_failure=%.*s detail=0x%08" PRIX32,
               operation.operation_id, static_cast<int>(status.size()), status.data(),
               static_cast<int>(platform_failure.size()), platform_failure.data(),
               operation.detail);
    }
    runtime.last_network_configuration_terminal_operation_id = operation.operation_id;
  }
  web::publish_network_configuration_operation(operation);
}

[[nodiscard]] presentation::WifiSetupResult service_local_wifi_setup(
    StationRuntime& runtime, const core::MonotonicTimeMs now_ms) noexcept {
  using presentation::WifiSetupAction;
  using presentation::WifiSetupResult;
  const auto action = runtime.display.take_wifi_setup_action();
  if (action == WifiSetupAction::none) {
    return WifiSetupResult::none;
  }
  if (!runtime.network_started) {
    return WifiSetupResult::failed;
  }
  const bool start = action == WifiSetupAction::start;
  if (runtime.network_runtime.bootstrap_presentation().applicable() == start) {
    return WifiSetupResult::succeeded;
  }
  const auto result = start ? runtime.network_runtime.activate_captive(now_ms)
                            : runtime.network_runtime.confirmed_stop_captive();
  if (result.status == network::NetworkRuntimeStatus::invalid_state) {
    return WifiSetupResult::busy;
  }
  return result.succeeded() ? WifiSetupResult::succeeded : WifiSetupResult::failed;
}

// Keep the network transaction's comparatively large status formatting frame out of the
// fixed-stack station loop. This boundary runs at the low-rate network service cadence.
// ESP-IDF logging macros expand to nested level checks around the bounded transaction states.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[gnu::noinline]] void service_network(StationRuntime& runtime,
                                       const core::MonotonicTimeMs now_ms) noexcept {
  if (!runtime.network_started) {
    const auto setup = service_local_wifi_setup(runtime, now_ms);
    if (setup != presentation::WifiSetupResult::none) {
      runtime.display.finish_wifi_setup(setup);
    }
    return;
  }
  if (now_ms < runtime.network_next_service_ms) {
    return;
  }
  web::NetworkConfigurationSubmissionRequest& request = runtime.network_configuration_request;
  request = {};
  if (web::take_network_configuration_request(request)) {
    const network::NetworkConfigurationStartResult started =
        runtime.network_configuration_transaction.start(
            request.candidate, {.expected_generation = request.expected_revision,
                                .now_ms = now_ms,
                                .change = request.change});
    web::publish_network_configuration_start(request.request_id, started);
    const std::string_view status = network::to_string(started.status);
    if (started.started()) {
      ESP_LOGI(kStationLogTag,
               "event=network.configuration_started request_id=%" PRIu64 " operation_id=%" PRIu64
               " expected_revision=%" PRIu64,
               request.request_id, started.operation_id, request.expected_revision);
    } else {
      const std::string_view runtime_status = network::to_string(started.runtime_status);
      const std::string_view platform_failure = network::to_string(started.platform_failure);
      ESP_LOGW(kStationLogTag,
               "event=network.configuration_rejected request_id=%" PRIu64
               " expected_revision=%" PRIu64
               " status=%.*s runtime_status=%.*s platform_failure=%.*s detail=0x%08" PRIX32,
               request.request_id, request.expected_revision, static_cast<int>(status.size()),
               status.data(), static_cast<int>(runtime_status.size()), runtime_status.data(),
               static_cast<int>(platform_failure.size()), platform_failure.data(), started.detail);
    }
  }
  runtime.network_runtime.service(now_ms);
  runtime.network_configuration_transaction.service(now_ms);
  const auto setup = service_local_wifi_setup(runtime, now_ms);
  service_system_time(runtime, now_ms);
  const network::NetworkRuntimeSnapshot network_state = runtime.network_runtime.snapshot();
  const time::WallClockSnapshot wall_time = runtime.wall_clock.snapshot(now_ms);
  runtime.weather_service.service(
      now_ms, network_state.station_state == network::NetworkStationState::connected, wall_time);
  publish_weather_snapshot(runtime, now_ms);
  runtime.mqtt_telemetry.service(
      runtime.station_model.current(),
      network_state.station_state == network::NetworkStationState::connected, now_ms,
      {.unix_seconds = wall_time.utc_unix_seconds,
       .valid = wall_time.validity == time::WallClockValidity::valid});
  web::publish_mqtt_diagnostics(runtime.mqtt_telemetry.diagnostics());
  web::publish_network_diagnostics(runtime.network_runtime.diagnostics());
  publish_network_operation(runtime);
  runtime.network_next_service_ms =
      std::min(core::monotonic_deadline_after(now_ms, kNetworkServiceIntervalMs),
               runtime.network_runtime.snapshot().next_action_ms);
  publish_network_bootstrap(runtime, now_ms);
  if (setup != presentation::WifiSetupResult::none) {
    runtime.display.finish_wifi_setup(setup);
  }
}

// ESP-IDF logging macros expand to nested level checks; the source-level startup flow remains
// bounded. Keep identity/profile temporaries out of the station task's already broad boot frame.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[gnu::noinline]] [[nodiscard]] bool initialize_network(StationRuntime& runtime) noexcept {
  const core::ConfigurationSnapshot* const snapshot = runtime.configuration_service.current();
  if (snapshot == nullptr ||
      network::read_network_configuration(*snapshot, runtime.network_configuration) !=
          network::NetworkConfigurationStatus::ok) {
    ESP_LOGE(kStationLogTag, "event=network.configuration_unavailable");
    return false;
  }

  std::array<std::uint8_t, 6> station_mac{};
  if (!EspWifiPlatform::read_station_mac(station_mac)) {
    ESP_LOGE(kStationLogTag, "event=network.identity_unavailable");
    return false;
  }
  const std::uint32_t mac_suffix = (static_cast<std::uint32_t>(station_mac[3]) << 16U) |
                                   (static_cast<std::uint32_t>(station_mac[4]) << 8U) |
                                   static_cast<std::uint32_t>(station_mac[5]);
  mqtt::DeviceIdentity mqtt_identity{};
  if (!mqtt::make_device_identity(station_mac, mqtt_identity) ||
      !runtime.mqtt_telemetry.set_device_identity(mqtt_identity)) {
    ESP_LOGE(kStationLogTag, "event=mqtt.identity_unavailable");
  } else if (!runtime.mqtt_platform.initialize()) {
    ESP_LOGE(kStationLogTag, "event=mqtt.worker_unavailable");
  }
  runtime.network_names = network::make_device_network_names(mac_suffix);
  const network::NetworkRuntimeResult result =
      runtime.network_runtime.initialize(runtime.network_configuration, mac_suffix);
  if (!result.succeeded()) {
    ESP_LOGE(kStationLogTag, "event=network.start_failed status=%u detail=0x%08" PRIX32,
             static_cast<unsigned>(result.status), result.detail);
    return false;
  }

  runtime.network_started = true;
  runtime.network_next_service_ms = monotonic_ms();
  const std::string_view protection = to_string(runtime.project_storage.snapshot().protection);
  const network::CaptiveAccessConfiguration* const captive =
      runtime.network_runtime.captive_configuration();
  if (captive != nullptr) {
    ESP_LOGI(kStationLogTag, "event=network.started mode=captive ssid=%.*s protection=%.*s",
             static_cast<int>(captive->ssid.view().size()), captive->ssid.view().data(),
             static_cast<int>(protection.size()), protection.data());
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
    if constexpr (kNetworkDebugEnabled) {
      ESP_LOGD(kNetworkLogTag, "event=network.captive_access passphrase=%.*s sensitive=true",
               static_cast<int>(captive->passphrase.view().size()),
               captive->passphrase.view().data());
    }
#endif
  } else {
    ESP_LOGI(kStationLogTag, "event=network.started mode=station protection=%.*s",
             static_cast<int>(protection.size()), protection.data());
  }
  service_configuration_mutation(runtime);
  service_network(runtime, monotonic_ms());
  return true;
}

EXT_RAM_BSS_ATTR core::PlatformDiagnosticsSnapshot display_platform_snapshot;

void publish_display_diagnostics(StationRuntime& runtime,
                                 const core::MonotonicTimeMs now_ms) noexcept {
  if (!runtime.display.diagnostics_due(now_ms) ||
      !platform::capture_platform_diagnostics(CONFIG_ESP_MAIN_TASK_STACK_SIZE,
                                              display_platform_snapshot)) {
    return;
  }
  display_platform_snapshot.station_loop = runtime.station_loop_diagnostics.snapshot();
  const auto network = runtime.network_runtime.diagnostics();
  const auto time = runtime.wall_clock.snapshot(now_ms);
  runtime.display.publish_diagnostics(runtime.station_model.current(), now_ms,
                                      {.system = runtime.system_health,
                                       .network = network,
                                       .time = time,
                                       .weather = runtime.weather_snapshot,
                                       .mqtt = runtime.mqtt_telemetry.diagnostics(),
                                       .platform = display_platform_snapshot,
                                       .web_running = web::status_server_running()});
}

void observe_station_loop(StationRuntime& runtime,
                          const core::MonotonicTimeMs scheduled_deadline_ms,
                          const std::uint64_t cycle_started_us,
                          const std::uint64_t cycle_finished_us) noexcept {
  if (!runtime.station_loop_diagnostics.observe({
          .scheduled_deadline_ms = scheduled_deadline_ms,
          .cycle_started_us = cycle_started_us,
          .cycle_finished_us = cycle_finished_us,
      })) {
    return;
  }
  core::StationLoopDiagnosticsSnapshot snapshot = runtime.station_loop_diagnostics.snapshot();
  snapshot.station_task_stack_available = platform::capture_current_task_stack(
      CONFIG_ESP_MAIN_TASK_STACK_SIZE, snapshot.station_task_stack);
  snapshot.task_execution = platform::capture_current_task_execution();
  web::publish_runtime_task_diagnostics(snapshot, runtime.weather_provider.diagnostics(),
                                        runtime.mqtt_platform.diagnostics());
}

void finalize_system_health(StationRuntime& runtime, const bool station_ready) noexcept {
  core::InventoryHealth& inventory = runtime.system_health.inventory;
  inventory.load = runtime.inventory_repository.load_status();
  if (inventory.load != core::InventoryLoadStatus::not_loaded) {
    inventory.storage_detail = runtime.inventory_repository.last_storage_detail();
  }
  const core::AcceptedInventory* const accepted = runtime.inventory_repository.current();
  inventory.generation = accepted == nullptr ? 0U : accepted->generation;
  inventory.accepted_count = accepted == nullptr ? 0U : accepted->devices.size();

  if (inventory.load == core::InventoryLoadStatus::valid) {
    inventory.status = core::SystemSubsystemStatus::healthy;
    if (runtime.inventory_reconciliation_attempted) {
      inventory.reconciliation_available = true;
      inventory.reconciliation = runtime.inventory_reconciliation.status;
      if (runtime.inventory_reconciliation.status == core::InventoryReconciliationStatus::ok) {
        inventory.accepted_count = runtime.inventory_reconciliation.accepted_count;
        inventory.found_count = runtime.inventory_reconciliation.found_count;
        inventory.matched_count = runtime.inventory_reconciliation.matched_count;
        inventory.missing_count = runtime.inventory_reconciliation.missing_count;
        inventory.replaced_count = runtime.inventory_reconciliation.replaced_count;
        inventory.additional_count = runtime.inventory_reconciliation.new_found_indices.size();
        if (inventory.missing_count != 0U || inventory.replaced_count != 0U ||
            inventory.additional_count != 0U) {
          inventory.status = core::SystemSubsystemStatus::degraded;
        }
      } else {
        inventory.status = core::SystemSubsystemStatus::failed;
      }
    }
  } else {
    inventory.status = core::SystemSubsystemStatus::failed;
  }

  runtime.system_health.station =
      station_ready ? core::SystemSubsystemStatus::healthy : core::SystemSubsystemStatus::failed;
  ++runtime.system_health.revision;
  web::publish_system_health(runtime.system_health);
  publish_inventory_diagnostics_current(runtime, monotonic_ms());
}

// Startup discovery and accepted-inventory reconciliation.
void wait_until_startup_deadline(StationRuntime& runtime,
                                 const core::MonotonicTimeMs deadline_ms) noexcept {
  while (monotonic_ms() < deadline_ms) {
    core::MonotonicTimeMs next_action_ms = deadline_ms;
    if (runtime.network_started) {
      next_action_ms = std::min(next_action_ms, runtime.network_next_service_ms);
    }
    next_action_ms = std::min(next_action_ms, runtime.rgb_output.next_action_ms());
#if CONFIG_ENENRA_OUTPUT_SSD1306
    next_action_ms = std::min(next_action_ms, runtime.ssd1306_output.next_action_ms());
#endif
    wait_until(next_action_ms);
    service_configuration_mutation(runtime);
    service_network(runtime, monotonic_ms());
    runtime.rgb_output.service(monotonic_ms());
#if CONFIG_ENENRA_OUTPUT_SSD1306
    runtime.ssd1306_output.service(monotonic_ms());
#endif
  }
}

[[nodiscard]] core::ISensorDriver* discover(StationRuntime& runtime,
                                            core::SensorProviderRegistry& registry,
                                            const core::ProbeEndpoint endpoint) noexcept {
  runtime.probe = registry.begin_probe(endpoint, monotonic_ms());
  while (runtime.probe.probe.state == core::ProbeState::pending) {
    wait_until_startup_deadline(runtime, runtime.probe.probe.next_action_ms);
    runtime.probe = registry.step_probe(runtime.bus, monotonic_ms());
  }
  if (runtime.probe.probe.state != core::ProbeState::matched) {
    return nullptr;
  }
  return registry.create(runtime.bus);
}

void log_optional_not_identified(const std::string_view family,
                                 const core::OperationStatus status) noexcept {
  const std::string_view status_name = core::to_string(status);
  ESP_LOGW(kStationLogTag,
           "event=sensor.optional_not_identified family=%.*s status=%.*s context=identity",
           static_cast<int>(family.size()), family.data(), static_cast<int>(status_name.size()),
           status_name.data());
}

void log_identified(const core::ISensorDriver& driver) noexcept;

[[nodiscard]] bool compiled_family_available(const std::string_view family) noexcept {
#if CONFIG_ENENRA_DRIVER_BMP58X
  if (family == "bmp58x") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
  if (family == "scd4x") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
  if (family == "scd30") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
  if (family == "sht4x") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
  if (family == "bme280_bmp280") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
  if (family == "sgp30") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
  if (family == "sgp4x") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
  if (family == "sfa4x") {
    return true;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
  if (family == "sps30") {
    return true;
  }
#endif
  return false;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool record_discovered(StationRuntime& runtime,
                                     core::ISensorDriver& driver) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  configure_driver_diagnostic_log_level(driver.identity().driver_type);
#endif
  const core::InventoryBuildStatus inventory_status = core::append_inventory_device(
      runtime.discovered_inventory, driver.identity(), driver.capabilities());
  if (inventory_status != core::InventoryBuildStatus::ok ||
      !runtime.discovered_drivers.push_back(&driver)) {
    ESP_LOGE(kStationLogTag, "event=inventory.discovery_capacity_failed family=%s status=%u",
             driver.identity().driver_type, static_cast<unsigned>(inventory_status));
    return false;
  }
  log_identified(driver);
  return true;
}

[[nodiscard]] bool discover_optional_family(
    StationRuntime& runtime, core::SensorProviderRegistry& registry, const std::string_view family,
    const std::span<const core::ProbeEndpoint> endpoints) noexcept {
  if (inventory_contains_family(runtime.discovered_inventory, family)) {
    return true;
  }
  auto last_status = core::OperationStatus::no_match;
  for (const core::ProbeEndpoint endpoint : endpoints) {
    if (std::ranges::any_of(runtime.discovered_inventory.devices.values(),
                            [endpoint](const core::InventoryDevice& device) {
                              return device.bus_id == endpoint.bus_id &&
                                     device.address == endpoint.address;
                            })) {
      continue;
    }
    core::ISensorDriver* const driver = discover(runtime, registry, endpoint);
    if (driver != nullptr) {
      if (!record_discovered(runtime, *driver)) {
        return false;
      }
      if (driver->identity().driver_type == family) {
        return true;
      }
    } else {
      last_status = runtime.probe.probe.status;
    }
  }
  log_optional_not_identified(family, last_status);
  return true;
}

[[nodiscard]] bool discover_compiled_profile(StationRuntime& runtime,
                                             core::SensorProviderRegistry& registry) noexcept {
  registry.clear_claims();
#if CONFIG_ENENRA_DRIVER_SCD4X
  if (!discover_optional_family(runtime, registry, "scd4x", profile::kScd4xProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
  if (!discover_optional_family(runtime, registry, "scd30", profile::kScd30ProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
  if (!discover_optional_family(runtime, registry, "sht4x", profile::kSht4xProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
  if (!discover_optional_family(runtime, registry, "bmp58x", profile::kBmp58xProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
  if (!discover_optional_family(runtime, registry, "bme280_bmp280",
                                profile::kBme280Bmp280ProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
  if (!discover_optional_family(runtime, registry, "sgp30", profile::kSgp30ProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
  if (!discover_optional_family(runtime, registry, "sgp4x", profile::kSgp4xProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
  if (!discover_optional_family(runtime, registry, "sfa4x", profile::kSfa4xProbeEndpoints)) {
    return false;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
  if (!discover_optional_family(runtime, registry, "sps30", profile::kSps30ProbeEndpoints)) {
    return false;
  }
#endif
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool discover_accepted_profile(StationRuntime& runtime,
                                             core::SensorProviderRegistry& registry,
                                             const core::AcceptedInventory& accepted) noexcept {
  registry.clear_claims();
  for (const core::InventoryDevice& expected : accepted.devices.values()) {
    if (!compiled_family_available(expected.driver_type.view())) {
      ESP_LOGE(kStationLogTag, "event=inventory.provider_unavailable family=%.*s address=0x%02X",
               static_cast<int>(expected.driver_type.view().size()),
               expected.driver_type.view().data(), expected.address);
      continue;
    }
    core::ISensorDriver* const driver =
        discover(runtime, registry, {expected.bus_id, expected.address});
    if (driver == nullptr) {
      log_optional_not_identified(expected.driver_type.view(), runtime.probe.probe.status);
      continue;
    }
    if (!record_discovered(runtime, *driver)) {
      return false;
    }
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool add_driver(StationRuntime& runtime, core::ISensorDriver& driver) noexcept {
  if (!configure_aggregator(runtime.aggregator, driver)) {
    return false;
  }
  const core::DriverInputGraphStatus status = runtime.input_graph.register_driver(driver);
  if (status != core::DriverInputGraphStatus::ok) {
    ESP_LOGE(kDriverInputLogTag,
             "event=driver_input.registration_failed driver=0x%012" PRIX64 " status=%u",
             driver.identity().instance_id, static_cast<unsigned>(status));
    return false;
  }
  return true;
}

void clear_discovery_result(StationRuntime& runtime) noexcept {
  runtime.probe = {};
  runtime.discovered_drivers.clear();
  runtime.discovered_inventory = {};
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void quiesce_station_for_system_control(StationRuntime& runtime,
                                        const core::MonotonicTimeMs now_ms) noexcept {
  for (std::size_t index = 0; index < runtime.driver_count; ++index) {
    DriverSlot& slot = runtime.drivers[index];
    const core::DriverOperationResult result = slot.driver->shutdown(now_ms);
    if (result.status != core::OperationStatus::ok) {
      const core::DriverIdentity& identity = slot.driver->identity();
      const std::string_view status = core::to_string(result.status);
      ESP_LOGW(identity.driver_type,
               "event=sensor.shutdown_incomplete model=%.*s instance=0x%012" PRIX64
               " status=%.*s context=shutdown",
               static_cast<int>(identity.model.size()), identity.model.data(), identity.instance_id,
               static_cast<int>(status.size()), status.data());
    }
    slot = {};
  }
  runtime.driver_count = 0U;
  runtime.has_input_next_action = false;
  runtime.station_model.invalidate();
  web::publish_status(nullptr);
  web::publish_driver_input_diagnostics(nullptr);
  web::publish_maintenance_diagnostics(nullptr);
  runtime.rgb_output.publish(nullptr, now_ms);
  runtime.display.publish(nullptr, now_ms, nullptr);
#if CONFIG_ENENRA_OUTPUT_SSD1306
  runtime.ssd1306_output.publish(nullptr, now_ms);
#endif
}

void log_system_control_snapshot(const core::SystemControl& control) noexcept {
  const core::SystemControlSnapshot snapshot = control.snapshot();
  const std::string_view state = core::to_string(snapshot.state);
  const std::string_view status = core::to_string(snapshot.last_status);
  ESP_LOGI(
      kStationLogTag,
      "event=system_control.state state=%.*s status=%.*s base_generation=%" PRIu64
      " proposed=%u matched=%u missing=%u replaced=%u additional=%u",
      static_cast<int>(state.size()), state.data(), static_cast<int>(status.size()), status.data(),
      snapshot.base_generation, static_cast<unsigned>(snapshot.proposed_device_count),
      static_cast<unsigned>(snapshot.matched_count), static_cast<unsigned>(snapshot.missing_count),
      static_cast<unsigned>(snapshot.replaced_count),
      static_cast<unsigned>(snapshot.additional_count));
}

void perform_controlled_rescan(StationRuntime& runtime,
                               const core::MonotonicTimeMs now_ms) noexcept {
  if (runtime.system_control.begin_rescan() != core::SystemControlStatus::ok) {
    log_system_control_snapshot(runtime.system_control);
    return;
  }
  publish_inventory_control_state(runtime, now_ms);
  quiesce_station_for_system_control(runtime, now_ms);
  clear_discovery_result(runtime);
  if (!discover_compiled_profile(runtime, runtime.rescan_sensor_providers)) {
    static_cast<void>(runtime.system_control.fail_rescan());
    publish_inventory_control_state(runtime, monotonic_ms());
    log_system_control_snapshot(runtime.system_control);
    return;
  }
  static_cast<void>(runtime.system_control.complete_rescan(runtime.discovered_inventory,
                                                           runtime.inventory_repository.current()));
  publish_inventory_diagnostics_current(runtime, monotonic_ms());
  log_system_control_snapshot(runtime.system_control);
}

void commit_controlled_rescan(StationRuntime& runtime) noexcept {
  const core::AcceptedInventory* const authoritative = runtime.inventory_repository.current();
  const core::AcceptedInventory* const proposal =
      runtime.system_control.proposal_for_commit(authoritative);
  core::InventoryCommitStatus commit = core::InventoryCommitStatus::no_authoritative_base;
  if (proposal != nullptr) {
    commit = runtime.inventory_repository.commit(*proposal);
  }
  static_cast<void>(runtime.system_control.complete_accept(commit));
  publish_inventory_diagnostics_current(runtime, monotonic_ms());
  log_system_control_snapshot(runtime.system_control);
}

void log_owner_authorization_platform_failure(const core::AuthenticationHealth& health) noexcept {
  ESP_LOGE(kStationLogTag,
           "event=authentication.initialization_failed storage_detail=0x%08" PRIX32
           " crypto_detail=0x%08" PRIX32,
           health.storage_detail, health.crypto_detail);
}

void log_owner_authorization_ready(const auth::OwnerCredentialOperationResult initialized,
                                   const auth::OwnerCredentialSnapshot& credential) noexcept {
  const std::string_view operation_name = auth::to_string(initialized.status);
  const std::string_view state_name = auth::to_string(credential.state);
  const std::string_view load_name = auth::to_string(credential.load);
  ESP_LOGI(kStationLogTag, "event=authentication.initialized status=%.*s state=%.*s load=%.*s",
           static_cast<int>(operation_name.size()), operation_name.data(),
           static_cast<int>(state_name.size()), state_name.data(),
           static_cast<int>(load_name.size()), load_name.data());
}

void log_owner_authorization_failure(const auth::OwnerCredentialOperationResult initialized,
                                     const auth::OwnerCredentialSnapshot& credential,
                                     const core::AuthenticationHealth& health) noexcept {
  const std::string_view operation_name = auth::to_string(initialized.status);
  const std::string_view state_name = auth::to_string(credential.state);
  const std::string_view load_name = auth::to_string(credential.load);
  ESP_LOGE(kStationLogTag,
           "event=authentication.initialization_failed status=%.*s state=%.*s load=%.*s "
           "storage_detail=0x%08" PRIX32 " crypto_detail=0x%08" PRIX32,
           static_cast<int>(operation_name.size()), operation_name.data(),
           static_cast<int>(state_name.size()), state_name.data(),
           static_cast<int>(load_name.size()), load_name.data(), health.storage_detail,
           health.crypto_detail);
}

void initialize_owner_authorization(StationRuntime& runtime) noexcept {
  core::AuthenticationHealth& health = runtime.system_health.authentication;
  const bool credential_storage_ready = runtime.owner_credential_storage.initialize();
  const bool crypto_ready = runtime.owner_password_crypto.initialize();
  if (!credential_storage_ready || !crypto_ready) {
    health.status = core::SystemSubsystemStatus::failed;
    health.authority = core::AuthenticationAuthorityState::failed_closed;
    health.storage_detail =
        credential_storage_ready ? 0U : runtime.owner_credential_storage.initialization_detail();
    health.crypto_detail =
        crypto_ready ? 0U : runtime.owner_password_crypto.initialization_detail();
    log_owner_authorization_platform_failure(health);
    return;
  }

  const auth::OwnerCredentialOperationResult initialized =
      runtime.owner_credential_service.initialize();
  const auth::OwnerCredentialSnapshot credential =
      runtime.owner_credential_service.snapshot(monotonic_ms());
  health = auth::owner_credential_health(credential);
  if (health.status == core::SystemSubsystemStatus::healthy) {
    log_owner_authorization_ready(initialized, credential);
  } else {
    log_owner_authorization_failure(initialized, credential, health);
  }
}

[[nodiscard]] bool service_system_control(StationRuntime& runtime,
                                          const core::MonotonicTimeMs now_ms) noexcept {
  if (runtime.maintenance_active &&
      runtime.system_control.action() != core::SystemControlAction::none) {
    return true;
  }
  switch (runtime.system_control.action()) {
    case core::SystemControlAction::none:
      return runtime.system_control.snapshot().state == core::SystemControlState::idle;
    case core::SystemControlAction::perform_rescan:
      perform_controlled_rescan(runtime, now_ms);
      return false;
    case core::SystemControlAction::commit_rescan_proposal:
      commit_controlled_rescan(runtime);
      return false;
    case core::SystemControlAction::restart:
      log_system_control_snapshot(runtime.system_control);
      vTaskDelay(pdMS_TO_TICKS(20));
      esp_restart();
      return false;
  }
  return false;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_identified(const core::ISensorDriver& driver) noexcept {
  const core::DriverIdentity& identity = driver.identity();
  if (identity.manufacturer_serial.format == core::ManufacturerSerialFormat::numeric) {
    ESP_LOGI(identity.driver_type,
             "event=sensor.identified model=%.*s address=0x%02X instance=0x%012" PRIX64
             " serial=0x%012" PRIX64
             " identity=manufacturer firmware=%u.%u firmware_available=%s capabilities=%u",
             static_cast<int>(identity.model.size()), identity.model.data(), identity.address,
             identity.instance_id, identity.manufacturer_serial.numeric_value,
             identity.firmware_version.major, identity.firmware_version.minor,
             identity.firmware_version.available ? "true" : "false",
             static_cast<unsigned>(driver.capabilities().size()));
    return;
  }
  if (identity.manufacturer_serial.format == core::ManufacturerSerialFormat::text) {
    const std::string_view serial = identity.manufacturer_serial.text_view();
    ESP_LOGI(identity.driver_type,
             "event=sensor.identified model=%.*s address=0x%02X instance=0x%012" PRIX64
             " serial=%.*s identity=manufacturer firmware=%u.%u firmware_available=%s "
             "capabilities=%u",
             static_cast<int>(identity.model.size()), identity.model.data(), identity.address,
             identity.instance_id, static_cast<int>(serial.size()), serial.data(),
             identity.firmware_version.major, identity.firmware_version.minor,
             identity.firmware_version.available ? "true" : "false",
             static_cast<unsigned>(driver.capabilities().size()));
    return;
  }
  ESP_LOGI(identity.driver_type,
           "event=sensor.identified model=%.*s address=0x%02X instance=0x%012" PRIX64
           " serial=none identity=fallback firmware=%u.%u firmware_available=%s capabilities=%u",
           static_cast<int>(identity.model.size()), identity.model.data(), identity.address,
           identity.instance_id, identity.firmware_version.major, identity.firmware_version.minor,
           identity.firmware_version.available ? "true" : "false",
           static_cast<unsigned>(driver.capabilities().size()));
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void initialize_local_peripherals(StationRuntime& runtime) noexcept {
  const bool system_bus_ready = runtime.system_bus.initialize();
  if (system_bus_ready) {
#if CONFIG_ENENRA_DRIVER_VEML7700
    static_cast<void>(
        runtime.system_bus.add_endpoint(profile::kVeml7700Endpoint, runtime.light_endpoint));
#endif
#if CONFIG_ENENRA_OUTPUT_SSD1306
    static_cast<void>(runtime.ssd1306_output.initialize(runtime.system_bus,
                                                        profile::kSsd1306Endpoint, monotonic_ms()));
#endif
  } else {
    ESP_LOGE(kStationLogTag, "event=i2c.bus_unavailable role=local_system controller=%u",
             profile::kSystemI2cBusHardware.controller);
  }
  static_cast<void>(
      runtime.display.initialize(system_bus_ready ? runtime.system_bus.native_handle() : nullptr));
#if CONFIG_ENENRA_DRIVER_VEML7700
  runtime.light.start(monotonic_ms());
#endif
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void service_ambient_light(StationRuntime& runtime, const core::MonotonicTimeMs now_ms) noexcept {
#if CONFIG_ENENRA_DRIVER_VEML7700
  if (now_ms < runtime.light.next_action_ms()) {
    return;
  }
  const auto errors = runtime.light.snapshot().error_count;
  runtime.light.service(runtime.light_endpoint, now_ms);
  const auto& snapshot = runtime.light.snapshot();
  web::publish_ambient_light(snapshot);
  if (snapshot.error_count != errors) {
    const auto status = core::to_string(snapshot.last_error.status);
    const auto context = core::to_string(snapshot.last_error.context);
    ESP_LOGW("veml7700",
             "event=light.operation_failed status=%.*s context=%.*s detail=0x%08" PRIX32,
             static_cast<int>(status.size()), status.data(), static_cast<int>(context.size()),
             context.data(), snapshot.last_error.detail);
  }
#else
  static_cast<void>(runtime);
  static_cast<void>(now_ms);
#endif
}

[[nodiscard]] core::MonotonicTimeMs next_deadline(const StationRuntime& runtime) noexcept {
  core::MonotonicTimeMs deadline = runtime.driver_count == 0U
                                       ? core::monotonic_deadline_after(monotonic_ms(), 1'000U)
                                       : std::numeric_limits<core::MonotonicTimeMs>::max();
  for (std::size_t index = 0; index < runtime.driver_count; ++index) {
    deadline = std::min(deadline, runtime.drivers[index].operation.next_action_ms);
  }
  if (runtime.has_input_next_action) {
    deadline = std::min(deadline, runtime.input_next_action_ms);
  }
#if CONFIG_ENENRA_DRIVER_VEML7700
  deadline = std::min(deadline, runtime.light.next_action_ms());
#endif
  deadline = std::min(deadline, runtime.rgb_output.next_action_ms());
#if CONFIG_ENENRA_OUTPUT_SSD1306
  deadline = std::min(deadline, runtime.ssd1306_output.next_action_ms());
#endif
  if (runtime.network_started) {
    deadline = std::min(deadline, runtime.network_next_service_ms);
  }
  // Weather is serviced by the network pass at its bounded polling cadence.
  return deadline;
}

void log_driver_state(core::SignificantEventRing& ring, DriverSlot& slot,
                      const core::MonotonicTimeMs now_ms, const CycleId cycle_id) noexcept {
  const core::DriverState state = slot.driver->state();
  if (state == slot.last_logged_state) {
    return;
  }
  const core::DriverDiagnosticSnapshot diagnostics = slot.driver->diagnostics();
  const core::DriverIdentity& identity = slot.driver->identity();
  const std::string_view error_status = core::to_string(diagnostics.last_error.status);
  const std::string_view error_context = core::to_string(diagnostics.last_error.context);
  const std::string_view error_io_operation = core::to_string(diagnostics.last_error.operation);
  record_significant_event(ring, {.timestamp_ms = now_ms,
                                  .subject_instance_id = identity.instance_id,
                                  .error = diagnostics.last_error,
                                  .kind = core::SignificantEventKind::sensor_state_changed,
                                  .previous_driver_state = slot.last_logged_state,
                                  .current_driver_state = state});
  ESP_LOGI(identity.driver_type,
           ENENRA_CYCLE_LOG_PREFIX "event=sensor.state_changed model=%.*s instance=0x%012" PRIX64
                                   " address=0x%02X transition_ms=%" PRIu64
                                   " previous=%.*s current=%.*s "
                                   "last_success_ms=%" PRIu64
                                   " last_error=%.*s error_context=%.*s"
                                   " error_io_operation=%.*s error_detail=0x%08" PRIX32
                                   " consecutive_errors=%" PRIu32 " recovery_cycle=%u",
           cycle_id.value, kPhaseLifecycle, static_cast<int>(identity.model.size()),
           identity.model.data(), identity.instance_id, identity.address, now_ms,
           static_cast<int>(core::to_string(slot.last_logged_state).size()),
           core::to_string(slot.last_logged_state).data(),
           static_cast<int>(core::to_string(state).size()), core::to_string(state).data(),
           diagnostics.last_success_ms, static_cast<int>(error_status.size()), error_status.data(),
           static_cast<int>(error_context.size()), error_context.data(),
           static_cast<int>(error_io_operation.size()), error_io_operation.data(),
           diagnostics.last_error.detail, diagnostics.consecutive_errors,
           static_cast<unsigned>(diagnostics.recovery_cycle));
  slot.last_logged_state = state;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_periodic_snapshot(const core::StationSnapshot& snapshot, const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if constexpr (kStationDebugEnabled) {
    ESP_LOGD(kStationLogTag,
             ENENRA_CYCLE_LOG_PREFIX "event=station.snapshot created_ms=%" PRIu64
                                     " devices=%u canonical_metrics=%u",
             cycle_id.value, kPhaseSnapshot, snapshot.created_at_ms,
             static_cast<unsigned>(snapshot.devices.size()),
             static_cast<unsigned>(snapshot.canonical_metrics.size()));
  }
  for (const core::StationDeviceSnapshot& device : snapshot.devices.values()) {
    const core::DriverIdentity& identity = device.identity;
    if (!diagnostic_tag_selected(kDiagnosticLogTags, identity.driver_type)) {
      continue;
    }
    const core::DriverDiagnosticSnapshot& health = device.health;
    const std::string_view state = core::to_string(health.state);
    const std::string_view error_status = core::to_string(health.last_error.status);
    const std::string_view error_context = core::to_string(health.last_error.context);
    const std::string_view error_io_operation = core::to_string(health.last_error.operation);
    const std::string_view device_status =
        core::to_string(health.device_status.last_read_error.status);
    const core::MonotonicTimeMs success_age =
        health.last_success_ms == 0U
            ? 0U
            : core::monotonic_elapsed(snapshot.created_at_ms, health.last_success_ms);
    ESP_LOGD(identity.driver_type,
             ENENRA_CYCLE_LOG_PREFIX
             "event=sensor.snapshot model=%.*s instance=0x%012" PRIX64
             " address=0x%02X state=%.*s last_success_ms=%" PRIu64 " success_age_ms=%" PRIu64
             " last_error=%.*s error_context=%.*s"
             " error_io_operation=%.*s error_detail=0x%08" PRIX32 " consecutive_errors=%" PRIu32
             " recovery_cycle=%u"
             " device_status_supported=%s device_status_available=%s"
             " device_status_last_error=%.*s device_status_raw=0x%08" PRIX32
             " device_fault_mask=0x%08" PRIX32,
             cycle_id.value, kPhaseSnapshot, static_cast<int>(identity.model.size()),
             identity.model.data(), identity.instance_id, identity.address,
             static_cast<int>(state.size()), state.data(), health.last_success_ms, success_age,
             static_cast<int>(error_status.size()), error_status.data(),
             static_cast<int>(error_context.size()), error_context.data(),
             static_cast<int>(error_io_operation.size()), error_io_operation.data(),
             health.last_error.detail, health.consecutive_errors,
             static_cast<unsigned>(health.recovery_cycle),
             health.device_status.supported ? "true" : "false",
             health.device_status.available ? "true" : "false",
             static_cast<int>(device_status.size()), device_status.data(),
             health.device_status.raw_status, health.device_status.fault_mask);
  }
  for (const core::Metric& metric : snapshot.canonical_metrics.values()) {
    log_canonical_metric(metric, snapshot.created_at_ms, cycle_id);
  }
  log_attention_snapshot(snapshot.attention, cycle_id);
#else
  static_cast<void>(snapshot);
  static_cast<void>(cycle_id);
#endif
}

// One non-blocking acquisition, aggregation, evaluation, input, and publication pass.
// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool service_due_drivers(StationRuntime& runtime, core::MonotonicTimeMs& completed_ms,
                                       const CycleId cycle_id) noexcept {
  bool accepted_measurement = false;
  for (std::size_t index = 0; index < runtime.driver_count; ++index) {
    DriverSlot& slot = runtime.drivers[index];
    // Previous drivers can consume a complete I2C timeout. Device deadlines must use dispatch time,
    // not the beginning of the station pass (especially bounded SGP41 conditioning).
    const core::MonotonicTimeMs now_ms = monotonic_ms();
    if (now_ms < slot.operation.next_action_ms) {
      continue;
    }
    const core::MaintenanceDiagnostic maintenance_before = slot.driver->diagnostics().maintenance;
    slot.operation = slot.driver->service(now_ms);
    const core::MaintenanceDiagnostic maintenance_after = slot.driver->diagnostics().maintenance;
    if (!same_maintenance_diagnostic(maintenance_before, maintenance_after)) {
      runtime.maintenance_diagnostics_dirty = true;
    }
    runtime.aggregator.set_driver_state(slot.driver->identity().instance_id, slot.driver->state());
    log_driver_state(runtime.significant_events, slot, now_ms, cycle_id);
    for (const core::DiagnosticEvent& current_event : slot.operation.events.values()) {
      log_event(runtime.significant_events, slot.driver->identity(), current_event,
                slot.driver->diagnostics(), cycle_id);
    }
    for (const core::Metric& metric : slot.operation.metrics) {
      const core::AggregatorStatus status = runtime.aggregator.ingest(metric);
      if (status != core::AggregatorStatus::ok) {
        ESP_LOGE(kAggregatorLogTag,
                 ENENRA_CYCLE_LOG_PREFIX
                 "event=aggregator.metric_rejected capability=%.*s source=0x%012" PRIX64
                 " producer=%.*s status=%u",
                 cycle_id.value, kPhaseCanonical,
                 static_cast<int>(core::to_string(metric.capability).size()),
                 core::to_string(metric.capability).data(), metric.provenance.source_instance_id,
                 static_cast<int>(metric.provenance.producer_id.size()),
                 metric.provenance.producer_id.data(), static_cast<unsigned>(status));
      } else {
        log_device_metric(slot.driver->identity(), metric, now_ms, cycle_id);
        accepted_measurement = true;
      }
    }
  }
  // Fresh observations must not appear to come from the future during the same pass.
  completed_ms = monotonic_ms();
  return accepted_measurement;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void update_canonical(StationRuntime& runtime, const core::MonotonicTimeMs now_ms,
                      const CycleId cycle_id) noexcept {
  runtime.co2 = runtime.aggregator.canonical(core::CapabilityId::carbon_dioxide, now_ms);
  runtime.tvoc =
      runtime.aggregator.canonical(core::CapabilityId::total_volatile_organic_compounds, now_ms);
  runtime.voc_index = runtime.aggregator.canonical(core::CapabilityId::voc_index, now_ms);
  runtime.nox_index = runtime.aggregator.canonical(core::CapabilityId::nox_index, now_ms);
  runtime.equivalent_co2 =
      runtime.aggregator.canonical(core::CapabilityId::equivalent_carbon_dioxide, now_ms);
  runtime.temperature = runtime.aggregator.canonical(core::CapabilityId::temperature, now_ms);
  runtime.humidity = runtime.aggregator.canonical(core::CapabilityId::relative_humidity, now_ms);
  runtime.pressure = runtime.aggregator.canonical(core::CapabilityId::atmospheric_pressure, now_ms);
  runtime.formaldehyde = runtime.aggregator.canonical(core::CapabilityId::formaldehyde, now_ms);
  for (std::size_t index = 0; index < profile::kParticulateCapabilities.size(); ++index) {
    runtime.particulate[index] =
        runtime.aggregator.canonical(profile::kParticulateCapabilities[index], now_ms);
  }
  log_source_change(runtime.significant_events, runtime.co2, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.tvoc, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.voc_index, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.nox_index, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.equivalent_co2, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.temperature, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.humidity, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.pressure, now_ms, cycle_id);
  log_source_change(runtime.significant_events, runtime.formaldehyde, now_ms, cycle_id);
  for (const core::CanonicalResult& particulate : runtime.particulate) {
    log_source_change(runtime.significant_events, particulate, now_ms, cycle_id);
  }
}

[[nodiscard]] core::PipelineStatus evaluate_current_metrics(
    StationRuntime& runtime, const core::MonotonicTimeMs now_ms) noexcept {
  std::get<0>(runtime.evaluator_inputs) = runtime.co2.metric;
  std::get<1>(runtime.evaluator_inputs) = runtime.tvoc.metric;
  std::get<2>(runtime.evaluator_inputs) = runtime.temperature.metric;
  std::get<3>(runtime.evaluator_inputs) = runtime.humidity.metric;
  std::get<4>(runtime.evaluator_inputs) = runtime.particulate[1].metric;
  std::get<5>(runtime.evaluator_inputs) = runtime.particulate[3].metric;
  std::get<6>(runtime.evaluator_inputs) = runtime.voc_index.metric;
  std::get<7>(runtime.evaluator_inputs) = runtime.nox_index.metric;
  std::get<8>(runtime.evaluator_inputs) = runtime.formaldehyde.metric;
  return runtime.evaluator_pipeline.evaluate(runtime.evaluator_inputs, now_ms);
}

[[nodiscard]] core::StationModelStatus add_station_canonical(StationRuntime& runtime,
                                                             const core::CanonicalResult& result,
                                                             std::size_t& added_count) noexcept {
  if (!capability_available(runtime.expected_capabilities, result.metric.capability)) {
    return core::StationModelStatus::ok;
  }
  const core::StationModelStatus status = runtime.station_model.add_canonical(result.metric);
  if (status == core::StationModelStatus::ok) {
    ++added_count;
  }
  return status;
}

[[nodiscard]] std::size_t count_expected_capabilities(core::CapabilityMask capabilities) noexcept {
  std::size_t count = 0;
  while (capabilities != 0U) {
    count += capabilities & 1U;
    capabilities >>= 1U;
  }
  return count;
}

[[nodiscard]] core::StationModelStatus rebuild_station_model(
    StationRuntime& runtime, const core::MonotonicTimeMs now_ms,
    const std::uint64_t generation) noexcept {
  const core::AcceptedInventory* const accepted = runtime.inventory_repository.current();
  if (accepted == nullptr) {
    return core::StationModelStatus::invalid_state;
  }
  core::StationModelStatus status =
      runtime.station_model.begin({.generation = generation,
                                   .created_at_ms = now_ms,
                                   .expected_capabilities = runtime.expected_capabilities},
                                  runtime.attention_evaluator.last_snapshot());
  if (status != core::StationModelStatus::ok) {
    return status;
  }
  for (std::size_t index = 0; index < accepted->devices.size(); ++index) {
    core::DriverIdentity identity = accepted->devices[index].identity_view();
    core::DriverDiagnosticSnapshot health{};
    const core::InventoryDeviceMatch match =
        runtime.inventory_reconciliation.accepted_states[index];
    if (match == core::InventoryDeviceMatch::matched) {
      const std::size_t found_index = runtime.inventory_reconciliation.found_indices[index];
      if (found_index >= runtime.discovered_drivers.size()) {
        runtime.station_model.invalidate();
        return core::StationModelStatus::invalid_device;
      }
      const core::ISensorDriver& driver = *runtime.discovered_drivers[found_index];
      identity = driver.identity();
      health = driver.diagnostics();
    } else {
      health = core::unavailable_inventory_device_health(
          match, compiled_family_available(accepted->devices[index].driver_type.view()));
    }
    status = runtime.station_model.add_device(identity, health);
    if (status != core::StationModelStatus::ok) {
      return status;
    }
  }

  std::size_t added_metric_count = 0;
  const auto add_metric = [&runtime,
                           &added_metric_count](const core::CanonicalResult& result) noexcept {
    return add_station_canonical(runtime, result, added_metric_count);
  };
  status = add_metric(runtime.co2);
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.tvoc);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.voc_index);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.nox_index);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.equivalent_co2);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.temperature);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.humidity);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.pressure);
  }
  if (status == core::StationModelStatus::ok) {
    status = add_metric(runtime.formaldehyde);
  }
  for (const core::CanonicalResult& particulate : runtime.particulate) {
    if (status != core::StationModelStatus::ok) {
      break;
    }
    status = add_metric(particulate);
  }
  if (status != core::StationModelStatus::ok) {
    return status;
  }

  if (added_metric_count != count_expected_capabilities(runtime.expected_capabilities)) {
    runtime.station_model.invalidate();
    return core::StationModelStatus::incomplete_snapshot;
  }
  return runtime.station_model.finish(accepted->devices.size(), added_metric_count);
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_applied_driver_inputs(const StationRuntime& runtime, const core::MonotonicTimeMs now_ms,
                               const CycleId cycle_id) noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  if constexpr (!kDriverInputDebugEnabled) {
    static_cast<void>(runtime);
    static_cast<void>(now_ms);
    static_cast<void>(cycle_id);
    return;
  }
  for (std::size_t driver_index = 0; driver_index < runtime.driver_count; ++driver_index) {
    const core::ISensorDriver& driver = *runtime.drivers[driver_index].driver;
    for (const core::DriverInputDiagnostic& diagnostic : driver.input_diagnostics()) {
      if (!diagnostic.has_last_applied || diagnostic.last_applied_ms != now_ms) {
        continue;
      }
      const core::Metric* const metric =
          find_metric(runtime.driver_inputs.values(), diagnostic.capability);
      if (metric == nullptr || !metric->has_value) {
        continue;
      }
      const core::CapabilityDescriptor& descriptor =
          core::capability_descriptor(metric->capability);
      const std::string_view unit = core::to_string(descriptor.unit);
      ESP_LOGD(kDriverInputLogTag,
               ENENRA_CYCLE_LOG_PREFIX
               "event=driver_input.applied capability=%.*s value=%.3f unit=%.*s "
               "target=0x%012" PRIX64 " producer=%.*s source_1=0x%012" PRIX64
               " source_2=0x%012" PRIX64,
               cycle_id.value, kPhaseInput, static_cast<int>(descriptor.stable_id.size()),
               descriptor.stable_id.data(), numeric_metric_value(*metric),
               static_cast<int>(unit.size()), unit.data(), driver.identity().instance_id,
               static_cast<int>(metric->provenance.producer_id.size()),
               metric->provenance.producer_id.data(), metric->provenance.source_instance_id,
               metric->provenance.additional_source_instance_ids[0]);
    }
  }
#else
  static_cast<void>(runtime);
  static_cast<void>(now_ms);
  static_cast<void>(cycle_id);
#endif
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
#if CONFIG_ENENRA_DRIVER_SGP30
void log_missing_absolute_humidity(const CycleId cycle_id) noexcept {
  ESP_LOGE(kDriverInputLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=driver_input.derived_metric_missing capability=absolute_humidity",
           cycle_id.value, kPhaseInput);
}
#endif

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void log_driver_input_dispatch_failures(const core::DriverInputDispatchResult& result,
                                        const CycleId cycle_id) noexcept {
  if (result.failed_count == 0U && result.rejected_count == 0U) {
    return;
  }
  ESP_LOGW(
      kDriverInputLogTag,
      ENENRA_CYCLE_LOG_PREFIX "event=driver_input.not_applied failed=%u rejected=%u pending=%u",
      cycle_id.value, kPhaseInput, static_cast<unsigned>(result.failed_count),
      static_cast<unsigned>(result.rejected_count), static_cast<unsigned>(result.pending_count));
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void dispatch_driver_inputs(StationRuntime& runtime, const core::MonotonicTimeMs now_ms,
                            const CycleId cycle_id) noexcept {
  runtime.driver_inputs.clear();
#if CONFIG_ENENRA_DRIVER_SGP4X
  if (!runtime.driver_inputs.push_back(runtime.temperature.metric) ||
      !runtime.driver_inputs.push_back(runtime.humidity.metric)) {
    ESP_LOGE(kDriverInputLogTag,
             ENENRA_CYCLE_LOG_PREFIX "event=driver_input.profile_capacity_exceeded", cycle_id.value,
             kPhaseInput);
    return;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X || CONFIG_ENENRA_DRIVER_SCD30
  if (!runtime.driver_inputs.push_back(runtime.pressure.metric)) {
    ESP_LOGE(kDriverInputLogTag,
             ENENRA_CYCLE_LOG_PREFIX "event=driver_input.profile_capacity_exceeded", cycle_id.value,
             kPhaseInput);
    return;
  }
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
  const core::Metric* const absolute_humidity = find_metric(
      runtime.evaluator_pipeline.derived_outputs(), core::CapabilityId::absolute_humidity);
  if (absolute_humidity == nullptr) {
    log_missing_absolute_humidity(cycle_id);
  } else if (!runtime.driver_inputs.push_back(*absolute_humidity)) {
    ESP_LOGE(kDriverInputLogTag,
             ENENRA_CYCLE_LOG_PREFIX "event=driver_input.profile_capacity_exceeded", cycle_id.value,
             kPhaseInput);
    return;
  }
#endif
  const core::DriverInputDispatchResult input =
      runtime.input_graph.dispatch(runtime.driver_inputs.values(), now_ms);
  runtime.has_input_next_action = input.has_next_action;
  runtime.input_next_action_ms = input.next_action_ms;
  log_applied_driver_inputs(runtime, now_ms, cycle_id);
  log_driver_input_dispatch_failures(input, cycle_id);

  const core::DriverInputDiagnosticsStatus diagnostics_status =
      runtime.input_graph.diagnostics_snapshot(now_ms, runtime.driver_input_diagnostics);
  if (diagnostics_status != core::DriverInputDiagnosticsStatus::ok) {
    web::publish_driver_input_diagnostics(nullptr);
    ESP_LOGE(kDriverInputLogTag,
             ENENRA_CYCLE_LOG_PREFIX "event=driver_input.diagnostics_failed status=%u",
             cycle_id.value, kPhaseInput, static_cast<unsigned>(diagnostics_status));
    return;
  }
  web::publish_driver_input_diagnostics(&runtime.driver_input_diagnostics);
}

// Keep one-time discovery/configuration outside the recurring scheduler frame.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[gnu::noinline]] [[nodiscard]] bool initialize_station(StationRuntime& runtime) noexcept {
  const core::InventoryLoadStatus inventory_load = runtime.inventory_repository.load();
  const std::string_view inventory_load_name = core::to_string(inventory_load);
  ESP_LOGI(kStationLogTag,
           "event=inventory.loaded status=%.*s generation=%" PRIu64
           " devices=%u bytes=%u detail=0x%08" PRIX32,
           static_cast<int>(inventory_load_name.size()), inventory_load_name.data(),
           runtime.inventory_repository.current() == nullptr
               ? 0U
               : runtime.inventory_repository.current()->generation,
           runtime.inventory_repository.current() == nullptr
               ? 0U
               : static_cast<unsigned>(runtime.inventory_repository.current()->devices.size()),
           static_cast<unsigned>(runtime.inventory_repository.encoded_size()),
           runtime.inventory_repository.last_storage_detail());
  if (inventory_load != core::InventoryLoadStatus::absent &&
      inventory_load != core::InventoryLoadStatus::valid) {
    return false;
  }

  const bool initial_enrollment = inventory_load == core::InventoryLoadStatus::absent;
  const core::AcceptedInventory* accepted = runtime.inventory_repository.current();
  if (!runtime.bus.initialize() ||
      !configure_sensor_providers(runtime.sensor_providers, accepted, initial_enrollment) ||
      !configure_sensor_providers(runtime.rescan_sensor_providers, nullptr, true)) {
    return false;
  }
  if (initial_enrollment) {
    if (!discover_compiled_profile(runtime, runtime.sensor_providers)) {
      return false;
    }
    const core::InventoryCommitStatus commit =
        runtime.inventory_repository.commit(runtime.discovered_inventory);
    const std::string_view commit_name = core::to_string(commit);
    ESP_LOGI(kStationLogTag,
             "event=inventory.initial_enrollment status=%.*s devices=%u detail=0x%08" PRIX32,
             static_cast<int>(commit_name.size()), commit_name.data(),
             static_cast<unsigned>(runtime.discovered_inventory.devices.size()),
             runtime.inventory_repository.last_storage_detail());
    if (commit != core::InventoryCommitStatus::committed) {
      return false;
    }
    const auto enrolled_count =
        static_cast<std::uint16_t>(runtime.discovered_inventory.devices.size());
    record_significant_event(runtime.significant_events,
                             {.timestamp_ms = monotonic_ms(),
                              .accepted_count = enrolled_count,
                              .found_count = enrolled_count,
                              .kind = core::SignificantEventKind::inventory_enrolled});
    accepted = runtime.inventory_repository.current();
  } else if (accepted == nullptr ||
             !discover_accepted_profile(runtime, runtime.sensor_providers, *accepted)) {
    return false;
  }
  if (accepted == nullptr) {
    return false;
  }

  runtime.inventory_reconciliation_attempted = true;
  runtime.inventory_reconciliation =
      core::reconcile_inventory(*accepted, runtime.discovered_inventory.devices.values());
  if (runtime.inventory_reconciliation.status != core::InventoryReconciliationStatus::ok) {
    ESP_LOGE(kStationLogTag, "event=inventory.reconciliation_failed status=%u",
             static_cast<unsigned>(runtime.inventory_reconciliation.status));
    return false;
  }
  ESP_LOGI(kStationLogTag,
           "event=inventory.reconciled generation=%" PRIu64
           " accepted=%u found=%u matched=%u missing=%u replaced=%u additional=%u",
           accepted->generation, static_cast<unsigned>(accepted->devices.size()),
           static_cast<unsigned>(runtime.discovered_inventory.devices.size()),
           static_cast<unsigned>(runtime.inventory_reconciliation.matched_count),
           static_cast<unsigned>(runtime.inventory_reconciliation.missing_count),
           static_cast<unsigned>(runtime.inventory_reconciliation.replaced_count),
           static_cast<unsigned>(runtime.inventory_reconciliation.new_found_indices.size()));
  record_significant_event(
      runtime.significant_events,
      {.timestamp_ms = monotonic_ms(),
       .accepted_count =
           static_cast<std::uint16_t>(runtime.inventory_reconciliation.accepted_count),
       .found_count = static_cast<std::uint16_t>(runtime.inventory_reconciliation.found_count),
       .missing_count = static_cast<std::uint16_t>(runtime.inventory_reconciliation.missing_count),
       .replaced_count =
           static_cast<std::uint16_t>(runtime.inventory_reconciliation.replaced_count),
       .kind = core::SignificantEventKind::inventory_reconciled});
  runtime.expected_capabilities = accepted->expected_capabilities();
  for (std::size_t index = 0; index < accepted->devices.size(); ++index) {
    const core::InventoryDeviceMatch match =
        runtime.inventory_reconciliation.accepted_states[index];
    if (match != core::InventoryDeviceMatch::matched) {
      const core::InventoryDevice& expected = accepted->devices[index];
      const core::DriverDiagnosticSnapshot health = core::unavailable_inventory_device_health(
          match, compiled_family_available(expected.driver_type.view()));
      const std::string_view reason = core::to_string(health.last_error.status);
      ESP_LOGE(kStationLogTag,
               "event=inventory.device_unavailable family=%.*s model=%.*s address=0x%02X "
               "reason=%.*s",
               static_cast<int>(expected.driver_type.view().size()),
               expected.driver_type.view().data(), static_cast<int>(expected.model.view().size()),
               expected.model.view().data(), expected.address, static_cast<int>(reason.size()),
               reason.data());
      std::uint64_t replacement_instance_id{};
      const std::size_t replacement_index = runtime.inventory_reconciliation.found_indices[index];
      if (match == core::InventoryDeviceMatch::replaced &&
          replacement_index < runtime.discovered_inventory.devices.size()) {
        replacement_instance_id =
            runtime.discovered_inventory.devices[replacement_index].instance_id;
      }
      record_significant_event(runtime.significant_events,
                               {.timestamp_ms = monotonic_ms(),
                                .subject_instance_id = expected.instance_id,
                                .related_instance_id = replacement_instance_id,
                                .error = health.last_error,
                                .kind = core::SignificantEventKind::inventory_device_unavailable});
      continue;
    }
    const std::size_t found_index = runtime.inventory_reconciliation.found_indices[index];
    if (found_index >= runtime.discovered_drivers.size() ||
        !add_driver(runtime, *runtime.discovered_drivers[found_index])) {
      return false;
    }
  }

#if CONFIG_ENENRA_DRIVER_SGP30
  if (inventory_contains_family(*accepted, "sgp30")) {
    const core::DriverInputGraphStatus humidity_producer =
        runtime.input_graph.register_external_producer(core::CapabilityId::absolute_humidity);
    if (humidity_producer != core::DriverInputGraphStatus::ok) {
      ESP_LOGE(kDriverInputLogTag,
               "event=driver_input.producer_registration_failed capability=absolute_humidity "
               "status=%u",
               static_cast<unsigned>(humidity_producer));
      return false;
    }
  }
#endif

  runtime.attention_evaluator.configure_domains({
      .co2_enabled =
          capability_available(runtime.expected_capabilities, core::CapabilityId::carbon_dioxide),
      .voc_enabled =
          capability_available(runtime.expected_capabilities,
                               core::CapabilityId::total_volatile_organic_compounds) ||
          capability_available(runtime.expected_capabilities, core::CapabilityId::voc_index),
      .comfort_enabled =
          capability_available(runtime.expected_capabilities, core::CapabilityId::temperature) ||
          capability_available(runtime.expected_capabilities,
                               core::CapabilityId::relative_humidity),
      .particulate_enabled = capability_available(runtime.expected_capabilities,
                                                  core::CapabilityId::pm_mass_concentration_2_5) ||
                             capability_available(runtime.expected_capabilities,
                                                  core::CapabilityId::pm_mass_concentration_10),
      .nox_enabled =
          capability_available(runtime.expected_capabilities, core::CapabilityId::nox_index),
      .formaldehyde_enabled =
          capability_available(runtime.expected_capabilities, core::CapabilityId::formaldehyde),
      .voc_index_enabled =
          capability_available(runtime.expected_capabilities, core::CapabilityId::voc_index),
      .tvoc_enabled = capability_available(runtime.expected_capabilities,
                                           core::CapabilityId::total_volatile_organic_compounds),
  });

  const core::DriverInputGraphResult input_graph = runtime.input_graph.build();
  if (input_graph.status != core::DriverInputGraphStatus::ok) {
    ESP_LOGE(kDriverInputLogTag,
             "event=driver_input.graph_build_failed status=%u driver=0x%012" PRIX64,
             static_cast<unsigned>(input_graph.status), input_graph.driver_instance_id);
    return false;
  }
  core::IEvaluator* runtime_input_evaluator = nullptr;
#if CONFIG_ENENRA_DRIVER_SGP30
  runtime_input_evaluator = &runtime.absolute_humidity_evaluator;
#endif
  if (!configure_evaluator_pipeline(runtime.evaluator_pipeline, runtime.attention_evaluator,
                                    runtime_input_evaluator)) {
    return false;
  }

  const auto ordered_drivers = runtime.input_graph.ordered_drivers();
  runtime.driver_count = ordered_drivers.size();
  if (runtime.driver_count == 0U) {
    ESP_LOGW(kStationLogTag, "event=sensor.no_accepted_device_available");
  }
  const core::MonotonicTimeMs start_ms = monotonic_ms();
  for (std::size_t index = 0; index < runtime.driver_count; ++index) {
    DriverSlot& slot = runtime.drivers[index];
    slot.driver = ordered_drivers[index];
    slot.last_logged_state = slot.driver->state();
    slot.operation = slot.driver->start(start_ms);
    runtime.aggregator.set_driver_state(slot.driver->identity().instance_id, slot.driver->state());
    log_driver_state(runtime.significant_events, slot, start_ms, CycleId{});
    if (slot.operation.status != core::OperationStatus::ok &&
        slot.operation.status != core::OperationStatus::pending) {
      const core::DriverIdentity& identity = slot.driver->identity();
      const std::string_view status = core::to_string(slot.operation.status);
      ESP_LOGW(identity.driver_type,
               "event=sensor.start_degraded model=%.*s instance=0x%012" PRIX64
               " status=%.*s context=initialization",
               static_cast<int>(identity.model.size()), identity.model.data(), identity.instance_id,
               static_cast<int>(status.size()), status.data());
    }
  }
  return true;
}

[[gnu::noinline]] [[nodiscard]] bool start_web_status(StationRuntime& runtime,
                                                      const core::MonotonicTimeMs now_ms) noexcept {
  runtime.web_time_snapshot = runtime.wall_clock.snapshot(now_ms);
  runtime.weather_snapshot = runtime.weather_service.snapshot(now_ms);
  return web::start_status_server(runtime.trend_history, runtime.significant_events,
                                  runtime.owner_credential_service, runtime.configuration_registry,
                                  runtime.configuration_service.current(), runtime.system_health,
                                  runtime.web_time_snapshot, runtime.weather_snapshot,
                                  runtime.mqtt_telemetry.diagnostics(),
                                  runtime.network_runtime.diagnostics(), runtime.network_names);
}

}  // namespace

// Public target composition entry point.
// ESP-IDF logging and lifecycle cleanup make this target-only orchestration
// intentionally more branch-heavy than the host-tested domain components.
// NOLINTNEXTLINE(readability-function-cognitive-complexity,readability-function-size)
void run_sensor_station() noexcept {
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  configure_diagnostic_log_levels();
#endif
  const BulkStorageStatus bulk_status = bulk_storage_status();
  if (bulk_status != BulkStorageStatus::ready) {
    const std::string_view status = to_string(bulk_status);
    ESP_LOGE(
        kStationLogTag, "event=bulk_storage.initialization_failed status=%.*s required_bytes=%u",
        static_cast<int>(status.size()), status.data(),
        static_cast<unsigned>(sizeof(trend_history_storage) + sizeof(weather_storage) +
                              sizeof(weather_transport_storage) + sizeof(mqtt_payload_storage) +
                              sizeof(mqtt_transport_payload_storage)));
    return;
  }
  static StationRuntime runtime;
  if (!runtime.weather_provider.initialize()) {
    ESP_LOGE(kStationLogTag,
             "event=weather.worker_initialization_failed status=resource_unavailable");
  }

  const bool project_storage_ready = runtime.project_storage.initialize();
  const ProjectNvsSnapshot& project_storage = runtime.project_storage.snapshot();
  runtime.system_health.revision = 1U;
  runtime.system_health.project_storage.status = project_storage_ready
                                                     ? core::SystemSubsystemStatus::healthy
                                                     : core::SystemSubsystemStatus::failed;
  runtime.system_health.project_storage.detail = project_storage.detail;
  const std::string_view protection = to_string(project_storage.protection);
  const std::string_view storage_status = to_string(project_storage.status);
  if (project_storage_ready) {
    ESP_LOGI(kStationLogTag,
             "event=storage.project_partition protection=%.*s status=%.*s hmac_key_id=%d",
             static_cast<int>(protection.size()), protection.data(),
             static_cast<int>(storage_status.size()), storage_status.data(),
             static_cast<int>(project_storage.hmac_key_id));
  } else {
    ESP_LOGE(
        kStationLogTag,
        "event=storage.project_partition_failed protection=%.*s status=%.*s detail=0x%08" PRIX32
        " hmac_key_id=%d",
        static_cast<int>(protection.size()), protection.data(),
        static_cast<int>(storage_status.size()), storage_status.data(), project_storage.detail,
        static_cast<int>(project_storage.hmac_key_id));
  }
  initialize_owner_authorization(runtime);
  const bool application_storage_ready =
      project_storage_ready && runtime.inventory_storage.initialize();
  runtime.system_health.inventory.status = application_storage_ready
                                               ? core::SystemSubsystemStatus::starting
                                               : core::SystemSubsystemStatus::failed;
  runtime.system_health.inventory.storage_detail =
      application_storage_ready ? 0U : runtime.inventory_storage.initialization_detail();
  if (project_storage_ready && !application_storage_ready) {
    ESP_LOGE(kStationLogTag, "event=inventory.storage_initialization_failed detail=0x%08" PRIX32,
             runtime.inventory_storage.initialization_detail());
  }
  const auto product_brightness =
      static_cast<presentation::IndicatorBrightnessLevel>(CONFIG_ENENRA_RGB_BRIGHTNESS_LEVEL);
  runtime.rgb_output.set_brightness_level(product_brightness, monotonic_ms());
  bool configuration_healthy = false;
  if (application_storage_ready && runtime.configuration_storage.initialize()) {
    core::ConfigurationRegistryStatus registration = core::ConfigurationRegistryStatus::ok;
    registration = presentation::register_rgb_configuration(runtime.configuration_registry,
                                                            product_brightness);
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = core::register_attention_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = time::register_time_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = location::register_location_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = weather::register_weather_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = mqtt::register_mqtt_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      registration = network::register_network_configuration(runtime.configuration_registry);
    }
    if (registration == core::ConfigurationRegistryStatus::ok) {
      const core::ConfigurationInitializeStatus configuration =
          runtime.configuration_service.initialize();
      apply_committed_weather(runtime, runtime.configuration_service.current());
      configuration_healthy =
          configuration == core::ConfigurationInitializeStatus::ready_stored ||
          configuration == core::ConfigurationInitializeStatus::ready_defaults_persisted;
      const std::string_view configuration_name = core::to_string(configuration);
      const std::string_view load_name =
          core::to_string(runtime.configuration_repository.load_status());
      ESP_LOGI(kStationLogTag,
               "event=configuration.initialized status=%.*s load=%.*s generation=%" PRIu64
               " settings=%u detail=0x%08" PRIX32,
               static_cast<int>(configuration_name.size()), configuration_name.data(),
               static_cast<int>(load_name.size()), load_name.data(),
               runtime.configuration_service.current() == nullptr
                   ? 0U
                   : runtime.configuration_service.current()->generation,
               static_cast<unsigned>(runtime.configuration_registry.descriptors().size()),
               runtime.configuration_repository.last_storage_detail());
      if (configuration_healthy) {
        runtime.system_health.configuration.status = core::SystemSubsystemStatus::healthy;
      } else if (configuration == core::ConfigurationInitializeStatus::ready_safe_defaults) {
        runtime.system_health.configuration.status = core::SystemSubsystemStatus::degraded;
      } else {
        runtime.system_health.configuration.status = core::SystemSubsystemStatus::failed;
      }
      runtime.system_health.configuration.initialization = configuration;
      runtime.system_health.configuration.initialization_available = true;
      runtime.system_health.configuration.load = runtime.configuration_repository.load_status();
      runtime.system_health.configuration.generation =
          runtime.configuration_service.current() == nullptr
              ? 0U
              : runtime.configuration_service.current()->generation;
      runtime.system_health.configuration.storage_detail =
          runtime.configuration_repository.last_storage_detail();
    } else {
      ESP_LOGE(kStationLogTag, "event=configuration.registration_failed status=%u",
               static_cast<unsigned>(registration));
    }
  } else if (application_storage_ready) {
    ESP_LOGE(kStationLogTag,
             "event=configuration.storage_initialization_failed detail=0x%08" PRIX32,
             runtime.configuration_storage.initialization_detail());
  }
  if (!runtime.system_health.configuration.initialization_available) {
    runtime.system_health.configuration.status = core::SystemSubsystemStatus::failed;
    runtime.system_health.configuration.storage_detail =
        runtime.configuration_storage.initialization_detail();
  }
  static_cast<void>(runtime.rgb_output.initialize(monotonic_ms()));
  if (!configuration_healthy) {
    runtime.rgb_output.set_system_faults({.storage = true}, monotonic_ms());
  }
  initialize_local_peripherals(runtime);
  const bool network_ready = initialize_network(runtime);
  if (!network_ready || !start_web_status(runtime, monotonic_ms())) {
    ESP_LOGE(kStationLogTag, "event=web_status.start_failed");
  }

  ESP_LOGI(kStationLogTag,
           "event=i2c.bus_profile role=sensors controller=%d SDA=GPIO%d SCL=GPIO%d clock=%dHz "
           "internal_pullups=%s",
           profile::kSensorI2cBusHardware.controller, profile::kSensorI2cBusHardware.sda_gpio,
           profile::kSensorI2cBusHardware.scl_gpio, CONFIG_ENENRA_SENSOR_I2C_CLOCK_HZ,
           profile::kSensorI2cBusHardware.enable_internal_pullups ? "enabled" : "disabled");
#if CONFIG_ENENRA_OUTPUT_SSD1306
  ESP_LOGI(kStationLogTag,
           "event=i2c.bus_profile role=local_system controller=%d SDA=GPIO%d SCL=GPIO%d "
           "clock=%dHz internal_pullups=%s",
           profile::kSystemI2cBusHardware.controller, profile::kSystemI2cBusHardware.sda_gpio,
           profile::kSystemI2cBusHardware.scl_gpio, CONFIG_ENENRA_SYSTEM_I2C_CLOCK_HZ,
           profile::kSystemI2cBusHardware.enable_internal_pullups ? "enabled" : "disabled");
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
  ESP_LOGI(kStationLogTag,
           "event=i2c.endpoint_profile address=0x61 clock=%" PRIu32 "Hz scl_wait_us=%" PRIu32
           " transaction_timeout_ms=%d",
           profile::kScd30ClockHz, profile::kScd30SclWaitUs, profile::kScd30TransactionTimeoutMs);
#endif
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
  ESP_LOGI(kStationLogTag, "event=diagnostic.profile debug_tags=%s", ENENRA_DIAGNOSTIC_LOG_TAGS);
#endif
  const bool station_ready = application_storage_ready && initialize_station(runtime);
  finalize_system_health(runtime, station_ready);
  if (station_ready) {
    web::enable_inventory_control();
    publish_maintenance_diagnostics_current(runtime, monotonic_ms());
  }
  if (!station_ready) {
    runtime.bus.shutdown();
    if (runtime.rgb_output.initialized()) {
      runtime.rgb_output.set_system_faults({.inventory = true, .storage = true}, monotonic_ms());
    }
    while (true) {
      const core::MonotonicTimeMs now_ms = monotonic_ms();
      core::MonotonicTimeMs deadline = core::monotonic_deadline_after(now_ms, 1'000U);
      if (runtime.network_started) {
        deadline = std::min(deadline, runtime.network_next_service_ms);
      }
#if CONFIG_ENENRA_DRIVER_VEML7700
      deadline = std::min(deadline, runtime.light.next_action_ms());
#endif
      deadline = std::min(deadline, runtime.rgb_output.next_action_ms());
#if CONFIG_ENENRA_OUTPUT_SSD1306
      deadline = std::min(deadline, runtime.ssd1306_output.next_action_ms());
#endif
      wait_until(deadline);
      const core::MonotonicTimeMs service_ms = monotonic_ms();
      if (runtime.display.take_storage_retry()) {
        ESP_LOGI(kStationLogTag, "event=storage.local_retry");
        esp_restart();
      }
      service_configuration_mutation(runtime);
      service_network(runtime, service_ms);
      publish_display_diagnostics(runtime, service_ms);
      service_ambient_light(runtime, service_ms);
      runtime.rgb_output.service(service_ms);
#if CONFIG_ENENRA_OUTPUT_SSD1306
      runtime.ssd1306_output.service(service_ms);
#endif
    }
    return;
  }

  while (true) {
    const core::MonotonicTimeMs scheduled_deadline_ms = next_deadline(runtime);
    wait_until(scheduled_deadline_ms);
    const std::uint64_t cycle_started_us = monotonic_us();
    core::MonotonicTimeMs now_ms = cycle_started_us / 1'000U;
    service_configuration_mutation(runtime);
    service_network(runtime, now_ms);
    publish_display_diagnostics(runtime, now_ms);
    service_inventory_control_request(runtime, now_ms);
    service_maintenance_request(runtime, now_ms);
    service_ambient_light(runtime, now_ms);
    runtime.rgb_output.service(now_ms);
#if CONFIG_ENENRA_OUTPUT_SSD1306
    runtime.ssd1306_output.service(now_ms);
#endif
    if (!service_system_control(runtime, now_ms)) {
      continue;
    }
    runtime.cycle_id = next_cycle_id(runtime.cycle_id);
    const bool accepted_measurement = service_due_drivers(runtime, now_ms, runtime.cycle_id);
    service_active_maintenance(runtime, now_ms);
    if (runtime.maintenance_diagnostics_dirty) {
      publish_maintenance_diagnostics_current(runtime, now_ms);
    }
    update_canonical(runtime, now_ms, runtime.cycle_id);

    const core::PipelineStatus pipeline_status = evaluate_current_metrics(runtime, now_ms);
    if (pipeline_status != core::PipelineStatus::ok) {
      runtime.station_model.invalidate();
      web::publish_status(nullptr);
      runtime.rgb_output.publish(nullptr, now_ms);
      runtime.display.publish(nullptr, now_ms, nullptr);
#if CONFIG_ENENRA_OUTPUT_SSD1306
      runtime.ssd1306_output.publish(nullptr, now_ms);
#endif
      ESP_LOGE(kEvaluatorLogTag,
               ENENRA_CYCLE_LOG_PREFIX "event=evaluator.pipeline_failed status=%u",
               runtime.cycle_id.value, kPhaseEvaluation, static_cast<unsigned>(pipeline_status));
      observe_station_loop(runtime, scheduled_deadline_ms, cycle_started_us, monotonic_us());
      continue;
    }
#if defined(ENENRA_DIAGNOSTIC_LOG_TAGS)
    const core::Metric* const absolute_humidity = find_metric(
        runtime.evaluator_pipeline.derived_outputs(), core::CapabilityId::absolute_humidity);
    if (absolute_humidity != nullptr &&
        should_log_derived_metric(*absolute_humidity, runtime.last_logged_absolute_humidity,
                                  runtime.has_logged_absolute_humidity)) {
      log_debug_derived_metric(*absolute_humidity, now_ms, runtime.cycle_id);
      runtime.last_logged_absolute_humidity = *absolute_humidity;
      runtime.has_logged_absolute_humidity = true;
    }
#endif
    dispatch_driver_inputs(runtime, now_ms, runtime.cycle_id);
    const core::StationModelStatus station_model_status =
        rebuild_station_model(runtime, now_ms, runtime.cycle_id.value);
    if (station_model_status != core::StationModelStatus::ok) {
      ESP_LOGE(kStationLogTag, ENENRA_CYCLE_LOG_PREFIX "event=station.model_build_failed status=%u",
               runtime.cycle_id.value, kPhaseSnapshot, static_cast<unsigned>(station_model_status));
    }
    if (station_model_status == core::StationModelStatus::ok) {
      const core::StationSnapshot* const published_model = runtime.station_model.current();
      if (published_model != nullptr) {
        const history::TrendHistoryStatus history_status =
            web::status_server_running() ? web::ingest_status_history(*published_model)
                                         : runtime.trend_history.ingest(*published_model);
        if (history_status == history::TrendHistoryStatus::restarted_after_time_discontinuity) {
          ESP_LOGW(kHistoryLogTag,
                   ENENRA_CYCLE_LOG_PREFIX "event=history.time_discontinuity action=reset",
                   runtime.cycle_id.value, kPhaseSnapshot);
        } else if (history_status != history::TrendHistoryStatus::ok) {
          ESP_LOGE(kHistoryLogTag, ENENRA_CYCLE_LOG_PREFIX "event=history.ingest_failed status=%s",
                   runtime.cycle_id.value, kPhaseSnapshot, history::to_string(history_status));
        }
      }
    }
    web::publish_status(runtime.station_model.current());
    runtime.rgb_output.publish(runtime.station_model.current(), now_ms);
    runtime.display.publish(runtime.station_model.current(), now_ms, &runtime.trend_history);
#if CONFIG_ENENRA_OUTPUT_SSD1306
    runtime.ssd1306_output.publish(runtime.station_model.current(), now_ms);
#endif

    if (accepted_measurement) {
      log_debug_canonical_metric(runtime.co2.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.tvoc.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.voc_index.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.nox_index.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.equivalent_co2.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.temperature.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.humidity.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.pressure.metric, now_ms, runtime.cycle_id);
      log_debug_canonical_metric(runtime.formaldehyde.metric, now_ms, runtime.cycle_id);
      for (const core::CanonicalResult& particulate : runtime.particulate) {
        log_debug_canonical_metric(particulate.metric, now_ms, runtime.cycle_id);
      }
    }

    if (accepted_measurement &&
        (runtime.last_snapshot_log_ms == 0 ||
         core::monotonic_elapsed(now_ms, runtime.last_snapshot_log_ms) >= kSnapshotLogIntervalMs)) {
      const core::StationSnapshot* const snapshot = runtime.station_model.current();
      if (snapshot != nullptr) {
        log_periodic_snapshot(*snapshot, runtime.cycle_id);
        runtime.last_snapshot_log_ms = now_ms;
      }
    }
    observe_station_loop(runtime, scheduled_deadline_ms, cycle_started_us, monotonic_us());
  }
}

}  // namespace enenra::station
