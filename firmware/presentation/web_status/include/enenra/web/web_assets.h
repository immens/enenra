#pragma once

/// @file
/// @brief Build-generated compressed Web asset view.

#include <cstdint>
#include <span>
#include <string_view>

namespace enenra::web {

struct EmbeddedWebAsset {
  std::string_view route;
  const char* content_type;
  const char* content_encoding;
  std::span<const std::uint8_t> body;
};

/// Returns assets generated from firmware/web sources during the target build.
[[nodiscard]] std::span<const EmbeddedWebAsset> embedded_web_assets() noexcept;

}  // namespace enenra::web
