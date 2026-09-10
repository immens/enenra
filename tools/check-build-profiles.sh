#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly mode="${1:-auto}"
readonly default_build_directory="${project_root}/build-profile-default"
readonly default_config="${default_build_directory}/sdkconfig"
readonly no_sensors_build_directory="${project_root}/build-profile-no-sensors"
readonly no_sensors_config="${no_sensors_build_directory}/sdkconfig"
readonly default_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/sdkconfig.ordinary.defaults"
readonly no_sensors_defaults="${default_defaults};${firmware_root}/profiles/no-sensors.sdkconfig.defaults"
readonly profile_stamp_name=".enenra-profile-contract.sha256"

usage() {
    cat <<'EOF'
Usage: ./tools/check-build-profiles.sh [auto|measure]

  auto     Reconfigure and incrementally rebuild both profiles only when profile-sensitive inputs changed.
           Otherwise reuse validated exclusion evidence without building another target.
  measure  Force clean paired profile builds and exact component/file resource attribution.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    auto | measure) ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

readonly components_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-components.XXXXXX")"
readonly files_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-files.XXXXXX")"

cleanup() {
    rm -f -- "${components_report}" "${files_report}"
}
trap cleanup EXIT

compute_profile_fingerprint() {
    local file
    local idf_version
    local -a inputs=()

    for file in \
        "${firmware_root}/CMakeLists.txt" \
        "${firmware_root}/sdkconfig.defaults" \
        "${firmware_root}/sdkconfig.ordinary.defaults" \
        "${firmware_root}/sdkconfig.debug.defaults" \
        "${firmware_root}/partitions.csv" \
        "${firmware_root}/main/station/sensor_station.cpp" \
        "${firmware_root}/main/station/station_profile.h" \
        "${project_root}/tools/check-build-profiles.sh" \
        "${project_root}/tools/check-driver-integration.py" \
        "${project_root}/tools/idf.sh"; do
        if [[ -f "${file}" ]]; then
            inputs+=("${file}")
        fi
    done

    while IFS= read -r file; do
        inputs+=("${file}")
    done < <(
        find "${firmware_root}/core" "${firmware_root}/shared" "${firmware_root}/services" \
            "${firmware_root}/presentation" "${firmware_root}/drivers" "${firmware_root}/main" \
            "${firmware_root}/profiles" -type f \
            \( -name 'CMakeLists.txt' -o -name 'Kconfig*' -o -name '*.cmake' \
            -o -name '*.sdkconfig.defaults' \) -print | sort
    )

    idf_version="$("${project_root}/tools/idf.sh" --version)"
    python3 - "${project_root}" "${idf_version}" "${inputs[@]}" <<'PY'
import hashlib
from pathlib import Path
import sys

project_root = Path(sys.argv[1])
idf_version = sys.argv[2]
inputs = (Path(value) for value in sys.argv[3:])
manifest = hashlib.sha256()
manifest.update(b"idf-version\n")
manifest.update(idf_version.encode("utf-8"))
manifest.update(b"\nprofile-inputs\n")
for path in inputs:
    relative = path.relative_to(project_root).as_posix()
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    manifest.update(f"{relative} {digest}\n".encode("utf-8"))
print(manifest.hexdigest())
PY
}

profile_cache_valid() {
    local build_directory
    local recorded_fingerprint
    local required

    for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
        if [[ ! -f "${build_directory}/${profile_stamp_name}" ]]; then
            return 1
        fi
        IFS= read -r recorded_fingerprint < "${build_directory}/${profile_stamp_name}"
        if [[ "${recorded_fingerprint}" != "${profile_fingerprint}" ]]; then
            return 1
        fi
        for required in sdkconfig build.ninja enenra.map enenra.bin; do
            if [[ ! -f "${build_directory}/${required}" ]]; then
                return 1
            fi
        done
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
    if rg -q '^CONFIG_ENENRA_OUTPUT_SSD1306=y$' "${default_config}"; then
        echo "The default profile unexpectedly enables the temporary SSD1306 output." >&2
        exit 1
    fi
    if ! rg -q '^CONFIG_ENENRA_RGB_BRIGHTNESS_LEVEL=3$' "${default_config}"; then
        echo "The default profile did not retain the accepted bright RGB bench level." >&2
        exit 1
    fi
    if ! rg -q '^CONFIG_ENENRA_OUTPUT_SSD1306=y$' "${no_sensors_config}"; then
        echo "The inverse no-sensors profile did not enable the default-disabled SSD1306 output." >&2
        exit 1
    fi
    if rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${default_config}"; then
        echo "The ordinary development profile unexpectedly enables HMAC protection." >&2
        exit 1
    fi
    assert_diagnostic_baud "${default_config}"
    assert_diagnostic_baud "${no_sensors_config}"
    assert_main_task_stack "${default_config}"
    assert_main_task_stack "${no_sensors_config}"
    assert_task_placement "${default_config}"
    assert_task_placement "${no_sensors_config}"
    assert_partition_profile "${default_config}"
    assert_partition_profile "${no_sensors_config}"
    assert_factory_reset_profile "${default_config}"
    assert_factory_reset_profile "${no_sensors_config}"
    assert_ordinary_log_profile "${default_config}"
    assert_ordinary_log_profile "${no_sensors_config}"

    if rg -q 'presentation/ssd1306_summary/ssd1306_summary/ssd1306_summary\.cpp|platform/ssd1306_u8g2\.cpp' \
        "${default_build_directory}/build.ninja" ||
        rg -q 'u8g2_[A-Za-z0-9_]+' "${default_build_directory}/enenra.map"; then
        echo "The ordinary target still contains the default-disabled SSD1306 output." >&2
        exit 1
    fi
    if ! rg -q 'presentation/ssd1306_summary/ssd1306_summary/ssd1306_summary\.cpp' \
        "${no_sensors_build_directory}/build.ninja" ||
        ! rg -q 'platform/ssd1306_u8g2\.cpp' "${no_sensors_build_directory}/build.ninja" ||
        ! rg -q 'u8g2_[A-Za-z0-9_]+' "${no_sensors_build_directory}/enenra.map"; then
        echo "The inverse no-sensors target does not compile and link the enabled SSD1306 output." >&2
        exit 1
    fi

    python3 "${project_root}/tools/check-driver-integration.py" \
        --default-config "${default_config}" \
        --no-sensors-config "${no_sensors_config}" \
        --default-build-ninja "${default_build_directory}/build.ninja" \
        --no-sensors-build-ninja "${no_sensors_build_directory}/build.ninja"
}

build_profiles() {
    local clean_first="$1"
    local build_directory

    for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
        if [[ "${clean_first}" == true && -f "${build_directory}/CMakeCache.txt" ]]; then
            "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
        fi
        rm -f -- "${build_directory}/sdkconfig" "${build_directory}/sdkconfig.old" \
            "${build_directory}/${profile_stamp_name}"
    done

    "${project_root}/tools/idf.sh" -B "${default_build_directory}" \
        -D "SDKCONFIG=${default_config}" \
        -D "SDKCONFIG_DEFAULTS=${default_defaults}" \
        reconfigure
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" build

    "${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" \
        -D "SDKCONFIG=${no_sensors_config}" \
        -D "SDKCONFIG_DEFAULTS=${no_sensors_defaults}" \
        reconfigure
    "${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build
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

readonly profile_fingerprint="$(compute_profile_fingerprint)"
fresh_profiles=false

if [[ "${mode}" == "measure" ]] || ! profile_cache_valid; then
    fresh_profiles=true
    if [[ "${mode}" == "measure" ]]; then
        echo "Exact measurement requested; clean-building both profiles."
        build_profiles true
    else
        echo "Profile-sensitive inputs changed; rebuilding both profiles incrementally."
        build_profiles false
    fi
else
    echo "Profile contract unchanged; reusing validated target-profile evidence."
fi

assert_profile_contract

if [[ "${fresh_profiles}" == true ]]; then
    report_profile_size
    printf '%s\n' "${profile_fingerprint}" > "${default_build_directory}/${profile_stamp_name}"
    printf '%s\n' "${profile_fingerprint}" > "${no_sensors_build_directory}/${profile_stamp_name}"
else
    echo "Paired resource attribution reused; run './tools/check-build-profiles.sh measure' to refresh it."
fi

echo "Driver/OLED build-profile checks passed (${mode})."
