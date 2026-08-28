#include "enenra/web/system_time_api.h"

#include "enenra/json/json.h"
#include "enenra/time/time_zone_catalog.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool nullable_unix_seconds(JsonWriter& writer, const bool present,
                                         const std::int64_t value) noexcept {
  return present && value >= 0 ? writer.unsigned_value(static_cast<std::uint64_t>(value))
                               : writer.append("null");
}

[[nodiscard]] bool nullable_age(JsonWriter& writer, const bool present,
                                const core::MonotonicTimeMs value) noexcept {
  return present ? writer.unsigned_value(value) : writer.append("null");
}

}  // namespace

WebStatusApiStatus stream_system_time_json(const time::WallClockSnapshot& snapshot,
                                           const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const bool valid = snapshot.validity == time::WallClockValidity::valid;
  const bool attempted = snapshot.last_result != time::WallClockSynchronizationResult::none;
  const bool encoded =
      writer.append("{\"validity\":") && writer.quoted(time::to_string(snapshot.validity)) &&
      writer.append(",\"source\":") && writer.quoted(time::to_string(snapshot.source)) &&
      writer.append(",\"time_zone\":") && writer.quoted(snapshot.time_zone.view()) &&
      writer.append(",\"catalog_version\":") && writer.quoted(time::time_zone_catalog_version()) &&
      writer.append(",\"captured_ms\":") && writer.unsigned_value(snapshot.captured_ms) &&
      writer.append(",\"utc_unix_seconds\":") &&
      nullable_unix_seconds(writer, valid, snapshot.utc_unix_seconds) &&
      writer.append(",\"last_synchronization\":{\"result\":") &&
      writer.quoted(time::to_string(snapshot.last_result)) && writer.append(",\"source\":") &&
      writer.quoted(time::to_string(snapshot.last_attempt_source)) &&
      writer.append(",\"unix_seconds\":") &&
      nullable_unix_seconds(writer, valid, snapshot.last_sync_unix_seconds) &&
      writer.append(",\"age_ms\":") &&
      nullable_age(writer, valid, snapshot.synchronization_age_ms) &&
      writer.append(",\"attempt_age_ms\":") &&
      nullable_age(writer, attempted, snapshot.last_attempt_age_ms) &&
      writer.append(",\"detail\":") && writer.unsigned_value(snapshot.last_detail) &&
      writer.append("}}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

WebStatusApiStatus stream_time_zone_catalog_json(const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  bool encoded = writer.append("{\"catalog_version\":") &&
                 writer.quoted(time::time_zone_catalog_version()) && writer.append(",\"count\":") &&
                 writer.unsigned_value(time::time_zone_catalog_size()) &&
                 writer.append(",\"zones\":[");
  for (std::size_t index = 0U; encoded && index < time::time_zone_catalog_size(); ++index) {
    encoded =
        (index == 0U || writer.append(",")) && writer.quoted(time::time_zone_catalog_name(index));
  }
  encoded = encoded && writer.append("]}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
