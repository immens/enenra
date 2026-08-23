#pragma once

/// @file
/// @brief Fixed 128x64 text projection for the temporary SSD1306 output.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/core/station_model.h"

namespace enenra::presentation {

/// Eight fixed five-pixel-advance font rows bounded to the 128-pixel display width.
struct Ssd1306TextFrame {
  static constexpr std::size_t kRowCount = 8;
  static constexpr std::size_t kMaximumCharactersPerRow = 25;
  using Row = std::array<char, kMaximumCharactersPerRow + 1>;

  std::array<Row, kRowCount> rows{};

  friend constexpr bool operator==(const Ssd1306TextFrame&,
                                   const Ssd1306TextFrame&) noexcept = default;
};

/// Fixed display content retained between complete model publications.
///
/// The target adapter owns this value and may use it after the StationSnapshot that produced it has
/// expired. The bounded message is long enough for every accepted evaluator action sentence and the
/// maintained device-fault form; excess diagnostic text is safely truncated by the projector.
struct Ssd1306SummaryContent {
  static constexpr std::size_t kMetricRowCount = 5;
  static constexpr std::size_t kMaximumMessageCharacters = 96;

  Ssd1306TextFrame::Row overall_header{};
  Ssd1306TextFrame::Row action_header{};
  std::array<char, kMaximumMessageCharacters + 1> message{};
  std::array<Ssd1306TextFrame::Row, kMetricRowCount> metric_rows{};
  bool alternate_header{};

  friend constexpr bool operator==(const Ssd1306SummaryContent&,
                                   const Ssd1306SummaryContent&) noexcept = default;
};

/// Allocation-free, display-specific StationModel projection and bounded frame composition.
///
/// The projector copies no state and performs no I/O. It deliberately owns every abbreviation,
/// rounding rule, metric rank, row choice, and message clipping rule required by the temporary
/// 128x64 display; these constraints do not leak into StationModel or another presentation adapter.
/// A null snapshot has no content. compose() uses elapsed monotonic time only to alternate the
/// header and scroll an overflowing message; it does not assess or retain domain state.
class Ssd1306SummaryProjector final {
 public:
  static constexpr core::MonotonicTimeMs kHeaderDwellMs = 4'000;
  static constexpr core::MonotonicTimeMs kMarqueeStepMs = 500;
  static constexpr core::MonotonicTimeMs kMarqueeEndpointPauseMs = 1'500;

  [[nodiscard]] static bool project(const core::StationSnapshot* snapshot,
                                    Ssd1306SummaryContent& output) noexcept;
  static void compose(const Ssd1306SummaryContent& content, core::MonotonicTimeMs elapsed_ms,
                      Ssd1306TextFrame& output) noexcept;
  [[nodiscard]] static bool animates(const Ssd1306SummaryContent& content) noexcept;
  [[nodiscard]] static bool same_animation_identity(const Ssd1306SummaryContent& left,
                                                    const Ssd1306SummaryContent& right) noexcept;
};

}  // namespace enenra::presentation
