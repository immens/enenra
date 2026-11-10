#include "enenra/presentation/ssd1306_summary.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace enenra::presentation {
namespace {

using Row = Ssd1306TextFrame::Row;

enum class MetricRowKind : std::uint8_t {
  particulate,
  carbon_dioxide,
  voc,
  humidity,
  temperature,
  pressure,
};

struct HardwareSummary {
  const core::StationDeviceSnapshot* problem{};
  std::size_t operational_count{};
  std::size_t total_count{};
  char status{'.'};
};

struct MetricCandidate {
  MetricRowKind kind{};
  const char* label{};
  const char* unit{};
  const core::Metric* metric{};
  const core::ConditionResult* condition{};
  std::uint8_t severity{};
  std::uint8_t stable_rank{};
  bool expected{};
  bool attention{};
  bool dominant{};
};

void clear_row(Row& row) noexcept {
  row.fill(' ');
  row.back() = '\0';
}

void write_text(Row& row, const std::size_t offset, const std::string_view text,
                const std::size_t maximum_length) noexcept {
  if (offset >= Ssd1306TextFrame::kMaximumCharactersPerRow) {
    return;
  }
  const std::size_t available = Ssd1306TextFrame::kMaximumCharactersPerRow - offset;
  const std::size_t length = std::min({text.size(), maximum_length, available});
  for (std::size_t index = 0; index < length; ++index) {
    row[offset + index] = text[index];
  }
}

template <std::size_t Capacity>
void format_message(std::array<char, Capacity>& message, const char* const format, ...) noexcept {
  va_list arguments;
  va_start(arguments, format);
  static_cast<void>(std::vsnprintf(message.data(), message.size(), format, arguments));
  va_end(arguments);
  message.back() = '\0';
}

[[nodiscard]] constexpr const char* condition_token(const core::ConditionLevel level) noexcept {
  switch (level) {
    case core::ConditionLevel::good:
      return "GOOD";
    case core::ConditionLevel::fair:
      return "FAIR";
    case core::ConditionLevel::poor:
      return "POOR";
    case core::ConditionLevel::very_poor:
      return "VERY_POOR";
  }
  return "UNKNOWN";
}

[[nodiscard]] constexpr const char* action_token(const core::ActionId action) noexcept {
  switch (action) {
    case core::ActionId::none:
      return "NONE";
    case core::ActionId::improve_ventilation_if_outdoor_air_allows:
      return "VENT";
    case core::ActionId::reduce_particle_sources:
      return "REDUCE_PM";
    case core::ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows:
      return "VOC_VENT";
    case core::ActionId::warm_room:
      return "WARM";
    case core::ActionId::cool_room:
      return "COOL";
    case core::ActionId::increase_humidity_cautiously:
      return "HUMIDIFY";
    case core::ActionId::reduce_humidity:
      return "DEHUMID";
    case core::ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows:
      return "NOX_VENT";
    case core::ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows:
      return "HCHO_VENT";
  }
  return "NONE";
}

[[nodiscard]] constexpr const char* action_message(const core::ActionId action) noexcept {
  switch (action) {
    case core::ActionId::none:
      return "No action needed.";
    case core::ActionId::improve_ventilation_if_outdoor_air_allows:
      return "Increase ventilation if outdoor conditions allow.";
    case core::ActionId::reduce_particle_sources:
      return "Reduce particle sources; check cooking, smoke, candles, and dust.";
    case core::ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows:
      return "Reduce solvent, fragrance, and cleaner sources; ventilate if outdoor conditions "
             "allow.";
    case core::ActionId::warm_room:
      return "Increase the room temperature.";
    case core::ActionId::cool_room:
      return "Reduce heat or cool the room.";
    case core::ActionId::increase_humidity_cautiously:
      return "Increase humidity cautiously and avoid condensation.";
    case core::ActionId::reduce_humidity:
      return "Reduce humidity and check moisture sources.";
    case core::ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows:
      return "Reduce combustion sources; ventilate if outdoor conditions allow.";
    case core::ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows:
      return "Reduce formaldehyde sources; ventilate if outdoor conditions allow.";
  }
  return "No action needed.";
}

void format_header(Row& row, const std::string_view left,
                   const HardwareSummary& hardware) noexcept {
  clear_row(row);
  std::array<char, 20> right{};
  static_cast<void>(std::snprintf(right.data(), right.size(), "%zu/%zu %c",
                                  hardware.operational_count, hardware.total_count,
                                  hardware.status));
  const std::size_t right_length =
      std::min(std::strlen(right.data()), Ssd1306TextFrame::kMaximumCharactersPerRow);
  const std::size_t right_offset = Ssd1306TextFrame::kMaximumCharactersPerRow - right_length;
  write_text(row, right_offset, right.data(), right_length);
  if (right_offset > 0U) {
    write_text(row, 0U, left, right_offset - 1U);
  }
}

[[nodiscard]] HardwareSummary summarize_hardware(const core::StationSnapshot& snapshot) noexcept {
  HardwareSummary summary{};
  summary.total_count = snapshot.devices.size();
  const core::StationDeviceSnapshot* degraded = nullptr;
  unsigned worst_rank = snapshot.devices.empty() ? 1U : 0U;

  for (const core::StationDeviceSnapshot& device : snapshot.devices.values()) {
    const bool device_fault =
        device.health.device_status.available && device.health.device_status.fault_mask != 0U;
    unsigned rank = 0U;
    switch (device.health.state) {
      case core::DriverState::operational:
        if (!device_fault) {
          ++summary.operational_count;
        }
        rank = device_fault ? 3U : 0U;
        break;
      case core::DriverState::detected:
        rank = 1U;
        break;
      case core::DriverState::initializing:
        rank = 2U;
        break;
      case core::DriverState::degraded:
      case core::DriverState::failed:
      case core::DriverState::unavailable:
        rank = 3U;
        break;
    }
    worst_rank = std::max(worst_rank, rank);

    const bool persistent_fault = device_fault ||
                                  device.health.state == core::DriverState::failed ||
                                  device.health.state == core::DriverState::unavailable;
    if (persistent_fault && summary.problem == nullptr) {
      summary.problem = &device;
    } else if (device.health.state == core::DriverState::degraded && degraded == nullptr) {
      degraded = &device;
    }
  }

  if (summary.problem == nullptr) {
    summary.problem = degraded;
  }
  switch (worst_rank) {
    case 0U:
      summary.status = '+';
      break;
    case 1U:
      summary.status = '.';
      break;
    case 2U:
      summary.status = '^';
      break;
    default:
      summary.status = '!';
      break;
  }
  return summary;
}

void format_hardware_message(
    std::array<char, Ssd1306SummaryContent::kMaximumMessageCharacters + 1>& message,
    const core::StationDeviceSnapshot& device) noexcept {
  constexpr std::size_t kMaximumModelCharacters = 48;
  const int model_length =
      static_cast<int>(std::min(device.identity.model.size(), kMaximumModelCharacters));
  if (device.health.device_status.available && device.health.device_status.fault_mask != 0U) {
    format_message(
        message, "%.*s: device fault 0x%08lX", model_length,
        // `%.*s` consumes exactly `model_length`; NUL termination is not required.
        device.identity.model.data(),  // NOLINT(bugprone-suspicious-stringview-data-usage)
        static_cast<unsigned long>(device.health.device_status.fault_mask));
    return;
  }
  const char* state = "failed";
  switch (device.health.state) {
    case core::DriverState::degraded:
      state = "recovering";
      break;
    case core::DriverState::failed:
      state = "failed";
      break;
    case core::DriverState::unavailable:
      state = "unavailable";
      break;
    case core::DriverState::detected:
    case core::DriverState::initializing:
    case core::DriverState::operational:
      break;
  }
  format_message(
      message, "%.*s: %s", model_length,
      device.identity.model
          .data(),  // NOLINT(bugprone-suspicious-stringview-data-usage): `%.*s` is bounded.
      state);
}

[[nodiscard]] constexpr bool factor_matches(const MetricRowKind kind,
                                            const core::FactorId factor) noexcept {
  switch (kind) {
    case MetricRowKind::particulate:
      return factor == core::FactorId::pm2_5 || factor == core::FactorId::pm10;
    case MetricRowKind::carbon_dioxide:
      return factor == core::FactorId::carbon_dioxide;
    case MetricRowKind::voc:
      return factor == core::FactorId::tvoc;
    case MetricRowKind::humidity:
      return factor == core::FactorId::humidity_high || factor == core::FactorId::humidity_low;
    case MetricRowKind::temperature:
      return factor == core::FactorId::temperature_high ||
             factor == core::FactorId::temperature_low;
    case MetricRowKind::pressure:
      return false;
  }
  return false;
}

void apply_condition_rank(MetricCandidate& candidate,
                          const core::FactorId dominant_factor) noexcept {
  candidate.dominant = factor_matches(candidate.kind, dominant_factor);
  if (candidate.condition == nullptr || !candidate.condition->has_level ||
      !core::is_current(candidate.condition->quality)) {
    return;
  }
  const bool directional_comfort =
      candidate.kind == MetricRowKind::humidity || candidate.kind == MetricRowKind::temperature;
  if (directional_comfort && candidate.condition->level != core::ConditionLevel::good &&
      !factor_matches(candidate.kind, candidate.condition->factor)) {
    return;
  }
  candidate.severity = static_cast<std::uint8_t>(candidate.condition->level);
  candidate.attention = candidate.condition->level != core::ConditionLevel::good;
}

[[nodiscard]] bool candidate_before(const MetricCandidate& left,
                                    const MetricCandidate& right) noexcept {
  if (left.expected != right.expected) {
    return left.expected;
  }
  if (left.severity != right.severity) {
    return left.severity > right.severity;
  }
  if (left.dominant != right.dominant) {
    return left.dominant;
  }
  return left.stable_rank < right.stable_rank;
}

void sort_candidates(std::array<MetricCandidate, 6>& candidates) noexcept {
  for (std::size_t index = 1U; index < candidates.size(); ++index) {
    MetricCandidate candidate = candidates[index];
    std::size_t destination = index;
    while (destination > 0U && candidate_before(candidate, candidates[destination - 1U])) {
      candidates[destination] = candidates[destination - 1U];
      --destination;
    }
    candidates[destination] = candidate;
  }
}

[[nodiscard]] bool expected(const core::CapabilityMask mask,
                            const core::CapabilityId capability) noexcept {
  return (mask & core::capability_bit(capability)) != 0U;
}

[[nodiscard]] char metric_status(const core::Metric* const metric,
                                 const char hardware_status) noexcept {
  if (metric == nullptr) {
    return hardware_status == '^' || hardware_status == '.' ? hardware_status : '-';
  }
  if (metric->quality == core::MetricQuality::degraded &&
      (metric->reason == core::QualityReason::warming_up ||
       metric->reason == core::QualityReason::warming_window)) {
    return '^';
  }
  switch (metric->quality) {
    case core::MetricQuality::valid:
      return '+';
    case core::MetricQuality::degraded:
      return '.';
    case core::MetricQuality::stale:
    case core::MetricQuality::invalid:
    case core::MetricQuality::unavailable:
      return '-';
  }
  return '-';
}

[[nodiscard]] bool current_numeric_value(const core::Metric* const metric, double& value) noexcept {
  if (metric == nullptr || !metric->has_value || !core::is_current(metric->quality)) {
    return false;
  }
  switch (metric->value.type) {
    case core::ValueType::float32:
      value = static_cast<double>(metric->value.float32_value);
      return std::isfinite(value);
    case core::ValueType::uint32:
      value = static_cast<double>(metric->value.uint32_value);
      return true;
    case core::ValueType::condition_level:
    case core::ValueType::factor_id:
    case core::ValueType::action_id:
      return false;
  }
  return false;
}

void format_metric_row(Row& row, const MetricCandidate& candidate,
                       const char hardware_status) noexcept {
  clear_row(row);
  row[0] = candidate.attention ? '>' : ' ';
  write_text(row, 2U, candidate.label, 4U);

  std::array<char, 12> value_text{};
  const char* unit = candidate.unit;
  double value = 0.0;
  if (!current_numeric_value(candidate.metric, value)) {
    std::memcpy(value_text.data(), "      --.--", 11U);
  } else {
    if ((candidate.kind == MetricRowKind::carbon_dioxide || candidate.kind == MetricRowKind::voc) &&
        (value > 99'999'999.99 || value < -9'999'999.99)) {
      value /= 1'000.0;
      unit = candidate.kind == MetricRowKind::carbon_dioxide ? "kppm" : "kppb";
    }
    const int length = std::snprintf(value_text.data(), value_text.size(), "%11.2f", value);
    if (length != 11) {
      std::memcpy(value_text.data(), "########.##", 11U);
    }
  }
  write_text(row, 7U, std::string_view{value_text.data(), 11U}, 11U);
  write_text(row, 19U, unit, 4U);
  row[Ssd1306TextFrame::kMaximumCharactersPerRow - 1U] =
      metric_status(candidate.metric, hardware_status);
}

[[nodiscard]] std::size_t message_offset(const Ssd1306SummaryContent& content,
                                         const core::MonotonicTimeMs elapsed_ms) noexcept {
  const std::size_t length = std::strlen(content.message.data());
  if (length <= Ssd1306TextFrame::kMaximumCharactersPerRow) {
    return 0U;
  }
  const std::size_t maximum_offset = length - Ssd1306TextFrame::kMaximumCharactersPerRow;
  const core::MonotonicTimeMs scroll_duration =
      static_cast<core::MonotonicTimeMs>(maximum_offset) * Ssd1306SummaryProjector::kMarqueeStepMs;
  const core::MonotonicTimeMs scroll_end =
      Ssd1306SummaryProjector::kMarqueeEndpointPauseMs + scroll_duration;
  const core::MonotonicTimeMs cycle = scroll_end + Ssd1306SummaryProjector::kMarqueeEndpointPauseMs;
  const core::MonotonicTimeMs phase = elapsed_ms % cycle;
  if (phase < Ssd1306SummaryProjector::kMarqueeEndpointPauseMs) {
    return 0U;
  }
  if (phase >= scroll_end) {
    return maximum_offset;
  }
  return static_cast<std::size_t>((phase - Ssd1306SummaryProjector::kMarqueeEndpointPauseMs) /
                                  Ssd1306SummaryProjector::kMarqueeStepMs);
}

void compose_message_row(const Ssd1306SummaryContent& content,
                         const core::MonotonicTimeMs elapsed_ms, Row& row) noexcept {
  clear_row(row);
  const std::size_t offset = message_offset(content, elapsed_ms);
  const std::string_view message{content.message.data()};
  if (offset < message.size()) {
    write_text(row, 0U, message.substr(offset), Ssd1306TextFrame::kMaximumCharactersPerRow);
  }
}

}  // namespace

bool Ssd1306SummaryProjector::project(const core::StationSnapshot* const snapshot,
                                      Ssd1306SummaryContent& output) noexcept {
  output = {};
  if (snapshot == nullptr) {
    return false;
  }

  const HardwareSummary hardware = summarize_hardware(*snapshot);
  const char* const overall = snapshot->attention.overall.has_level
                                  ? condition_token(snapshot->attention.overall.level)
                                  : "UNKNOWN";
  format_header(output.overall_header, overall, hardware);
  format_header(output.action_header, action_token(snapshot->attention.primary_action), hardware);
  output.alternate_header = snapshot->attention.primary_action != core::ActionId::none;

  format_message(output.message, "%s", action_message(snapshot->attention.primary_action));
  if (hardware.problem != nullptr) {
    format_hardware_message(output.message, *hardware.problem);
  }

  const core::Metric* const pm2_5 =
      snapshot->find_canonical(core::CapabilityId::pm_mass_concentration_2_5);
  const core::Metric* const pm10 =
      snapshot->find_canonical(core::CapabilityId::pm_mass_concentration_10);
  const bool evaluator_selected_pm10 =
      snapshot->attention.particulate.factor == core::FactorId::pm10;
  const bool select_pm10 = pm10 != nullptr && (evaluator_selected_pm10 || pm2_5 == nullptr);
  const core::Metric* const particulate = select_pm10 ? pm10 : pm2_5;

  std::array<MetricCandidate, 6> candidates{{
      {
          .kind = MetricRowKind::particulate,
          .label = select_pm10 ? "PM10" : "PM25",
          .unit = "ugm3",
          .metric = particulate,
          .condition = &snapshot->attention.particulate,
          .stable_rank = 0U,
          .expected = expected(snapshot->expected_capabilities,
                               core::CapabilityId::pm_mass_concentration_2_5) ||
                      expected(snapshot->expected_capabilities,
                               core::CapabilityId::pm_mass_concentration_10),
      },
      {
          .kind = MetricRowKind::carbon_dioxide,
          .label = "CO2",
          .unit = "ppm",
          .metric = snapshot->find_canonical(core::CapabilityId::carbon_dioxide),
          .condition = &snapshot->attention.co2,
          .stable_rank = 1U,
          .expected = expected(snapshot->expected_capabilities, core::CapabilityId::carbon_dioxide),
      },
      {
          .kind = MetricRowKind::voc,
          .label = "TVOC",
          .unit = "ppb",
          .metric = snapshot->find_canonical(core::CapabilityId::total_volatile_organic_compounds),
          .condition = &snapshot->attention.voc,
          .stable_rank = 2U,
          .expected = expected(snapshot->expected_capabilities,
                               core::CapabilityId::total_volatile_organic_compounds),
      },
      {
          .kind = MetricRowKind::humidity,
          .label = "RH",
          .unit = "%",
          .metric = snapshot->find_canonical(core::CapabilityId::relative_humidity),
          .condition = &snapshot->attention.comfort,
          .stable_rank = 3U,
          .expected =
              expected(snapshot->expected_capabilities, core::CapabilityId::relative_humidity),
      },
      {
          .kind = MetricRowKind::temperature,
          .label = "T",
          .unit = "C",
          .metric = snapshot->find_canonical(core::CapabilityId::temperature),
          .condition = &snapshot->attention.comfort,
          .stable_rank = 4U,
          .expected = expected(snapshot->expected_capabilities, core::CapabilityId::temperature),
      },
      {
          .kind = MetricRowKind::pressure,
          .label = "P",
          .unit = "hPa",
          .metric = snapshot->find_canonical(core::CapabilityId::atmospheric_pressure),
          .condition = nullptr,
          .stable_rank = 5U,
          .expected =
              expected(snapshot->expected_capabilities, core::CapabilityId::atmospheric_pressure),
      },
  }};

  for (MetricCandidate& candidate : candidates) {
    apply_condition_rank(candidate, snapshot->attention.dominant_factor);
  }
  sort_candidates(candidates);

  for (Row& row : output.metric_rows) {
    clear_row(row);
  }
  std::size_t output_index = 0U;
  for (const MetricCandidate& candidate : candidates) {
    if (!candidate.expected || output_index >= output.metric_rows.size()) {
      continue;
    }
    format_metric_row(output.metric_rows[output_index], candidate, hardware.status);
    ++output_index;
  }
  return true;
}

void Ssd1306SummaryProjector::compose(const Ssd1306SummaryContent& content,
                                      const core::MonotonicTimeMs elapsed_ms,
                                      Ssd1306TextFrame& output) noexcept {
  output = {};
  const bool action_phase = content.alternate_header && ((elapsed_ms / kHeaderDwellMs) % 2U) != 0U;
  output.rows[0] = action_phase ? content.action_header : content.overall_header;
  compose_message_row(content, elapsed_ms, output.rows[1]);
  clear_row(output.rows[2]);
  for (std::size_t index = 0U; index < content.metric_rows.size(); ++index) {
    output.rows[index + 3U] = content.metric_rows[index];
  }
}

bool Ssd1306SummaryProjector::animates(const Ssd1306SummaryContent& content) noexcept {
  return content.alternate_header ||
         std::strlen(content.message.data()) > Ssd1306TextFrame::kMaximumCharactersPerRow;
}

bool Ssd1306SummaryProjector::same_animation_identity(const Ssd1306SummaryContent& left,
                                                      const Ssd1306SummaryContent& right) noexcept {
  return left.overall_header == right.overall_header && left.action_header == right.action_header &&
         left.alternate_header == right.alternate_header &&
         std::strcmp(left.message.data(), right.message.data()) == 0;
}

}  // namespace enenra::presentation
