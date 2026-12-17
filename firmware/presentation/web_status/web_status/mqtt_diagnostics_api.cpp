#include "enenra/web/mqtt_diagnostics_api.h"

#include "enenra/json/json.h"

namespace enenra::web {

WebStatusApiStatus stream_mqtt_diagnostics_json(const mqtt::PublisherDiagnostics& snapshot,
                                                const core::MonotonicTimeMs now_ms,
                                                const JsonChunkSink sink) noexcept {
  json::Writer writer{sink};
  const bool has_publication = snapshot.last_published_generation != 0U;
  bool encoded =
      writer.append("{\"enabled\":") && writer.append(snapshot.enabled ? "true" : "false") &&
      writer.append(",\"state\":") && writer.quoted(mqtt::to_string(snapshot.state)) &&
      writer.append(",\"session_usable\":") &&
      writer.append(snapshot.session_usable ? "true" : "false") &&
      writer.append(",\"last_error\":{\"status\":") &&
      writer.quoted(mqtt::to_string(snapshot.last_error)) && writer.append(",\"detail\":") &&
      writer.unsigned_value(snapshot.last_error_detail) &&
      writer.append("},\"last_publication\":{");
  encoded = encoded && writer.append("\"generation\":");
  encoded = encoded && (has_publication ? writer.unsigned_value(snapshot.last_published_generation)
                                        : writer.append("null"));
  encoded = encoded && writer.append(",\"timestamp_ms\":");
  encoded = encoded && (has_publication ? writer.unsigned_value(snapshot.last_publish_ms)
                                        : writer.append("null"));
  encoded = encoded && writer.append(",\"age_ms\":");
  encoded = encoded &&
            (has_publication && now_ms >= snapshot.last_publish_ms
                 ? writer.unsigned_value(core::monotonic_elapsed(now_ms, snapshot.last_publish_ms))
                 : writer.append("null"));
  encoded = encoded && writer.append("},\"counters\":{\"connections\":") &&
            writer.unsigned_value(snapshot.connection_count) &&
            writer.append(",\"disconnects\":") &&
            writer.unsigned_value(snapshot.disconnect_count) &&
            writer.append(",\"publication_failures\":") &&
            writer.unsigned_value(snapshot.publication_failure_count) && writer.append("}}") &&
            writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
