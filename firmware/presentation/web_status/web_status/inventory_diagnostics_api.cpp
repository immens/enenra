#include "enenra/web/inventory_diagnostics_api.h"

#include <cstddef>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool append_boolean(JsonWriter& writer, const bool value) noexcept {
  return writer.append(value ? "true" : "false");
}

[[nodiscard]] bool append_serial(JsonWriter& writer,
                                 const core::ManufacturerSerial& serial) noexcept {
  switch (serial.format) {
    case core::ManufacturerSerialFormat::none:
      return writer.append("null");
    case core::ManufacturerSerialFormat::numeric:
      return writer.append("{\"format\":\"numeric\",\"value\":") &&
             writer.hex_identity(serial.numeric_value) && writer.append("}");
    case core::ManufacturerSerialFormat::text:
      return writer.append("{\"format\":\"text\",\"value\":") &&
             writer.quoted(serial.text_view()) && writer.append("}");
  }
  return false;
}

[[nodiscard]] bool append_firmware(JsonWriter& writer,
                                   const core::FirmwareVersion& version) noexcept {
  if (!version.available) {
    return writer.append("null");
  }
  return writer.append("{\"major\":") && writer.unsigned_value(version.major) &&
         writer.append(",\"minor\":") && writer.unsigned_value(version.minor) && writer.append("}");
}

[[nodiscard]] bool append_capabilities(JsonWriter& writer,
                                       const core::CapabilityMask capabilities) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  bool first = true;
  for (std::uint8_t index = 0U; index < static_cast<std::uint8_t>(core::CapabilityId::count);
       ++index) {
    const auto capability = static_cast<core::CapabilityId>(index);
    if ((capabilities & core::capability_bit(capability)) == 0U) {
      continue;
    }
    if ((!first && !writer.append(",")) || !writer.quoted(core::to_string(capability))) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool append_device(JsonWriter& writer, const core::InventoryDevice& device) noexcept {
  return writer.append("{\"instance\":") && writer.hex_identity(device.instance_id) &&
         writer.append(",\"family\":") && writer.quoted(device.driver_type.view()) &&
         writer.append(",\"manufacturer\":") && writer.quoted(device.manufacturer.view()) &&
         writer.append(",\"model\":") && writer.quoted(device.model.view()) &&
         writer.append(",\"manufacturer_serial\":") &&
         append_serial(writer, device.manufacturer_serial) && writer.append(",\"firmware\":") &&
         append_firmware(writer, device.firmware_version) && writer.append(",\"bus\":") &&
         writer.unsigned_value(device.bus_id) && writer.append(",\"address\":") &&
         writer.unsigned_value(device.address) && writer.append(",\"capabilities\":") &&
         append_capabilities(writer, device.capabilities) && writer.append("}");
}

[[nodiscard]] bool append_control(JsonWriter& writer,
                                  const core::SystemControlSnapshot& control) noexcept {
  bool encoded = writer.append("{\"state\":") && writer.quoted(core::to_string(control.state)) &&
                 writer.append(",\"last_status\":") &&
                 writer.quoted(core::to_string(control.last_status)) &&
                 writer.append(",\"base_generation\":");
  encoded =
      encoded && (control.base_generation == 0U ? writer.append("null")
                                                : writer.unsigned_value(control.base_generation));
  return encoded && writer.append(",\"proposal_id\":") &&
         writer.unsigned_value(control.proposal_id) && writer.append(",\"expires_ms\":") &&
         writer.unsigned_value(control.expires_ms) && writer.append(",\"has_proposal\":") &&
         append_boolean(writer, control.has_proposal) && writer.append(",\"proposed_devices\":") &&
         writer.unsigned_value(control.proposed_device_count) && writer.append("}");
}

[[nodiscard]] bool append_summary(JsonWriter& writer,
                                  const core::InventoryDiagnosticsSnapshot& snapshot) noexcept {
  const core::InventoryReconciliation& reconciliation = snapshot.reconciliation;
  return writer.append("{\"accepted\":") &&
         writer.unsigned_value(snapshot.accepted_available ? snapshot.accepted.devices.size()
                                                           : 0U) &&
         writer.append(",\"observed\":") &&
         writer.unsigned_value(snapshot.observed_available ? snapshot.observed.devices.size()
                                                           : 0U) &&
         writer.append(",\"matched\":") &&
         writer.unsigned_value(snapshot.reconciliation_available ? reconciliation.matched_count
                                                                 : 0U) &&
         writer.append(",\"missing\":") &&
         writer.unsigned_value(snapshot.reconciliation_available ? reconciliation.missing_count
                                                                 : 0U) &&
         writer.append(",\"replaced\":") &&
         writer.unsigned_value(snapshot.reconciliation_available ? reconciliation.replaced_count
                                                                 : 0U) &&
         writer.append(",\"additional\":") &&
         writer.unsigned_value(
             snapshot.reconciliation_available ? reconciliation.new_found_indices.size() : 0U) &&
         writer.append("}");
}

[[nodiscard]] bool append_accepted(JsonWriter& writer,
                                   const core::InventoryDiagnosticsSnapshot& snapshot) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::size_t index = 0U; index < snapshot.accepted.devices.size(); ++index) {
    if (index != 0U && !writer.append(",")) {
      return false;
    }
    if (!writer.append("{\"expected\":") ||
        !append_device(writer, snapshot.accepted.devices[index]) || !writer.append(",\"match\":")) {
      return false;
    }
    if (!snapshot.reconciliation_available) {
      if (!writer.append("null,\"observed\":null}")) {
        return false;
      }
      continue;
    }
    const core::InventoryDeviceMatch match = snapshot.reconciliation.accepted_states[index];
    if (!writer.quoted(core::to_string(match)) || !writer.append(",\"observed\":")) {
      return false;
    }
    const std::size_t observed_index = snapshot.reconciliation.found_indices[index];
    if (observed_index == core::kNoInventoryIndex) {
      if (!writer.append("null}")) {
        return false;
      }
    } else if (observed_index >= snapshot.observed.devices.size() ||
               !append_device(writer, snapshot.observed.devices[observed_index]) ||
               !writer.append("}")) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_additional(JsonWriter& writer,
                                     const core::InventoryDiagnosticsSnapshot& snapshot) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  if (snapshot.reconciliation_available) {
    for (std::size_t index = 0U; index < snapshot.reconciliation.new_found_indices.size();
         ++index) {
      const std::size_t observed_index = snapshot.reconciliation.new_found_indices[index];
      if (observed_index >= snapshot.observed.devices.size() ||
          (index != 0U && !writer.append(",")) ||
          !append_device(writer, snapshot.observed.devices[observed_index])) {
        return false;
      }
    }
  }
  return writer.append("]");
}

}  // namespace

WebStatusApiStatus stream_inventory_diagnostics_json(
    const core::InventoryDiagnosticsSnapshot* const snapshot, const JsonChunkSink sink) noexcept {
  if (sink.context == nullptr || sink.write == nullptr) {
    return WebStatusApiStatus::invalid_argument;
  }
  JsonWriter writer{sink};
  if (snapshot == nullptr) {
    return writer.append("{\"state\":\"starting\",\"captured_ms\":null,") &&
                   writer.append("\"repository\":null,\"control\":null,") &&
                   writer.append("\"observation\":null,\"accepted\":[],\"additional\":[]}") &&
                   writer.finish()
               ? WebStatusApiStatus::ok
               : WebStatusApiStatus::write_failed;
  }

  bool encoded =
      writer.append("{\"state\":\"ready\",\"captured_ms\":") &&
      writer.unsigned_value(snapshot->captured_ms) && writer.append(",\"repository\":{\"load\":") &&
      writer.quoted(core::to_string(snapshot->load)) && writer.append(",\"generation\":");
  encoded = encoded &&
            (snapshot->accepted_available ? writer.unsigned_value(snapshot->accepted.generation)
                                          : writer.append("null"));
  encoded = encoded && writer.append(",\"storage_detail\":") &&
            writer.unsigned_value(snapshot->storage_detail) && writer.append("},\"control\":") &&
            append_control(writer, snapshot->control) && writer.append(",\"observation\":{") &&
            writer.append("\"kind\":");
  encoded = encoded && (snapshot->observed_available
                            ? writer.quoted(core::to_string(snapshot->observation_kind))
                            : writer.append("null"));
  encoded = encoded && writer.append(",\"reconciliation\":");
  encoded = encoded && (snapshot->reconciliation_available
                            ? writer.quoted(core::to_string(snapshot->reconciliation.status))
                            : writer.append("null"));
  encoded = encoded && writer.append(",\"summary\":") && append_summary(writer, *snapshot) &&
            writer.append("},\"accepted\":") && append_accepted(writer, *snapshot) &&
            writer.append(",\"additional\":") && append_additional(writer, *snapshot) &&
            writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
