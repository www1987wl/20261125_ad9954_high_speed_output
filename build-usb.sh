#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
arm=$(realpath -e "${ARM_TOOLCHAIN_BIN:-.tools/arm-gnu-toolchain-14.3.rel1-x86_64-arm-none-eabi/bin}")
commit=a3977e14519e4cff8d1feb96445655465797908b
library="$PWD/.tools/libopencm3-$commit"
mkdir -p .tools build
if [[ ! -d "$library" ]]; then
    stage=$(mktemp -d .tools/usb.XXXXXXXX)
    trap 'rm -rf -- "$stage"' EXIT
    archive="$stage/libopencm3.tar.gz"
    curl -fL --retry 2 -o "$archive" "https://codeload.github.com/libopencm3/libopencm3/tar.gz/$commit"
    printf '%s  %s\n' 7d9c78b85f0896cbf72b03dab49c027e7a0d6770813dae9cb86fcd9dca9560ec "$archive" | sha256sum -c -
    tar -xzf "$archive" -C "$stage"
    mv -T -- "$stage/libopencm3-$commit" "$library"
fi
make_tool=make
if [[ -x .tools/make ]]; then
    make_tool="$PWD/.tools/make"
fi
PATH="$arm:$PATH" "${MAKE:-$make_tool}" -C "$library" TARGETS=stm32/f1
"$arm/arm-none-eabi-gcc" -mcpu=cortex-m3 -mthumb -DSTM32F1 -std=c11 -Os -g3 \
    -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
    -I "$library/include" -L "$library/lib" -T src/usb_smoke.ld \
    -nostartfiles --specs=nosys.specs -Wl,--gc-sections,-Map=build/usb-smoke.map \
    src/usb_smoke.c -lopencm3_stm32f1 -o build/usb-smoke.elf
"$arm/arm-none-eabi-objcopy" -O binary build/usb-smoke.elf build/usb-smoke.bin
"$arm/arm-none-eabi-size" build/usb-smoke.elf
