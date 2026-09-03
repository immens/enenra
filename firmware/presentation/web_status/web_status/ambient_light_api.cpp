#include "enenra/web/ambient_light_api.h"

#include "enenra/json/json.h"

namespace enenra::web {
namespace {
[[nodiscard]] bool error_json(json::Writer& writer, const core::OperationError& error) noexcept {
  return writer.append("{\"status\":") && writer.quoted(core::to_string(error.status)) &&
         writer.append(",\"context\":") && writer.quoted(core::to_string(error.context)) &&
         writer.append(",\"operation\":") && writer.quoted(core::to_string(error.operation)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(error.detail) && writer.append("}");
}
}  // namespace

WebStatusApiStatus stream_ambient_light_json(const core::AmbientLightSnapshot& snapshot,
                                             const core::MonotonicTimeMs now_ms,
                                             const JsonChunkSink sink) noexcept {
  json::Writer writer{sink};
  const bool encoded =
      writer.append("{\"model\":\"VEML7700\",\"state\":") &&
      writer.quoted(core::to_string(snapshot.state)) && writer.append(",\"identified\":") &&
      writer.append(snapshot.identified ? "true" : "false") && writer.append(",\"device_id\":") &&
      writer.unsigned_value(snapshot.device_id) && writer.append(",\"current\":") &&
      writer.append(core::ambient_light_current(snapshot, now_ms) ? "true" : "false") &&
      writer.append(",\"sample\":") &&
      (snapshot.has_sample
           ? writer.append("{\"lux\":") && writer.float_value(snapshot.illuminance_lux) &&
                 writer.append(",\"raw\":") && writer.unsigned_value(snapshot.raw) &&
                 writer.append(",\"saturated\":") &&
                 writer.append(snapshot.saturated ? "true" : "false") &&
                 writer.append(",\"age_ms\":") &&
                 writer.unsigned_value(core::monotonic_elapsed(now_ms, snapshot.sampled_ms)) &&
                 writer.append("}")
           : writer.append("null")) &&
      writer.append(",\"last_error\":") && error_json(writer, snapshot.last_error) &&
      writer.append(",\"error_count\":") && writer.unsigned_value(snapshot.error_count) &&
      writer.append(",\"last_failure\":") &&
      (snapshot.error_count != 0U
           ? writer.append("{\"error\":") && error_json(writer, snapshot.last_failure) &&
                 writer.append(",\"age_ms\":") &&
                 writer.unsigned_value(core::monotonic_elapsed(now_ms, snapshot.last_failure_ms)) &&
                 writer.append("}")
           : writer.append("null")) &&
      writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}
}  // namespace enenra::web
