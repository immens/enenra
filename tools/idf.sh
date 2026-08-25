#!/usr/bin/env bash

set -euo pipefail

readonly expected_idf_version="ESP-IDF v6.0.2"
readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
idf_command=()
stream_output=false
idf_log=""
preserve_idf_log=false

if command -v idf.py >/dev/null 2>&1; then
    idf_command=(idf.py)
elif [[ -n "${IDF_PATH:-}" && -n "${IDF_PYTHON_ENV_PATH:-}" ]]; then
    idf_command=("${IDF_PYTHON_ENV_PATH}/bin/python" "${IDF_PATH}/tools/idf.py")
else
    readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.2.sh"
    if [[ ! -f "${eim_activation}" ]]; then
        echo "ESP-IDF v6.0.2 is not active and the default EIM installation was not found." >&2
        echo "Install it as documented in README.md or activate an existing v6.0.2 environment." >&2
        exit 1
    fi

    idf_tool_path=""
    while IFS='=' read -r key value; do
        case "${key}" in
            PATH)
                idf_tool_path="${value}"
                ;;
            SYSTEM_PATH)
                ;;
            [A-Z0-9_]*)
                export "${key}=${value}"
                ;;
        esac
    done < <("${eim_activation}" -e)

    export PATH="${IDF_PATH}/tools:${idf_tool_path}:${PATH}"
    idf_command=("${IDF_PYTHON_ENV_PATH}/bin/python" "${IDF_PATH}/tools/idf.py")
fi

actual_idf_version="$("${idf_command[@]}" --version 2>&1)"
if [[ "${actual_idf_version}" != "${expected_idf_version}" ]]; then
    echo "Expected ${expected_idf_version}, found ${actual_idf_version}." >&2
    exit 1
fi

idf_arguments=()
generator_is_explicit=false
project_directory_is_explicit=false
for argument in "$@"; do
    case "${argument}" in
        --verbose)
            stream_output=true
            ;;
        -G | --generator | --generator=*)
            generator_is_explicit=true
            idf_arguments+=("${argument}")
            ;;
        -C | --project-dir | --project-dir=*)
            project_directory_is_explicit=true
            idf_arguments+=("${argument}")
            ;;
        -h | --help | --version | monitor | menuconfig | gdb | gdbgui | openocd)
            stream_output=true
            idf_arguments+=("${argument}")
            ;;
        *)
            idf_arguments+=("${argument}")
            ;;
    esac
done

if [[ "${generator_is_explicit}" == false ]]; then
    idf_arguments=(-G Ninja "${idf_arguments[@]}")
fi
if [[ "${project_directory_is_explicit}" == false ]]; then
    idf_arguments=(-C "${firmware_root}" "${idf_arguments[@]}")
fi

if [[ "${stream_output}" == true ]]; then
    exec "${idf_command[@]}" "${idf_arguments[@]}"
fi

cleanup() {
    if [[ -n "${idf_log}" && "${preserve_idf_log}" == false ]]; then
        rm -f -- "${idf_log}"
    fi
}
trap cleanup EXIT

idf_log="$(mktemp "${TMPDIR:-/tmp}/enenra-idf.XXXXXX")"
{
    printf 'command:'
    printf ' %q' "${idf_command[@]}" "${idf_arguments[@]}"
    printf '\n\n'
} > "${idf_log}"

if "${idf_command[@]}" "${idf_arguments[@]}" >> "${idf_log}" 2>&1; then
    :
else
    status=$?
    echo "ESP-IDF command failed (${status})." >&2
    echo "--- Last 120 lines ---" >&2
    tail -n 120 "${idf_log}" >&2
    echo "--- Complete log: ${idf_log} ---" >&2
    preserve_idf_log=true
    exit "${status}"
fi

contains_build=false
for argument in "${idf_arguments[@]}"; do
    if [[ "${argument}" == build || "${argument}" == all ]]; then
        contains_build=true
        break
    fi
done
if [[ "${contains_build}" == true && -f "${firmware_root}/build/enenra.bin" ]]; then
    image_size="$(wc -c < "${firmware_root}/build/enenra.bin" | tr -d ' ')"
    echo "ESP-IDF command passed (build, enenra.bin ${image_size} B)."
else
    echo "ESP-IDF command passed."
fi
