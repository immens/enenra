#include "enenra/web/significant_events_api.h"

#include <string_view>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

[[nodiscard]] bool append_nullable_identity(json::Writer& writer,
                                            const std::uint64_t identity) noexcept {
  return identity == 0U ? writer.append("null") : writer.hex_identity(identity);
}

[[nodiscard]] bool append_nullable_capability(json::Writer& writer,
                                              const core::CapabilityId capability) noexcept {
  return capability == core::CapabilityId::count ? writer.append("null")
                                                 : writer.quoted(core::to_string(capability));
}

[[nodiscard]] bool has_driver_transition(const core::SignificantEventKind kind) noexcept {
  return kind == core::SignificantEventKind::sensor_state_changed;
}

[[nodiscard]] bool has_inventory_summary(const core::SignificantEventKind kind) noexcept {
  return kind == core::SignificantEventKind::inventory_enrolled ||
         kind == core::SignificantEventKind::inventory_reconciled;
}

[[nodiscard]] bool has_maintenance_operation(const core::SignificantEventKind kind) noexcept {
  return core::significant_event_category(kind) == core::SignificantEventCategory::maintenance;
}

[[nodiscard]] bool append_event(json::Writer& writer,
                                const core::SignificantEvent& event) noexcept {
  const core::SignificantEventCategory category = core::significant_event_category(event.kind);
  const core::SignificantEventSeverity severity = core::significant_event_severity(event);
  return writer.append("{\"sequence\":") && writer.unsigned_value(event.sequence) &&
         writer.append(",\"timestamp_ms\":") && writer.unsigned_value(event.timestamp_ms) &&
         writer.append(",\"category\":") && writer.quoted(core::to_string(category)) &&
         writer.append(",\"severity\":") && writer.quoted(core::to_string(severity)) &&
         writer.append(",\"event\":") && writer.quoted(core::to_string(event.kind)) &&
         writer.append(",\"subject\":") &&
         append_nullable_identity(writer, event.subject_instance_id) &&
         writer.append(",\"related\":") &&
         append_nullable_identity(writer, event.related_instance_id) &&
         writer.append(",\"preferred\":") &&
         append_nullable_identity(writer, event.preferred_instance_id) &&
         writer.append(",\"capability\":") &&
         append_nullable_capability(writer, event.capability) &&
         writer.append(",\"previous_state\":") &&
         (has_driver_transition(event.kind)
              ? writer.quoted(core::to_string(event.previous_driver_state))
              : writer.append("null")) &&
         writer.append(",\"current_state\":") &&
         (has_driver_transition(event.kind)
              ? writer.quoted(core::to_string(event.current_driver_state))
              : writer.append("null")) &&
         writer.append(",\"status\":") && writer.quoted(core::to_string(event.error.status)) &&
         writer.append(",\"context\":") && writer.quoted(core::to_string(event.error.context)) &&
         writer.append(",\"io_operation\":") &&
         writer.quoted(core::to_string(event.error.operation)) && writer.append(",\"detail\":") &&
         writer.unsigned_value(event.error.detail) && writer.append(",\"operation\":") &&
         (has_maintenance_operation(event.kind)
              ? writer.quoted(core::to_string(event.maintenance_operation))
              : writer.append("null")) &&
         writer.append(",\"inventory\":") &&
         (has_inventory_summary(event.kind)
              ? writer.append("{\"accepted\":") && writer.unsigned_value(event.accepted_count) &&
                    writer.append(",\"found\":") && writer.unsigned_value(event.found_count) &&
                    writer.append(",\"missing\":") && writer.unsigned_value(event.missing_count) &&
                    writer.append(",\"replaced\":") &&
                    writer.unsigned_value(event.replaced_count) && writer.append("}")
              : writer.append("null")) &&
         writer.append("}");
}

}  // namespace

WebStatusApiStatus stream_significant_events_json(const SignificantEventReader& reader,
                                                  const JsonChunkSink sink) noexcept {
  if (reader.context == nullptr || reader.snapshot == nullptr || reader.read == nullptr ||
      sink.context == nullptr || sink.write == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  core::SignificantEventRingSnapshot snapshot{};
  if (!reader.snapshot(reader.context, snapshot)) {
    return WebStatusApiStatus::diagnostic_events_unavailable;
  }

  json::Writer writer{sink};
  if (!writer.append("{\"revision\":") || !writer.unsigned_value(snapshot.revision) ||
      !writer.append(",\"capacity\":") || !writer.unsigned_value(core::kSignificantEventCapacity) ||
      !writer.append(",\"count\":") || !writer.unsigned_value(snapshot.count) ||
      !writer.append(",\"overwritten\":") || !writer.unsigned_value(snapshot.overwritten_count) ||
      !writer.append(",\"events\":[")) {
    return WebStatusApiStatus::write_failed;
  }

  for (std::size_t offset = 0U; offset < snapshot.count; ++offset) {
    core::SignificantEvent event{};
    const core::SignificantEventRingStatus status =
        reader.read(reader.context, snapshot, offset, event);
    if (status == core::SignificantEventRingStatus::snapshot_expired) {
      return WebStatusApiStatus::diagnostic_event_snapshot_expired;
    }
    if (status != core::SignificantEventRingStatus::ok) {
      return WebStatusApiStatus::diagnostic_events_unavailable;
    }
    if ((offset != 0U && !writer.append(",")) || !append_event(writer, event)) {
      return WebStatusApiStatus::write_failed;
    }
  }
  return writer.append("]}") && writer.finish() ? WebStatusApiStatus::ok
                                                : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
