#!/usr/bin/env bash

set -euo pipefail

readonly expected_idf_version="ESP-IDF v6.0.2"
readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
idf_command=()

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

idf_arguments=("$@")
generator_is_explicit=false
project_directory_is_explicit=false
for argument in "$@"; do
    case "${argument}" in
        -G | --generator | --generator=*)
            generator_is_explicit=true
            ;;
        -C | --project-dir | --project-dir=*)
            project_directory_is_explicit=true
            ;;
    esac
done

if [[ "${generator_is_explicit}" == false ]]; then
    idf_arguments=(-G Ninja "${idf_arguments[@]}")
fi
if [[ "${project_directory_is_explicit}" == false ]]; then
    idf_arguments=(-C "${firmware_root}" "${idf_arguments[@]}")
fi

exec "${idf_command[@]}" "${idf_arguments[@]}"
