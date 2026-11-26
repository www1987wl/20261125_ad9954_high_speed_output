#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
root=$PWD
host=$(realpath -- "${STLINK_ROOT:-.tools/stlink/usr}")
case "${1:-}" in
    st-info|st-flash) tool=$1; shift ;;
    *) echo "Usage: $0 st-info|st-flash [args...]" >&2; exit 2 ;;
esac
mkdir -p build
# Ubuntu's package opens its chip database under /usr/share/stlink.
exec bwrap --die-with-parent --ro-bind / / --proc /proc \
    --dev-bind /dev/bus/usb /dev/bus/usb --tmpfs /usr/share \
    --ro-bind "$host/share/stlink" /usr/share/stlink \
    --bind "$root/build" "$root/build" --chdir "$root" \
    --setenv LD_LIBRARY_PATH "$host/lib/x86_64-linux-gnu" "$host/bin/$tool" "$@"
