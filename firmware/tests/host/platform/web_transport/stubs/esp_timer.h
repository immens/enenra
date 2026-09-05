#pragma once
/// @file
/// @brief Deterministic monotonic clock seam for target HTTP transport tests.
#include <cstdint>
std::int64_t esp_timer_get_time();
