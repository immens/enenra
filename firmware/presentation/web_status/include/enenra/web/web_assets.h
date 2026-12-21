#pragma once

/// @file
/// @brief Build-generated compressed Web asset view.

#include <cstddef>
#include <cstdint>
#include <span>

namespace enenra::web {

inline constexpr std::size_t kWebAssetCount = 5U;

struct EmbeddedWebAsset {
  const char* route;
  const char* content_type;
  const char* etag;  ///< Only the HTML entry point needs revalidation.
  std::span<const std::uint8_t> body;
};

/// Returns assets generated from firmware/web sources during the target build.
[[nodiscard]] std::span<const EmbeddedWebAsset, kWebAssetCount> embedded_web_assets() noexcept;

}  // namespace enenra::web
