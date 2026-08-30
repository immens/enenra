#include "enenra/web/driver_input_diagnostics_api.h"

#include <cstddef>
#include <string_view>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

[[nodiscard]] bool append_nullable_time(json::Writer& writer, const bool present,
                                        const core::MonotonicTimeMs value) noexcept {
  return present ? writer.unsigned_value(value) : writer.append("null");
}

[[nodiscard]] bool append_sources(json::Writer& writer,
                                  const core::MetricProvenance& provenance) noexcept {
  bool first = true;
  if (!writer.append("[")) {
    return false;
  }
  if (provenance.source_instance_id != 0U) {
    if (!writer.hex_identity(provenance.source_instance_id)) {
      return false;
    }
    first = false;
  }
  for (const std::uint64_t identity : provenance.additional_source_instance_ids) {
    if (identity == 0U) {
      continue;
    }
    if ((!first && !writer.append(",")) || !writer.hex_identity(identity)) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool append_provenance(json::Writer& writer,
                                     const core::DriverInputDiagnostic& diagnostic) noexcept {
  if (!diagnostic.has_last_applied) {
    return writer.append("null");
  }
  return writer.append("{\"producer\":") &&
         writer.quoted(diagnostic.last_applied_provenance.producer_id) &&
         writer.append(",\"sources\":") &&
         append_sources(writer, diagnostic.last_applied_provenance) && writer.append("}");
}

[[nodiscard]] bool append_input(json::Writer& writer,
                                const core::DriverInputDiagnosticRecord& record) noexcept {
  const core::DriverIdentity& target = record.target;
  const core::DriverInputDescriptor& descriptor = record.descriptor;
  const core::DriverInputDiagnostic& diagnostic = record.diagnostic;
  return writer.append("{\"target\":{\"instance\":") && writer.hex_identity(target.instance_id) &&
         writer.append(",\"family\":") && writer.quoted(target.driver_type) &&
         writer.append(",\"model\":") && writer.quoted(target.model) &&
         writer.append(",\"bus\":") && writer.unsigned_value(target.bus_id) &&
         writer.append(",\"address\":") && writer.unsigned_value(target.address) &&
         writer.append("},\"capability\":") &&
         writer.quoted(core::to_string(descriptor.capability)) && writer.append(",\"purpose\":") &&
         writer.quoted(core::to_string(descriptor.purpose)) && writer.append(",\"requirement\":") &&
         writer.quoted(core::to_string(descriptor.requirement)) &&
         writer.append(",\"quality_policy\":") &&
         writer.quoted(core::to_string(descriptor.quality_policy)) &&
         writer.append(",\"maximum_age_ms\":") &&
         writer.unsigned_value(descriptor.maximum_age_ms) &&
         writer.append(",\"minimum_application_interval_ms\":") &&
         writer.unsigned_value(descriptor.minimum_application_interval_ms) &&
         writer.append(",\"state\":") && writer.quoted(core::to_string(diagnostic.state)) &&
         writer.append(",\"last_result\":{\"status\":") &&
         writer.quoted(core::to_string(diagnostic.last_result.status)) &&
         writer.append(",\"context\":") &&
         writer.quoted(core::to_string(diagnostic.last_result.context)) &&
         writer.append(",\"io_operation\":") &&
         writer.quoted(core::to_string(diagnostic.last_result.operation)) &&
         writer.append(",\"detail\":") && writer.unsigned_value(diagnostic.last_result.detail) &&
         writer.append("},\"last_observed_ms\":") &&
         append_nullable_time(writer, diagnostic.last_observed_ms != 0U,
                              diagnostic.last_observed_ms) &&
         writer.append(",\"last_application\":") &&
         writer.quoted(core::to_string(diagnostic.last_application)) &&
         writer.append(",\"last_applied_ms\":") &&
         append_nullable_time(writer, diagnostic.has_last_applied, diagnostic.last_applied_ms) &&
         writer.append(",\"last_applied_provenance\":") && append_provenance(writer, diagnostic) &&
         writer.append("}");
}

}  // namespace

WebStatusApiStatus stream_driver_input_diagnostics_json(
    const core::DriverInputDiagnosticsSnapshot* const snapshot, const JsonChunkSink sink) noexcept {
  if (sink.context == nullptr || sink.write == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  json::Writer writer{sink};
  if (snapshot == nullptr) {
    return writer.append("{\"state\":\"starting\",\"captured_ms\":null,\"inputs\":[]}") &&
                   writer.finish()
               ? WebStatusApiStatus::ok
               : WebStatusApiStatus::write_failed;
  }
  if (!writer.append("{\"state\":\"ready\",\"captured_ms\":") ||
      !writer.unsigned_value(snapshot->captured_ms) || !writer.append(",\"inputs\":[")) {
    return WebStatusApiStatus::write_failed;
  }
  for (std::size_t index = 0U; index < snapshot->inputs.size(); ++index) {
    if ((index != 0U && !writer.append(",")) || !append_input(writer, snapshot->inputs[index])) {
      return WebStatusApiStatus::write_failed;
    }
  }
  return writer.append("]}") && writer.finish() ? WebStatusApiStatus::ok
                                                : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
