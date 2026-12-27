#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
readonly firmware_root="${project_root}/firmware"
readonly build_directory="${firmware_root}/build"
readonly ordinary_config="${firmware_root}/sdkconfig"

assert_diagnostic_baud() {
    local config="$1"
    local symbol
    for symbol in CONFIG_ESP_CONSOLE_UART_BAUDRATE CONFIG_ESPTOOLPY_MONITOR_BAUD; do
        if ! rg -q "^${symbol}=576000$" "${config}"; then
            echo "${config} does not fix ${symbol} at 576000." >&2
            exit 1
        fi
    done
}

assert_main_task_stack() {
    local config="$1"
    if ! rg -q '^CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192$' "${config}"; then
        echo "${config} does not retain the measured 8192-byte station/main-task stack." >&2
        exit 1
    fi
}

assert_task_placement() {
    local config="$1"
    local required
    for required in \
        CONFIG_FREERTOS_NUMBER_OF_CORES=2 \
        CONFIG_ESP_MAIN_TASK_AFFINITY_CPU1=y \
        CONFIG_ESP_MAIN_TASK_AFFINITY=0x1 \
        CONFIG_ESP_WIFI_TASK_PINNED_TO_CORE_0=y \
        CONFIG_LWIP_TCPIP_TASK_AFFINITY_CPU0=y \
        CONFIG_LWIP_TCPIP_TASK_AFFINITY=0x0 \
        CONFIG_LWIP_TCPIP_TASK_PRIO=18 \
        CONFIG_MQTT_TASK_CORE_SELECTION_ENABLED=y \
        CONFIG_MQTT_USE_CORE_0=y \
        CONFIG_ESP_TIMER_TASK_AFFINITY_CPU0=y \
        CONFIG_MDNS_TASK_AFFINITY_CPU0=y; do
        if ! rg -q "^${required}$" "${config}"; then
            echo "${config} does not retain the DEC-175 task layout: ${required}." >&2
            exit 1
        fi
    done
}

assert_partition_profile() {
    local config="$1"
    if ! rg -q '^CONFIG_PARTITION_TABLE_CUSTOM=y$' "${config}" ||
        ! rg -q '^CONFIG_PARTITION_TABLE_FILENAME="partitions.csv"$' "${config}"; then
        echo "${config} does not select the maintained custom partition table." >&2
        exit 1
    fi
}

assert_factory_reset_profile() {
    local config="$1"
    local required

    for required in \
        CONFIG_BOOTLOADER_FACTORY_RESET=y \
        CONFIG_BOOTLOADER_NUM_PIN_FACTORY_RESET=8 \
        CONFIG_BOOTLOADER_FACTORY_RESET_PIN_LOW=y \
        'CONFIG_BOOTLOADER_DATA_FACTORY_RESET="enenra_data"' \
        CONFIG_BOOTLOADER_HOLD_TIME_GPIO=3; do
        if ! rg -q "^${required}$" "${config}"; then
            echo "${config} does not retain the GPIO8 active-low project-data reset (${required})." >&2
            exit 1
        fi
    done
    if rg -q '^CONFIG_BOOTLOADER_FACTORY_RESET_PIN_HIGH=y$' "${config}" ||
        rg -q '^CONFIG_BOOTLOADER_OTA_DATA_ERASE=y$' "${config}"; then
        echo "${config} enables an incompatible factory-reset level or OTA-data erase." >&2
        exit 1
    fi
}

assert_ordinary_log_profile() {
    local config="$1"
    local required

    for required in \
        CONFIG_BOOTLOADER_LOG_LEVEL_WARN=y \
        CONFIG_BOOTLOADER_LOG_LEVEL=2 \
        CONFIG_LOG_DEFAULT_LEVEL_WARN=y \
        CONFIG_LOG_DEFAULT_LEVEL=2 \
        CONFIG_LOG_MAXIMUM_EQUALS_DEFAULT=y \
        CONFIG_LOG_MAXIMUM_LEVEL=2 \
        CONFIG_LOG_TAG_LEVEL_IMPL_NONE=y; do
        if ! rg -q "^${required}$" "${config}"; then
            echo "${config} does not retain the ordinary WARN-only logging profile (${required})." >&2
            exit 1
        fi
    done
    if rg -q '^CONFIG_LOG_DYNAMIC_LEVEL_CONTROL=y$' "${config}"; then
        echo "${config} unexpectedly enables runtime log-level storage in the ordinary profile." >&2
        exit 1
    fi
}

if rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${ordinary_config}"; then
    echo "The ordinary development profile unexpectedly enables HMAC protection." >&2
    exit 1
fi
assert_diagnostic_baud "${ordinary_config}"
assert_main_task_stack "${ordinary_config}"
assert_task_placement "${ordinary_config}"
assert_partition_profile "${ordinary_config}"
assert_factory_reset_profile "${ordinary_config}"
assert_ordinary_log_profile "${ordinary_config}"
python3 "${project_root}/tools/check-driver-integration.py" --config "${ordinary_config}" \
    --compile-commands "${build_directory}/compile_commands.json" "$@"
