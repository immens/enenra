#pragma once

/// @file
/// @brief Compatibility alias for the shared allocation-free JSON writer.

#include "enenra/json/json.h"

namespace enenra::web::detail {

using JsonWriter = json::Writer;

}  // namespace enenra::web::detail
