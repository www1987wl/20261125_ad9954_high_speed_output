# AD9954 high-speed output bring-up

This smoke firmware targets the STM32F103RC controller in the KV-AD9954 reference design. It resets the DDS, configures its 20 MHz reference and 20× PLL, and alternates nominal 1 MHz and 2 MHz tones every two seconds. The STM32 reads the AD9954 frequency tuning word back over SDO after each update. Connecting an instrument to the module's existing analog output lets you confirm that the output follows both settings.

## Build and run the host tests

On Linux x86-64, install the pinned Arm GNU toolchain into the checkout and build:

```sh
./setup.sh
./build.sh
./test.sh
sha256sum build/smoke.bin
```

`setup.sh` checks the Arm GNU Toolchain 14.3.Rel1 archive against its pinned SHA-256. Set `ARM_TOOLCHAIN_ARCHIVE` to reuse a downloaded archive. You can also set `ARM_TOOLCHAIN_BIN` to the `bin` directory of an existing compatible toolchain. The host test requires a C compiler (`CC`, default `cc`) and Python 3. To reuse a local compiler, set `CC` or link it as `.tools/host-cc`. Build outputs include `build/smoke.elf`, `build/smoke.bin`, and `build/smoke.map`.

## Flash and verify on the bench

Check the controller's chip marking and the DDS reference oscillator first. This GPIO mapping assumes the vendor reference controller and a shared ground. An alternative controller needs its own pin mapping and flash setup.

| Signal | STM32F103RC |
| --- | --- |
| CS, SCLK, SDIO | PA3, PA4, PA5 |
| RESET, I/O UPDATE, SDO | PA6, PA7, PA8 |
| PS1, PS0 | PA2, PB10 |
| PWRDWNCTL, IOSYNC, OSK | PB0, PB1, PC0 |

The following SWD commands assume one accessible ST-LINK connected to the powered STM32F103RC. The controller's on-chip ROM bootloader also supports USART1 using a 3.3 V serial adapter. Plain USB power or application USB does not put the controller in its ROM programming interface.

On Ubuntu 26.04 amd64 with the distribution package indexes available, ST-LINK 1.8.0 can be extracted into the checkout. The wrapper uses Bubblewrap 0.11.1 to expose the local chip database. Set `STLINK_ROOT` to the `usr` directory of an existing matching extraction to reuse it.

```sh
mkdir -p .tools/stlink
(
    cd .tools/stlink
    apt download stlink-tools=1.8.0-1.1build1 libstlink1=1.8.0-1.1build1
    dpkg-deb -x stlink-tools_1.8.0-1.1build1_amd64.deb .
    dpkg-deb -x libstlink1_1.8.0-1.1build1_amd64.deb .
)
./stlink.sh st-info --probe
```

After confirming the target, save its existing flash, program the smoke image and compare bytes read back. The backup is kept locally under the ignored `build/` directory. If readout protection prevents the backup, stop before writing.

```bash
set -e
backup=$(mktemp build/flash-before.XXXXXXXX)
./stlink.sh st-flash read "$backup" 0x08000000 0x40000
test "$(wc -c < "$backup")" -eq 262144
./stlink.sh st-flash --reset write build/smoke.bin 0x08000000
length=$(printf '0x%x' "$(wc -c < build/smoke.bin)")
./stlink.sh st-flash read build/flash-readback.bin 0x08000000 "$length"
cmp build/smoke.bin build/flash-readback.bin
./stlink.sh st-flash reset
```

After the firmware runs for at least five seconds, read the five 32-bit little-endian diagnostic words starting at SRAM address `0x20000000`. They are the magic `0xad995401`, requested FTW, read-back FTW, successful comparisons, and failed comparisons. With both tones tested, the success count should be at least two and the failure count should be zero. The expected FTWs are `0x00a3d70a` and `0x0147ae14`. Use the oscilloscope or spectrum instrument to confirm that the tone switches in step with the programmed settings.

```sh
./stlink.sh st-flash --hot-plug read build/dds-status.bin 0x20000000 0x14
od -An -v -tx4 build/dds-status.bin
```

## Verification record

2026-11-27, Ubuntu 26.04.1 amd64. Arm GNU 14.3.Rel1, native GCC 15.2.0 and Python 3.14.4 built and checked the 1000-byte image, initial stack, and Thumb reset vector. The host DDS test passed reset sequence, frame bytes, I/O UPDATE order and 32-bit SDO readback. The ST-LINK 1.8.0 binaries ran and the USB probe check found zero programmers. Physical controller identity, flash program/compare, actual DDS register readback, and analog output are pending the bench connection.

## References

- [Analog Devices AD9954 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9954.pdf), serial port, CFR1/CFR2 and tuning word.
- [STMicroelectronics STM32F103RC](https://www.st.com/en/microcontrollers-microprocessors/stm32f103rc.html) and [RM0008](https://www.st.com/resource/en/reference_manual/rm0008-.pdf).
- [STMicroelectronics AN2606](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-stmicroelectronics.pdf), STM32F10xxx system boot mode.
