#pragma once

/// @file
/// @brief Fixed 128x64 local captive-bootstrap projection.

#include "enenra/network/network_runtime.h"
#include "enenra/presentation/ssd1306_summary.h"

namespace enenra::presentation {

/// Allocation-free local-only captive-bootstrap projection.
///
/// The resulting frame contains the current volatile AP passphrase and therefore may exist only in
/// the local display adapter while the supplied network snapshot is applicable. An
/// absent/non-applicable snapshot clears the complete output frame.
class Ssd1306BootstrapProjector final {
 public:
  [[nodiscard]] static bool project(const network::NetworkBootstrapPresentationSnapshot* snapshot,
                                    Ssd1306TextFrame& output) noexcept;
};

}  // namespace enenra::presentation
