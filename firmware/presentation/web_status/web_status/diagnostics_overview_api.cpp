#include "enenra/web/diagnostics_overview_api.h"

#include <string_view>

#include "enenra/web/ambient_light_api.h"
#include "enenra/web/mqtt_diagnostics_api.h"
#include "enenra/web/network_diagnostics_api.h"
#include "enenra/web/system_time_api.h"

namespace enenra::web {
namespace {

template <typename Encode>
[[nodiscard]] bool send_section(const JsonChunkSink sink, const std::string_view prefix,
                                const bool available, const Encode& encode) noexcept {
  return sink.write(sink.context, prefix) &&
         (available ? encode() == WebStatusApiStatus::ok : sink.write(sink.context, "null"));
}

[[nodiscard]] bool append_copy_time(json::Writer& writer,
                                    const std::optional<core::MonotonicTimeMs> copied_ms) noexcept {
  return copied_ms.has_value() ? writer.unsigned_value(*copied_ms) : writer.append("null");
}

[[nodiscard]] bool send_copy_times(const DiagnosticsOverview& overview,
                                   const JsonChunkSink sink) noexcept {
  json::Writer writer{sink};
  return writer.append("{\"station_copied_ms\":") &&
         append_copy_time(writer, overview.station_copied_ms) &&
         writer.append(",\"runtime_copied_ms\":") &&
         append_copy_time(writer, overview.runtime_copied_ms) && writer.finish();
}

}  // namespace

WebStatusApiStatus stream_diagnostics_overview_json(const DiagnosticsOverview& overview,
                                                    const JsonChunkSink sink) noexcept {
  if (sink.context == nullptr || sink.write == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  const core::MonotonicTimeMs runtime_ms = overview.runtime_copied_ms.value_or(0U);
  const bool sent =
      send_copy_times(overview, sink) &&
      send_section(sink, ",\"assessment\":", overview.station_copied_ms.has_value(),
                   [&] {
                     return stream_assessment_diagnostics_json(
                         overview.station == nullptr ? nullptr : &overview.station->attention,
                         sink);
                   }) &&
      send_section(sink, ",\"devices\":", overview.station != nullptr,
                   [&] {
                     return stream_station_devices_json(
                         *overview.station, overview.station_copied_ms.value_or(0U), sink);
                   }) &&
      send_section(sink, ",\"maintenance\":", overview.maintenance_submission != nullptr,
                   [&] {
                     return stream_maintenance_diagnostics_json(
                         overview.maintenance, overview.station, *overview.maintenance_submission,
                         sink);
                   }) &&
      send_section(
          sink, ",\"network\":", overview.network != nullptr,
          [&] { return stream_network_diagnostics_json(*overview.network, runtime_ms, sink); }) &&
      send_section(
          sink, ",\"mqtt\":", overview.mqtt != nullptr,
          [&] { return stream_mqtt_diagnostics_json(*overview.mqtt, runtime_ms, sink); }) &&
      send_section(sink, ",\"light\":", overview.light != nullptr,
                   [&] { return stream_ambient_light_json(*overview.light, runtime_ms, sink); }) &&
      send_section(sink, ",\"time\":", overview.time != nullptr,
                   [&] { return stream_system_time_json(*overview.time, sink); }) &&
      sink.write(sink.context, "}");
  return sent ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
