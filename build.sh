#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
arm=${ARM_TOOLCHAIN_BIN:-.tools/arm-gnu-toolchain-14.3.rel1-x86_64-arm-none-eabi/bin}
mkdir -p build
"$arm/arm-none-eabi-gcc" -mcpu=cortex-m3 -mthumb -std=c11 -Os -g3 \
    -Wall -Wextra -Werror -ffreestanding -ffunction-sections -fdata-sections \
    -nostdlib -Wl,--gc-sections,--build-id=none,-z,noexecstack,-Map=build/smoke.map \
    -T src/stm32f103rc.ld src/startup.S src/stm32f103.c src/dds.c -o build/smoke.elf
"$arm/arm-none-eabi-objcopy" -O binary build/smoke.elf build/smoke.bin
"$arm/arm-none-eabi-size" build/smoke.elf
