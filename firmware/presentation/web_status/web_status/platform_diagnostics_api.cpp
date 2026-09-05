#include "enenra/web/platform_diagnostics_api.h"

#include <string_view>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool boolean(JsonWriter& writer, const bool value) noexcept {
  return writer.append(value ? "true" : "false");
}

[[nodiscard]] bool percentage(JsonWriter& writer, const std::uint16_t hundredths) noexcept {
  return writer.float_value(static_cast<float>(hundredths) / 100.0F);
}

struct HeadroomEvidence {
  std::uint32_t total{};
  std::uint32_t minimum_free{};
};

[[nodiscard]] constexpr std::string_view headroom_status(
    const HeadroomEvidence& evidence) noexcept {
  if (evidence.total == 0U) {
    return "not_present";
  }
  const std::uint32_t reserve_threshold =
      (evidence.total / 4U) + (evidence.total % 4U == 0U ? 0U : 1U);
  return evidence.minimum_free >= reserve_threshold ? "healthy" : "degraded";
}

[[nodiscard]] bool memory_pool(JsonWriter& writer,
                               const core::MemoryPoolSnapshot& memory) noexcept {
  return writer.append("{\"present\":") && boolean(writer, memory.total_bytes > 0U) &&
         writer.append(",\"headroom_status\":") &&
         writer.quoted(headroom_status({
             .total = memory.total_bytes,
             .minimum_free = memory.minimum_free_bytes,
         })) &&
         writer.append(",\"total_bytes\":") && writer.unsigned_value(memory.total_bytes) &&
         writer.append(",\"free_bytes\":") && writer.unsigned_value(memory.free_bytes) &&
         writer.append(",\"minimum_free_bytes\":") &&
         writer.unsigned_value(memory.minimum_free_bytes) &&
         writer.append(",\"largest_free_block_bytes\":") &&
         writer.unsigned_value(memory.largest_free_block_bytes) &&
         writer.append(",\"used_percent\":") &&
         percentage(writer, memory.used_percent_hundredths) &&
         writer.append(",\"peak_used_percent\":") &&
         percentage(writer, memory.peak_used_percent_hundredths) && writer.append("}");
}

[[nodiscard]] bool task_stack(JsonWriter& writer, const core::TaskStackSnapshot& stack) noexcept {
  return writer.append("{\"headroom_status\":") &&
         writer.quoted(headroom_status({
             .total = stack.total_bytes,
             .minimum_free = stack.minimum_free_bytes,
         })) &&
         writer.append(",\"total_bytes\":") && writer.unsigned_value(stack.total_bytes) &&
         writer.append(",\"minimum_free_bytes\":") &&
         writer.unsigned_value(stack.minimum_free_bytes) &&
         writer.append(",\"peak_used_percent\":") &&
         percentage(writer, stack.peak_used_percent_hundredths) && writer.append("}");
}

[[nodiscard]] bool task_execution(JsonWriter& writer,
                                  const core::TaskExecutionSnapshot& task) noexcept {
  return writer.append("{\"affinity_core\":") && writer.signed_value(task.affinity_core) &&
         writer.append(",\"observed_core\":") && writer.unsigned_value(task.observed_core) &&
         writer.append(",\"priority\":") && writer.unsigned_value(task.priority) &&
         writer.append("}");
}

[[nodiscard]] bool recurring_task(JsonWriter& writer,
                                  const core::RecurringTaskDiagnosticsSnapshot& task) noexcept {
  bool encoded = writer.append("{\"available\":") && boolean(writer, task.available);
  if (!task.available) {
    return encoded && writer.append("}");
  }
  return encoded && writer.append(",\"task_stack\":") && task_stack(writer, task.task_stack) &&
         writer.append(",\"task_execution\":") && task_execution(writer, task.task_execution) &&
         writer.append("}");
}

[[nodiscard]] bool station_loop(JsonWriter& writer,
                                const core::StationLoopDiagnosticsSnapshot& loop) noexcept {
  bool encoded = writer.append("{\"available\":") && boolean(writer, loop.available);
  if (!loop.available) {
    return encoded && writer.append("}");
  }
  encoded = encoded && writer.append(",\"window_duration_ms\":") &&
            writer.unsigned_value(loop.window_duration_ms) && writer.append(",\"cycle_count\":") &&
            writer.unsigned_value(loop.cycle_count) && writer.append(",\"cycle_wall_total_us\":") &&
            writer.unsigned_value(loop.cycle_wall_total_us) &&
            writer.append(",\"cycle_wall_max_us\":") &&
            writer.unsigned_value(loop.cycle_wall_max_us) &&
            writer.append(",\"cycle_wall_share_percent\":") &&
            percentage(writer, loop.cycle_wall_share_percent_hundredths) &&
            writer.append(",\"scheduler_late_max_ms\":") &&
            writer.unsigned_value(loop.scheduler_late_max_ms) &&
            writer.append(",\"task_execution\":") && task_execution(writer, loop.task_execution) &&
            writer.append(",\"station_task_stack\":{\"available\":") &&
            boolean(writer, loop.station_task_stack_available);
  if (!loop.station_task_stack_available) {
    return encoded && writer.append("}}");
  }
  return encoded && writer.append(",\"headroom_status\":") &&
         writer.quoted(headroom_status({
             .total = loop.station_task_stack.total_bytes,
             .minimum_free = loop.station_task_stack.minimum_free_bytes,
         })) &&
         writer.append(",\"total_bytes\":") &&
         writer.unsigned_value(loop.station_task_stack.total_bytes) &&
         writer.append(",\"minimum_free_bytes\":") &&
         writer.unsigned_value(loop.station_task_stack.minimum_free_bytes) &&
         writer.append(",\"peak_used_percent\":") &&
         percentage(writer, loop.station_task_stack.peak_used_percent_hundredths) &&
         writer.append("}}");
}

}  // namespace

WebStatusApiStatus stream_platform_diagnostics_json(
    const core::PlatformDiagnosticsSnapshot& snapshot, const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const bool encoded =
      writer.append("{\"uptime_ms\":") && writer.unsigned_value(snapshot.uptime_ms) &&
      writer.append(",\"build\":{\"project\":") && writer.quoted(snapshot.build.project.view()) &&
      writer.append(",\"version\":") && writer.quoted(snapshot.build.version.view()) &&
      writer.append(",\"compiled_date\":") && writer.quoted(snapshot.build.compiled_date.view()) &&
      writer.append(",\"compiled_time\":") && writer.quoted(snapshot.build.compiled_time.view()) &&
      writer.append(",\"idf_version\":") && writer.quoted(snapshot.build.idf_version.view()) &&
      writer.append(",\"app_elf_sha256\":") &&
      writer.quoted(snapshot.build.app_elf_sha256.view()) && writer.append(",\"board_profile\":") &&
      writer.quoted(snapshot.build.board_profile.view()) &&
      writer.append("},\"platform\":{\"target\":\"esp32s3\",\"core_count\":") &&
      writer.unsigned_value(snapshot.platform.core_count) &&
      writer.append(",\"silicon_revision\":") &&
      writer.unsigned_value(snapshot.platform.silicon_revision) &&
      writer.append(",\"configured_cpu_mhz\":") &&
      writer.unsigned_value(snapshot.platform.configured_cpu_mhz) &&
      writer.append(",\"reset\":{\"reason\":") &&
      writer.quoted(core::to_string(snapshot.reset_reason)) && writer.append(",\"code\":") &&
      writer.unsigned_value(snapshot.reset_code) &&
      writer.append("}},\"resources\":{\"internal_heap\":") &&
      memory_pool(writer, snapshot.resources.internal_heap) && writer.append(",\"psram\":") &&
      memory_pool(writer, snapshot.resources.psram) && writer.append(",\"web_task_stack\":") &&
      task_stack(writer, snapshot.resources.current_task_stack) &&
      writer.append(",\"web_task_execution\":") &&
      task_execution(writer, snapshot.resources.current_task_execution) &&
      writer.append(",\"station_loop\":") && station_loop(writer, snapshot.station_loop) &&
      writer.append(",\"weather_worker\":") && recurring_task(writer, snapshot.weather_worker) &&
      writer.append(",\"mqtt_worker\":") && recurring_task(writer, snapshot.mqtt_worker) &&
      writer.append("},\"features\":{\"sensor_driver_capacity\":") &&
      writer.unsigned_value(snapshot.features.sensor_driver_capacity) &&
      writer.append(",\"sensor_station\":") && boolean(writer, snapshot.features.sensor_station) &&
      writer.append(",\"network\":") && boolean(writer, snapshot.features.network) &&
      writer.append(",\"trend_history\":") && boolean(writer, snapshot.features.trend_history) &&
      writer.append(",\"web_status\":") && boolean(writer, snapshot.features.web_status) &&
      writer.append(",\"mqtt_telemetry\":") && boolean(writer, snapshot.features.mqtt_telemetry) &&
      writer.append(",\"rgb_output\":") && boolean(writer, snapshot.features.rgb_output) &&
      writer.append(",\"ssd1306_output\":") && boolean(writer, snapshot.features.ssd1306_output) &&
      writer.append(",\"protected_storage\":") &&
      boolean(writer, snapshot.features.protected_storage) && writer.append("}}") &&
      writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
