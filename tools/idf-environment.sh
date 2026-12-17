#!/usr/bin/env bash

# Sourced by the build and quality tools. The component manifest owns the exact SDK pin.
enenra_sdk_version="$(sed -nE '/^  idf:$/ { n; s/^    version: "==([0-9]+\.[0-9]+\.[0-9]+)"$/\1/p; }' \
    "${project_root}/firmware/main/idf_component.yml")"
if [[ ! "${enenra_sdk_version}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Expected one exact ESP-IDF release in firmware/main/idf_component.yml." >&2
    exit 1
fi
readonly enenra_sdk_version
readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v${enenra_sdk_version}.sh"

activate_pinned_idf() {
    local activation_environment idf_tool_path="" key value
    activation_environment="$("${eim_activation}" -e)" || return
    while IFS='=' read -r key value; do
        case "${key}" in
            PATH) idf_tool_path="${value}" ;;
            SYSTEM_PATH) ;;
            [A-Z0-9_]*) export "${key}=${value}" ;;
        esac
    done <<< "${activation_environment}"
    export PATH="${IDF_PATH}/tools:${idf_tool_path:+${idf_tool_path}:}${PATH}"
}
