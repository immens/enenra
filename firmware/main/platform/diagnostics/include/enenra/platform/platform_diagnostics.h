#pragma once

/// @file
/// @brief ESP-IDF platform-diagnostics capture behind project-owned value types.

#include <cstdint>

#include "enenra/core/platform_diagnostics.h"

namespace enenra::platform {

/// Reads the calling task's core, runtime affinity, and effective priority; no task-list scan.
[[nodiscard]] core::TaskExecutionSnapshot capture_current_task_execution() noexcept;

/// Captures the calling task's lifetime stack high-water mark.
[[nodiscard]] bool capture_current_task_stack(std::uint32_t current_task_stack_total_bytes,
                                              core::TaskStackSnapshot& output) noexcept;

/// Captures heap pools and the calling task's lifetime stack high-water mark.
/// `current_task_stack_total_bytes` is the configured stack size of the caller.
[[nodiscard]] bool capture_platform_resources(std::uint32_t current_task_stack_total_bytes,
                                              core::PlatformResourceSnapshot& output) noexcept;

/// Captures one complete secret-free snapshot. The function performs no allocation or blocking I/O.
[[nodiscard]] bool capture_platform_diagnostics(std::uint32_t current_task_stack_total_bytes,
                                                core::PlatformDiagnosticsSnapshot& output) noexcept;

}  // namespace enenra::platform
