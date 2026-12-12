# CH32UF2

CH32UF2 programs WCH microcontrollers from a USB mass-storage drive. The loader fits entirely in the system bootloader region, leaving the full application flash available. An interrupted upload normally returns to the loader on reset.

## USB family status

The table covers families with native USB device hardware. Hardware results apply to the package and port listed. [UF2 family IDs](common/uf2_family_ids.h) include proposed assignments for future ports.

| Family                                    | CH32UF2 status                                                                                |
| ----------------------------------------- | --------------------------------------------------------------------------------------------- |
| CH32H415 / CH32H416 / CH32H417            | H417QEU6 tested on FS and HS. H415, H416 and SuperSpeed are pending.                          |
| CH32L103 / CH32M103                       | Pending.                                                                                      |
| CH32M030                                  | Pending.                                                                                      |
| CH32V103                                  | V103R8T6 tested on FS. Use BOOT0 for entry on C6T6.                                           |
| CH32V203 / CH32V205 / CH32V208            | V203C8T6 tested on FS. V208WBU6 tested on both FS controllers. V205 and V203CCT6 are pending. |
| CH32V303 / CH32V305 / CH32V307 / CH32V317 | V305RBT6 and V307VCT6 tested on FS and HS. V303 FS and V317 FS/HS pending                     |
| CH32V407 / CH32V467                       | V467WEU6 tested on USB1 and USB2 at FS and HS. V407 is pending.                               |
| CH32X033 / CH32X035                       | X035F8U6, X035G8U6 tested. X033 is pending.                                                   |
| CH32X305 / CH32X315                       | X315MCU6 tested on HS. X305 and SuperSpeed are pending.                                                                                      |
| CH564                                     | Pending.                                                                                      |
| CH565 / CH569                             | Pending.                                                                                      |
| CH570 / CH572                             | CH572D tested. CH570D, CH570Q, CH572Q and CH572R pending. CH570E lacks bonded USB data pins.  |
| CH571 / CH573                             | CH573F tested. CH571 is pending.                                                              |
| CH581 / CH582 / CH583                     | CH582F and CH583M tested on FS. CH581 pending.                                                |
| CH584 / CH585                             | CH584F tested on FS; CH585M tested on FS and HS.                                                               |
| CH586 / CH587                             | Pending.                                                                                      |
| CH591 / CH592                             | CH592F tested on FS. CH592A/D/X builds available; hardware tests pending. CH591 pending.                                                                                      |
| CH595                                     | Pending.                                                                                      |
| CH643                                     | Pending.                                                                                      |

## Build and install

Put an upstream ch32fun checkout beside this repository and its RISC-V GCC toolchain on `PATH`.

```sh
make list
make ch32v103
```

The release generates Make targets from the [CH32 pin catalog](https://github.com/arduino-ch32fun/ch32_pin_data/blob/main/all_parts.json). Run `python3 scripts/generate_targets.py` to refresh the checked-in `targets.mk`. Build output is grouped by model under `.make/`.

Back up the factory loader, then use the chip-specific minichlink procedure to install and verify CH32UF2 in system flash. Select the image for the target package and USB port. For H417, use `h417_fs` or `h417_hs`. For V467, select the `_usb1` or `_usb2` target for your package. For X315, use `ch32x315ccu6`, `ch32x315mcu6`, or `ch32x315wcu6`; these use USBHS. Once the loader is running, mount its drive and copy the application’s `.uf2` file to it. The V103 loader automatically starts the application after verifying the complete image, acknowledging USB status, and allowing pending filesystem writes to finish. Incomplete or failed uploads stay in UF2.

### Python installers

Use Python 3.9 or newer.  Connect a WCH-Link probe in
RISC-V mode. Put `minichlink` on `PATH` or specify its executable path.

```sh
python3 install.py --list
python3 install.py --target CH32V203C8T6 --dry-run
python3 install.py --target CH32V307VCT6 --variant hs --minichlink /path/to/minichlink
python3 install_gui.py
```

The GUI requires Tkinter and provides chip family, part number, build/USB variant,
and V467 speed selectors. It opens a terminal for minichlink's interactive
BOOT and Enter prompts (Linux needs a terminal emulator such as `xterm`).
Check the physical part marking against the selection; the installer does not
automatically identify the package. Type the selected part number in the
terminal to begin. Follow the minichlink BOOT-button prompts. CH570, CH572,
CH573, CH582, CH583, and CH584 system installation requires probe control of target power.

`--target` takes a chip part number (case-insensitive). `--list` shows each part
once, with its family and available variants. For parts with several variants,
select one with `--variant` (for example `fs`, `hs`, `usb1`, or `usb2`).
The V307 evaluation-board variants `fs-hse8000000` and `hs-hse8000000` use an
8 MHz external crystal. Parts with one variant select it automatically.

Images are found in release `loaders/` or local `.make/` directories. Use
`--loaders DIR` for another build/release directory, `--speed fs` for a V467
full-speed build, or `--image FILE.bin` for an explicit image built for the
selected target. The installer does not build or download missing binaries.

Before writing, the installer saves the complete boot region under `backups/`
(override with `--backup NEW_FILE`). It writes using minichlink's `bootloader`
destination and compares a readback against the binary before reporting success.
Existing backup files are never overwritten. It does not request a whole-chip
erase. `--dry-run` validates the input and prints commands without contacting
hardware. After verification, release BOOT and power-cycle the board.

CH585 factory settings may disable debug and flash readout; enable those through
the factory ISP before using minichlink. Preserve the other option values when
changing access settings. CH584F (FS) and CH585M (FS and 480 Mbps HS) have
been tested with full 448 KiB application images, checked by an on-device CRC32
over all application flash.
Recovery after cutting power halfway through an upload, a complete replacement
upload, 1200-baud CDC DTR-drop entry, and double-reset entry all passed. A single
reset returned to the application. These entry tests used an application with
the startup and CDC-touch helpers; interrupted upload was tested at one halfway
checkpoint, not every possible power-loss instant. CH584F was retested on
2026-12-11 with the current shared startup using the unmodified PlatformIO
`tool-minichlink` executable. Its previous UF2 bootloader was backed up before
installation, and the installed bootloader was verified again after testing.

CH592F was tested on FS through the USB sniffer on 2026-12-11, using the
32 MHz crystal and a 24 MHz CPU clock. Two full 448 KiB application images
passed on-device CRC32 checks. 1200-baud CDC entry, recovery after a power cut
at 896 of 1,792 UF2 blocks, and a complete replacement upload passed. Single
reset returned to the application; two resets within 500 ms entered UF2.
Physical reset tests used a temporarily reset-enabled configuration. The final
boot-region readback matched the rebuilt image, and the original option page
was restored and verified. Captures are retained with the local validation
artifacts; Wireshark reported PID-sequence errors, so these functional passes
do not establish an error-free USB trace.

On CH592, debug access requires `CFG_RESET_EN=0`, `CFG_DEBUG_EN=1`, and
`CFG_ROM_READ=1` (datasheet section 2.3.1). Enabling external reset disables
debug access. Installation preserves the existing options. For development,
keep debug enabled and use 1200-baud entry; physical double-reset entry requires
the external-reset option. Preserve the complete option page when changing it.

Select `--target CH585M --variant hs` for the PB12/PB13 HS port or
`--variant fs` for the PB10/PB11 FS port. The GUI offers the same variants.
CH585 HS uses the 32 MHz crystal, a 78 MHz CPU clock, conservative boot-flash
read timing, and 19.5 MHz during flash command transactions. Global interrupts
are enabled by CH5xx startup; USB backends enable their peripheral interrupts.
HSI-based H417/V307 builds retain the shared USB clock calibration; the
crystal-based CH585 build does not trim HSI.

## Entry from a plain ch32fun application

Initialize [the startup helper](ch32fun/ch32uf2.h) as shown in the [ch32fun examples](ch32fun/examples/). Press RESET twice within 500 ms to enter the loader. Follow the helper’s startup and retained-RAM requirements for your target when using a custom linker script. On CH582 and CH583, enable the external reset option and call `ch32uf2_init()` before starting application USB.

X315 uses HSI and hardware USB SOF clock calibration. Call `ch32uf2_init()` after
`SystemInit()` and before application code clears reset-status flags. Double-tap
entry uses those flags, with no retained application RAM section or linker-script
modification. Explicit entry writes a transient SRAM request immediately before
resetting into the boot region; the loader consumes it before initializing its stack.

V103 double-tap entry uses reset-status flags and requires no retained RAM section
or linker-script modification. Call `ch32uf2_init()` after `SystemInit()` and
before application code clears those flags or starts USB.

### 1200-baud CDC touch

Use [the CDC touch helper](ch32fun/ch32uf2_cdc_touch.h) to select the installed loader’s USB port and handle the 1200-baud request. The [V208 example](ch32fun/examples/v208_cdc_touch/) supports both double reset and CDC touch in the same application.

[MIT license](LICENSE)
