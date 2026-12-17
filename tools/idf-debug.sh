#!/usr/bin/env bash

set -euo pipefail

usage() {
    cat >&2 <<'EOF'
Usage: ./tools/idf-debug.sh <tag[,tag...]|all> <idf.py arguments...>

Build or flash an isolated firmware profile that compiles DEBUG diagnostics for
one or more project tags, or every project diagnostic call site. Examples:

  ./tools/idf-debug.sh scd4x build
  ./tools/idf-debug.sh scd4x,aggregator build
  ./tools/idf-debug.sh bme280_bmp280 -p <serial-port> flash monitor
  ./tools/idf-debug.sh all -p <serial-port> flash monitor

The ordinary ./tools/idf.sh build remains the resource-minimized WARN profile.
EOF
}

if [[ $# -lt 2 ]]; then
    usage
    exit 2
fi

readonly diagnostic_tags="$1"
shift

if [[ ! "${diagnostic_tags}" =~ ^[a-z][a-z0-9_]*(,[a-z][a-z0-9_]*)*$ ]]; then
    echo "Diagnostic tags must be comma-separated lowercase subsystem/driver identifiers." >&2
    exit 2
fi
if [[ ",${diagnostic_tags}," == *,all,* && "${diagnostic_tags}" != "all" ]]; then
    echo "The all diagnostic selector cannot be combined with other tags." >&2
    exit 2
fi

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
readonly diagnostic_profile="${diagnostic_tags//,/-}"
readonly diagnostic_build_directory="${project_root}/build-debug-${diagnostic_profile}"
readonly diagnostic_config="${diagnostic_build_directory}/sdkconfig"
readonly diagnostic_defaults="${project_root}/firmware/sdkconfig.debug.defaults"

exec "${project_root}/tools/idf.sh" \
    -B "${diagnostic_build_directory}" \
    -D "SDKCONFIG=${diagnostic_config}" \
    -D "SDKCONFIG_DEFAULTS=${project_root}/firmware/sdkconfig.defaults;${diagnostic_defaults}" \
    -D "ENENRA_DIAGNOSTIC_LOG_TAGS=${diagnostic_tags}" \
    "$@"
