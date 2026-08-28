#pragma once

/// @file
/// @brief Bounded JSON projection of the volatile significant-event ring.

#include <cstddef>

#include "enenra/core/significant_events.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

/// Short externally synchronized access to the station-owned event ring.
/// Callbacks shall acquire a target lock only for the copy and release it before returning.
struct SignificantEventReader {
  void* context{};
  bool (*snapshot)(void* context, core::SignificantEventRingSnapshot& output) noexcept {};
  core::SignificantEventRingStatus (*read)(void* context,
                                           const core::SignificantEventRingSnapshot& snapshot,
                                           std::size_t offset,
                                           core::SignificantEvent& output) noexcept {};
};

/// Streams the oldest-to-newest event view captured at the beginning of the response.
[[nodiscard]] WebStatusApiStatus stream_significant_events_json(
    const SignificantEventReader& reader, JsonChunkSink sink) noexcept;

}  // namespace enenra::web
