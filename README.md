# CH32UF2

CH32UF2 programs WCH microcontrollers from a USB mass-storage drive. The loader fits entirely in the system bootloader region, leaving the full application flash available. An interrupted upload normally returns to the loader on reset.

## Build and install

Put an upstream ch32fun checkout beside this repository and its RISC-V GCC toolchain on `PATH`.

List the available build targets, then build the target matching your part number and USB port:

```sh
make list
make <target>
```

The release generates Make targets from the [CH32 pin catalog](https://github.com/arduino-ch32fun/ch32_pin_data/blob/main/all_parts.json). Run `python3 scripts/generate_targets.py` to refresh the checked-in `targets.mk`. Build output is grouped by model under `.make/`.

Back up the factory loader, then install and verify the matching CH32UF2 image in the system bootloader region. Once the loader is running, mount its drive and copy the application's `.uf2` file to it.

### Python installers

Both installers back up the complete boot region before writing by default. Backups are saved under `backups/`, and existing backup files are never overwritten.

Use Python 3.9 or newer. Connect a WCH-Link probe in RISC-V mode. Put `minichlink` on `PATH` or specify its executable path with `--minichlink`.

```sh
python3 install.py --list
python3 install.py --target <part-number> --dry-run
python3 install.py --target <part-number>
python3 install_gui.py
```

Replace the placeholders with a target or part number from the corresponding list.

The GUI requires Tkinter and provides family, part number, variant, and applicable USB speed selectors. It opens a terminal for minichlink's interactive BOOT and Enter prompts (Linux needs a terminal emulator such as `xterm`). Check the physical part marking against the selection; the installer does not automatically identify the package. Type the selected part number in the terminal to begin and follow the programmer's prompts.

`--target` takes a part number (case-insensitive). `--list` shows each part once, with its family and available variants. For parts with several variants, select one with `--variant`. Parts with one variant select it automatically. Use `--help` for available options.

Images are found in release `loaders/` or local `.make/` directories. Use `--loaders DIR` for another build/release directory, or `--image FILE.bin` for an explicit image built for the selected target. The installer does not build or download missing binaries.

Before writing, the installer saves the complete boot region under `backups/` (override with `--backup NEW_FILE`). It writes using minichlink's `bootloader` destination and compares a readback against the binary before reporting success. Existing backup files are never overwritten. It does not request a whole-chip erase. `--dry-run` validates the input and prints commands without contacting hardware. After verification, release BOOT and power-cycle the board.

## Entry from a ch32fun application

Initialize [the startup helper](ch32fun/ch32uf2.h) as shown in the [ch32fun examples](ch32fun/examples/). Call `ch32uf2_init()` after `SystemInit()` and before starting application USB or clearing reset-status flags.

Press RESET twice within 500 ms to enter the loader. No retained application RAM section or linker-script modification is required.

### 1200-baud CDC touch

Use [the CDC touch helper](ch32fun/ch32uf2_cdc_touch.h) to handle a 1200-baud request from the host. See the [application examples](ch32fun/examples/) for integration with double-tap reset and USB CDC.

[MIT license](LICENSE)
