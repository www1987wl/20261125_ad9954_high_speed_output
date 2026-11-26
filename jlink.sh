#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 1 ]]; then
    echo "Usage: $0 <commander-script>" >&2
    exit 2
fi
commands=$(realpath -e -- "$1")
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
commander=${JLINK_EXE:-"$PWD/.tools/jlink/JLinkExe"}
exec timeout 60s "$commander" -Device STM32F103RC -If SWD -Speed 1000 \
    -NoGui 1 -AutoConnect 1 -ExitOnError 1 -CommandFile "$commands"
