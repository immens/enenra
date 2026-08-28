#pragma once

/// @file
/// @brief Stable project build identity exposed to diagnostics.

#include <string_view>

namespace enenra::core {

[[nodiscard]] std::string_view project_name() noexcept;

}  // namespace enenra::core
