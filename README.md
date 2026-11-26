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

## LCD, buttons and DC bench check

Run `./build.sh bench` to build `build/bench.bin`. Program it with the J-Link workflow below, substituting `build/bench.bin` for `build/usb-smoke.bin` in the load and verify commands. The reference 128×64 COG LCD uses PB5–PB9. KEY1 on PB11 and KEY2 on PB12 are active low.

The first screen displays `AD9954` and the current register test result. KEY1 switches between the register page and `DC OUTPUT`. KEY2 switches the requested output between `LEVEL A` and `LEVEL B`. A held key triggers one action. The DDS tuning word is zero and the fixed phase offset changes between `0x0c00` (A) and `0x1400` (B), so each setting holds a steady DAC code. The exact voltage depends on the module's current setting and output circuit.

With the DDS module powered and its ground joined to the controller, use a high-impedance multimeter in DC voltage mode on the DDS module's J4/J5 connectors, center contact to shield. The schematic predicts approximately 1.33 V and 1.52 V, swapping between A and B with only the meter connected. The expected change at each port is about 0.19 V, in opposite directions. The controller's own P5/P6 connectors are marked DAC1/DAC2 and are connected to PA4/PA5, the same pins this firmware uses for DDS SCLK/SDIO. Record both levels at the same connector. The comparator output is AC-coupled on the reference module. Register acceptance requires a match for both the clock register and the selected phase word. If the result reads `REGISTER FAIL`, check whether the module is powered and whether the control harness is fitted and oriented correctly.

For a live software check over J-Link, run `mem32 0x20000000 15`. The words report magic `0xad995402`, clock register on SDIO, clock register on SDO if tried, requested phase, read phase, page index, level index, KEY1 presses, KEY2 presses, read attempt count, register pass flag, live CFR1, live CFR2, live FTW, and cumulative readback failures.

## USB enumeration and J-Link SWD

The USB diagnostic is a separate image. It uses the reference controller's 8 MHz crystal to configure a 48 MHz USB clock. Linux should enumerate `STM32F103 USB Smoke` and bind the CDC ACM driver. Its shared [pid.codes test VID/PID](https://pid.codes/1209/0001/) is for private bench testing. The identifier is shared and must be replaced before distributing devices. This diagnostic implements enumeration and accepts CDC setup requests.

Build it with `./build-usb.sh` after running `./setup.sh`. The build downloads and verifies its pinned [libopencm3 source archive](https://github.com/libopencm3/libopencm3/tree/a3977e14519e4cff8d1feb96445655465797908b) in `.tools/`. It requires GNU Make, which can be selected with `MAKE` or linked as `.tools/make`. The compiled image is `build/usb-smoke.bin`.

For J-Link SWD, use SEGGER J-Link Commander V7.20a. Point `JLINK_EXE` to an existing compatible Commander or link the installation as `.tools/jlink`. Attach SWDIO/TMS, SWCLK/TCK, GND and VTref to the powered board. Verify that the selected probe is connected to the intended target. If permissions prevent access to the USB node, the local administrator can grant a per-device ACL for that plug session.

```sh
mkdir -p build
cat > build/probe.jlink <<'CMDS'
mem32 0xe0042000 1
mem16 0x1ffff7e0 1
exit
CMDS
./jlink.sh build/probe.jlink
```

Confirm device ID `0x414` in the low 12 bits and flash size `0x0100` (256 KiB). Before flashing, take a full backup to an unused file under `build/` using `halt`, `savebin <backup> 0x08000000 0x40000`, `go` and `exit` in a Commander script. Confirm that the backup is 262,144 bytes. Then run:

```sh
cat > build/flash-usb.jlink <<'CMDS'
halt
loadbin build/usb-smoke.bin 0x08000000
verifybin build/usb-smoke.bin 0x08000000
r
g
exit
CMDS
./jlink.sh build/flash-usb.jlink
lsusb -d 1209:0001
ls -l /dev/ttyACM*
```

Allow a few seconds after reset for enumeration. The probe may have a CDC port of its own. The board's port has VID:PID `1209:0001`. For the DDS test over SWD, substitute `build/smoke.bin` in both commands and then use `mem32 0x20000000 5` to inspect the DDS diagnostics.

## Verification record

2026-11-27, Ubuntu 26.04.1 amd64. Arm GNU 14.3.Rel1, native GCC 15.2.0 and Python 3.14.4 built and checked the initial DDS image, its stack address and its Thumb reset vector. A clean rebuild matched byte for byte. The host DDS test passed reset ordering, serial frame bytes, I/O UPDATE ordering and 32-bit readback bit order.

J-Link Commander V7.20a connected over SWD and reported Cortex-M3, STM32 device ID `0x414` and 256 KiB flash. The USB image and DDS image both passed on-target flash verification. Linux enumerated the USB image at full speed using `cdc_acm`, and the board created its own `/dev/ttyACM1`. The DDS image ran and attempted both tuning words. SDO returned all zeroes with a weak pull-down and all ones with a weak pull-up. DDS register control and analog output still require bench verification. The USB diagnostic was restored after that DDS test.

The LCD/DC bench image passed J-Link flash verification. The first iteration returned all ones on SDIO and all zeros on SDO. With an IOSYNC pulse before each read and revised clock framing, SDIO readback matched `CFR2 = 0x1800a7`, the diagnostic FTW `0x00a3d70a`, and both DC phase words `0x0e00` and `0x1200`. The host tests cover the serial frames, DC phase programming and SDIO turnaround.

The operator confirmed the LCD and both physical keys. A follow-up voltage measurement reported OUT1 around 1.6 V at both levels and OUT2 around 1.1 V in A and 0 V in B. Those readings do not match the DDS module's J4/J5 prediction. The physical connector identity and the analog voltage check remain open. That measurement used the earlier, narrower phase step.

An intermittent register-read mismatch was observed during that follow-up. The updated firmware deselects the DDS with SCLK still high and checks the live control registers and frequency/phase words. Over 12 consecutive level changes initiated through the KEY2 input, the selected phase, clock configuration, comparator power-down setting and zero tuning word matched every time. The widened A/B step also passed flash verification and a live A–B–A register check.

A no-load measurement reported OUT1 at 1.65 V and OUT2 at 1.15 V with both DAC enable settings. The connector identity and the output voltage response remain unverified. A temporary diagnostic tested the register latch separately. Before the update edge, phase read back 0 and CFR1 read 0x40. The update latched phase 0x0b80. On a subsequent DAC-off write, CFR1 remained 0x40 before the update and read back 0x60 with the update pin high. The STM32 PA7 input state also recorded the high and low states of I/O UPDATE. This confirms the update reached the AD9954 register bank. It leaves the observed voltage discrepancy open.


## References

- [Analog Devices AD9954 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9954.pdf), serial port, CFR1/CFR2 and tuning word.
- [STMicroelectronics STM32F103RC](https://www.st.com/en/microcontrollers-microprocessors/stm32f103rc.html) and [RM0008](https://www.st.com/resource/en/reference_manual/rm0008-.pdf).
- [STMicroelectronics AN2606](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-stmicroelectronics.pdf), STM32F10xxx system boot mode.
