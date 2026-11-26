#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
arm=${ARM_TOOLCHAIN_BIN:-.tools/arm-gnu-toolchain-14.3.rel1-x86_64-arm-none-eabi/bin}
case "${1:-tone}" in
    tone) app=src/tone_smoke.c; output=smoke ;;
    bench) app=src/bench.c; output=bench ;;
    *) echo "Usage: $0 [tone|bench]" >&2; exit 2 ;;
esac
mkdir -p build
"$arm/arm-none-eabi-gcc" -mcpu=cortex-m3 -mthumb -std=c11 -Os -g3 \
    -Wall -Wextra -Werror -ffreestanding -ffunction-sections -fdata-sections \
    -nostdlib -Wl,--gc-sections,--build-id=none,-z,noexecstack,-Map=build/"$output".map \
    -T src/stm32f103rc.ld src/startup.S src/stm32f103.c src/dds.c "$app" -o "build/$output.elf"
"$arm/arm-none-eabi-objcopy" -O binary "build/$output.elf" "build/$output.bin"
"$arm/arm-none-eabi-size" "build/$output.elf"
