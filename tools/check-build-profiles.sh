#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
readonly firmware_root="${project_root}/firmware"
readonly mode="${1:-auto}"
readonly default_build_directory="${project_root}/build-profile-default"
readonly default_config="${default_build_directory}/sdkconfig"
readonly no_sensors_build_directory="${project_root}/build-profile-no-sensors"
readonly no_sensors_config="${no_sensors_build_directory}/sdkconfig"
readonly default_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/sdkconfig.ordinary.defaults"
readonly no_sensors_defaults="${default_defaults};${firmware_root}/profiles/no-sensors.sdkconfig.defaults"
readonly ordinary="${firmware_root}/build"
readonly stamp="${no_sensors_build_directory}/.enenra-profile-contract.sha256"

usage() {
    cat <<'EOF'
Usage: ./tools/check-build-profiles.sh [auto|built|measure]

  auto     Refresh changed profile evidence, reusing a matching ordinary build.
  built    Same as auto after check.sh has already built the ordinary image.
  measure  Force clean paired profile builds and exact component/file resource attribution.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    auto | built | measure) ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

ordinary_matches() {
    python3 "${project_root}/tools/profile-fingerprint.py" --match "${ordinary}" "${default_build_directory}"
}

profile_cache_valid() {
    [[ -f "${stamp}" && -f "${default_config}" && -f "${no_sensors_config}" ]] || return 1
    [[ "$(<"${stamp}")" == "${profile_fingerprint} ${enabled_build}" ]] || return 1
    local dir
    for dir in "${enabled_build}" "${no_sensors_build_directory}"; do
        [[ -f "${dir}/build.ninja" && -f "${dir}/enenra.map" && -f "${dir}/enenra.bin" ]] || return 1
    done
}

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

assert_profile_contract() {
    if rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${default_config}"; then
        echo "The ordinary development profile unexpectedly enables HMAC protection." >&2
        exit 1
    fi
    local config
    for config in "${default_config}" "${no_sensors_config}"; do
        assert_diagnostic_baud "${config}"
        assert_main_task_stack "${config}"
        assert_task_placement "${config}"
        assert_partition_profile "${config}"
        assert_factory_reset_profile "${config}"
        assert_ordinary_log_profile "${config}"
    done

    python3 "${project_root}/tools/check-driver-integration.py" \
        --default-config "${default_config}" \
        --no-sensors-config "${no_sensors_config}" \
        --default-build-ninja "${enabled_build}/build.ninja" \
        --no-sensors-build-ninja "${no_sensors_build_directory}/build.ninja"
}

configure_profile() {
    local dir="$1" defaults="$2"
    if [[ "${mode}" == measure && -f "${dir}/CMakeCache.txt" ]]; then
        "${project_root}/tools/idf.sh" -B "${dir}" fullclean
    fi
    rm -f -- "${dir}/sdkconfig" "${dir}/sdkconfig.old"
    "${project_root}/tools/idf.sh" -B "${dir}" -D "SDKCONFIG=${dir}/sdkconfig" \
        -D "SDKCONFIG_DEFAULTS=${defaults}" reconfigure
}

report_profile_size() {
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" size-components \
        --format json2 \
        --diff "${no_sensors_build_directory}/enenra.map" \
        --output-file "${components_report}"
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" size-files \
        --format json2 \
        --diff "${no_sensors_build_directory}/enenra.map" \
        --output-file "${files_report}"
    python3 "${project_root}/tools/report-size.py" \
        --enabled-bin "${default_build_directory}/enenra.bin" \
        --disabled-bin "${no_sensors_build_directory}/enenra.bin" \
        --build-directory "${default_build_directory}" \
        --components "${components_report}" \
        --files "${files_report}"
}

profile_fingerprint="$(python3 "${project_root}/tools/profile-fingerprint.py" \
    firmware/sdkconfig.debug.defaults \
    firmware/main/station/sensor_station.cpp \
    firmware/main/station/station_profile.h \
    tools/check-build-profiles.sh \
    tools/check-driver-integration.py)"
readonly profile_fingerprint
enabled_build="${default_build_directory}"
if [[ "${mode}" != measure ]] && ordinary_matches; then
    enabled_build="${ordinary}"
fi
if [[ "${mode}" != measure ]] && profile_cache_valid; then
    # The stamp covers profile composition. Ninja owns source and header freshness.
    if [[ "${mode}" != built || "${enabled_build}" != "${ordinary}" ]]; then
        "${project_root}/tools/idf.sh" -B "${enabled_build}" build
    fi
    "${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build
    assert_profile_contract
    echo "Validated driver exclusion with the existing profile configuration."
    exit 0
fi

rm -f -- "${stamp}"
configure_profile "${default_build_directory}" "${default_defaults}"
if [[ "${mode}" == auto ]] && ordinary_matches; then
    "${project_root}/tools/idf.sh" build
fi
if [[ "${mode}" != measure ]] && ordinary_matches && [[ -f "${ordinary}/enenra.bin" ]]; then
    enabled_build="${ordinary}"
    echo "Using the matching ordinary image for driver inclusion."
else
    enabled_build="${default_build_directory}"
    "${project_root}/tools/idf.sh" -B "${enabled_build}" build
fi
configure_profile "${no_sensors_build_directory}" "${no_sensors_defaults}"
"${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build
assert_profile_contract
if [[ "${mode}" == measure ]]; then
    readonly components_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-components.XXXXXX")"
    readonly files_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-files.XXXXXX")"

    cleanup() {
        rm -f -- "${components_report}" "${files_report}"
    }
    trap cleanup EXIT

    report_profile_size
fi
printf '%s\n' "${profile_fingerprint} ${enabled_build}" > "${stamp}"
echo "Driver build-profile checks passed (${mode})."
