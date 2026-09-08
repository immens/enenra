#pragma once

/// @file
/// @brief Target-only LVGL memory placement overrides.

// LVGL's built-in allocator owns one fixed large zero-initialized pool. Keep that cold backing
// store in the ESP-IDF external-BSS linker region without pre-including esp_attr.h into every
// third-party translation unit.
#define LV_ATTRIBUTE_LARGE_RAM_ARRAY __attribute__((section(".ext_ram.bss.lvgl")))
