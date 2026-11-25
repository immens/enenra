#include "enenra/web/system_health_api.h"

#include <cstdio>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool append_project_storage(JsonWriter& writer,
                                          const core::ProjectStorageHealth& health) noexcept {
  return writer.append("{\"status\":") && writer.quoted(core::to_string(health.status)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(health.detail) &&
         writer.append("}");
}

[[nodiscard]] bool append_configuration(JsonWriter& writer,
                                        const core::ConfigurationHealth& health) noexcept {
  bool encoded = writer.append("{\"status\":") && writer.quoted(core::to_string(health.status)) &&
                 writer.append(",\"initialization\":");
  encoded = encoded &&
            (health.initialization_available ? writer.quoted(core::to_string(health.initialization))
                                             : writer.append("null"));
  return encoded && writer.append(",\"load\":") && writer.quoted(core::to_string(health.load)) &&
         writer.append(",\"generation\":") && writer.unsigned_value(health.generation) &&
         writer.append(",\"storage_detail\":") && writer.unsigned_value(health.storage_detail) &&
         writer.append("}");
}

[[nodiscard]] bool append_authentication(JsonWriter& writer,
                                         const core::AuthenticationHealth& health) noexcept {
  return writer.append("{\"status\":") && writer.quoted(core::to_string(health.status)) &&
         writer.append(",\"authority\":") && writer.quoted(core::to_string(health.authority)) &&
         writer.append(",\"storage_detail\":") && writer.unsigned_value(health.storage_detail) &&
         writer.append(",\"crypto_detail\":") && writer.unsigned_value(health.crypto_detail) &&
         writer.append("}");
}

[[nodiscard]] bool append_inventory(JsonWriter& writer,
                                    const core::InventoryHealth& health) noexcept {
  bool encoded = writer.append("{\"status\":") && writer.quoted(core::to_string(health.status)) &&
                 writer.append(",\"load\":") && writer.quoted(core::to_string(health.load)) &&
                 writer.append(",\"reconciliation\":");
  encoded = encoded &&
            (health.reconciliation_available ? writer.quoted(core::to_string(health.reconciliation))
                                             : writer.append("null"));
  return encoded && writer.append(",\"generation\":") && writer.unsigned_value(health.generation) &&
         writer.append(",\"storage_detail\":") && writer.unsigned_value(health.storage_detail) &&
         writer.append(",\"accepted\":") && writer.unsigned_value(health.accepted_count) &&
         writer.append(",\"found\":") && writer.unsigned_value(health.found_count) &&
         writer.append(",\"matched\":") && writer.unsigned_value(health.matched_count) &&
         writer.append(",\"missing\":") && writer.unsigned_value(health.missing_count) &&
         writer.append(",\"replaced\":") && writer.unsigned_value(health.replaced_count) &&
         writer.append(",\"additional\":") && writer.unsigned_value(health.additional_count) &&
         writer.append("}");
}

}  // namespace

WebEntityTag system_health_entity_tag(const std::uint64_t boot_id,
                                      const std::uint64_t revision) noexcept {
  WebEntityTag result{};
  const int length = std::snprintf(result.value.data(), result.value.size(), "\"s-%016llx-%llx\"",
                                   static_cast<unsigned long long>(boot_id),
                                   static_cast<unsigned long long>(revision));
  if (length > 0 && static_cast<std::size_t>(length) < result.value.size()) {
    result.length = static_cast<std::uint8_t>(length);
  }
  return result;
}

WebStatusApiStatus stream_system_health_json(const core::SystemHealthSnapshot& snapshot,
                                             const core::MonotonicTimeMs uptime_ms,
                                             const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const core::SystemHealthSummary summary = core::summarize_system_health(snapshot);
  const bool encoded =
      writer.append("{\"revision\":") && writer.unsigned_value(snapshot.revision) &&
      writer.append(",\"uptime_ms\":") && writer.unsigned_value(uptime_ms) &&
      writer.append(",\"status\":") && writer.quoted(core::to_string(summary.status)) &&
      writer.append(",\"issue\":") && writer.quoted(core::to_string(summary.issue)) &&
      writer.append(",\"subsystems\":{\"project_storage\":") &&
      append_project_storage(writer, snapshot.project_storage) &&
      writer.append(",\"configuration\":") &&
      append_configuration(writer, snapshot.configuration) &&
      writer.append(",\"authentication\":") &&
      append_authentication(writer, snapshot.authentication) && writer.append(",\"inventory\":") &&
      append_inventory(writer, snapshot.inventory) && writer.append(",\"station\":{\"status\":") &&
      writer.quoted(core::to_string(snapshot.station)) && writer.append("}}}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
