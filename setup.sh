#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if [[ $(uname -sm) != 'Linux x86_64' ]]; then
    echo 'Use ARM_TOOLCHAIN_BIN with an Arm GNU Toolchain for this host.' >&2
    exit 1
fi

arm=arm-gnu-toolchain-14.3.rel1-x86_64-arm-none-eabi
mkdir -p .tools
if [[ ! -x .tools/$arm/bin/arm-none-eabi-gcc ]]; then
    stage=$(mktemp -d .tools/install.XXXXXXXX)
    trap 'rm -rf -- "$stage"' EXIT
    archive="$stage/$arm.tar.xz"
    if [[ -n ${ARM_TOOLCHAIN_ARCHIVE:-} ]]; then
        cp -- "$ARM_TOOLCHAIN_ARCHIVE" "$archive"
    else
        curl -fL --retry 2 -o "$archive" \
            "https://developer.arm.com/-/media/Files/downloads/gnu/14.3.rel1/binrel/$arm.tar.xz"
    fi
    printf '%s  %s\n' 8f6903f8ceb084d9227b9ef991490413014d991874a1e34074443c2a72b14dbd "$archive" | sha256sum -c -
    tar -xJf "$archive" -C "$stage"
    mv -T -- "$stage/$arm" ".tools/$arm"
fi
".tools/$arm/bin/arm-none-eabi-gcc" --version
