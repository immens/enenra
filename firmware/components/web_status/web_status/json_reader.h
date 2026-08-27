#pragma once

/// @file
/// @brief Compatibility aliases for the shared allocation-free JSON reader.

#include "enenra/json/json.h"

namespace enenra::web::detail {

using JsonReadStatus = json::ReadStatus;
using JsonReader = json::Reader;

}  // namespace enenra::web::detail
