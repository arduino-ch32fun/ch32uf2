#!/usr/bin/env python3
"""Install a CH32UF2 binary in system boot flash using minichlink."""

import argparse
from dataclasses import dataclass
from datetime import datetime
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent


@dataclass(frozen=True)
class Target:
    name: str
    part: str
    family: str
    stem: str
    port: str
    hse: str = ""

    @property
    def variant(self):
        return self.port + (f"-hse{self.hse}" if self.hse else "")

    @property
    def region_size(self):
        if self.family == "CH32H417":
            return 56 * 1024
        if self.family == "CH32V103":
            return 2048
        if self.family == "CH32X035":
            return 3328
        if self.family in ("CH570", "CH572"):
            return 8192
        if self.family in ("CH573", "CH582", "CH583", "CH584", "CH585", "CH592"):
            return 24 * 1024
        return 28 * 1024


def load_targets():

    targets = {}

    for line in (ROOT / "targets.mk").read_text().splitlines():

        match = re.fullmatch(r"\$\(eval \$\(call target_config,(.*)\)\)", line)

        if not match:
            continue

        name, part, flash, ram, port, hse, variable, model, stem = match[1].split(",")

        targets[name] = Target(name, part, model.upper(), stem, port, hse)

    if not targets:
        raise ValueError("No targets found in targets.mk")

    return targets


def part_variants(targets, part):

    variants = {}

    for target in targets.values():

        if target.part == (part or "").upper():
            variants.setdefault(target.variant, target)

    return variants


def select_target(targets, part, variant=None):

    variants = part_variants(targets, part)

    if not variants:
        raise ValueError("Specify a supported chip part number with --target; use --list to see choices.")

    if variant is None and len(variants) == 1:
        return next(iter(variants.values()))

    if variant in variants:
        return variants[variant]

    raise ValueError(f"Select --variant for {part.upper()}: {', '.join(variants)}")


def find_image(target, directory=None, speed="hs"):

    suffix = "_fs" if target.family == "CH32V467" and speed == "fs" else ""

    filename = target.stem + suffix + ".bin"

    roots = [Path(directory)] if directory else [ROOT / "loaders", ROOT / ".make"]

    for root in roots:

        for path in (root / target.family.lower() / filename, root / filename):

            if path.is_file():

                return path.resolve()

    raise ValueError(f"Cannot find {filename}. Build the target or select the extracted loaders directory.")


def find_minichlink(value=None):

    value = value or os.environ.get("MINICHLINK") or "minichlink"
    found = shutil.which(value)

    if found:
        return str(Path(found).resolve())

    raise ValueError(f"Cannot execute {value!r}; set --minichlink or put minichlink on PATH.")


def validate_image(target, image):

    image = Path(image).resolve()

    if image.suffix.lower() != ".bin" or not image.is_file():
        raise ValueError("Select an existing raw .bin bootloader image.")

    if not 0 < image.stat().st_size <= target.region_size:
        raise ValueError(f"Image must contain 1–{target.region_size} bytes for {target.family}.")

    return image


def commands(target, executable, image, backup, readback, programmer=None, serial=None):

    base = [executable, "-C", programmer or ("linke-v467" if target.family == "CH32V467" else "linke")]

    if serial:
        base += ["-l", serial]

    # CH57x must execute its boot ROM programming path. -U is a CH32 register operation.
    ch5xx = target.family in ("CH570", "CH572", "CH573", "CH582", "CH583", "CH584", "CH585", "CH592")
    prepare = ["-B"] if ch5xx else ["-A"]

    if not ch5xx and target.family not in ("CH32V467", "CH32X315"):
        prepare += ["-U"]

    return [
        base + ["-A", "-r", str(backup), "bootloader", str(target.region_size)],
        base + prepare + ["-w", str(image), "bootloader", "-r", str(readback), "bootloader", str(image.stat().st_size)],
    ]


def install(target, executable, image, backup, programmer=None, serial=None, dry_run=False):

    image = validate_image(target, image)
    backup = Path(backup).resolve()

    if backup.exists():
        raise ValueError(f"Backup already exists: {backup}. Choose a new filename.")

    expected = image.read_bytes()

    with tempfile.TemporaryDirectory(prefix="ch32uf2-install-") as work:

        readback = Path(work) / "verify.bin"
        steps = commands(target, executable, image, backup, readback, programmer, serial)

        for command in steps:
            print(subprocess.list2cmdline(command), flush=True)

        if dry_run:
            return

        backup.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(steps[0], check=True)

        if not backup.is_file() or backup.stat().st_size != target.region_size:
            raise ValueError("Boot-region backup is incomplete; installation stopped before writing.")

        print(f"Boot-region backup saved to {backup}", flush=True)
        subprocess.run(steps[1], check=True)

        if not readback.is_file() or readback.read_bytes() != expected:
            raise ValueError(f"Bootloader verification failed. Original boot region is saved in {backup}.")

    print("Bootloader verified byte for byte. Release BOOT and power-cycle the board to run it.")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="List supported chip part numbers and USB variants")
    parser.add_argument("--target", help="Chip part number, e.g. CH32V307VCT6")
    parser.add_argument("--variant", help="USB/build variant from --list; required when a part has multiple variants")
    parser.add_argument("--loaders", type=Path, help="Extracted loaders directory or build directory")
    parser.add_argument("--image", type=Path, help="Override with a raw binary built for the selected target")
    parser.add_argument("--speed", choices=("fs", "hs"), default="hs", help="V467 image speed (default: hs)")
    parser.add_argument("--minichlink", help="Path to the patched arduino-ch32fun minichlink executable")
    parser.add_argument("--programmer", help="Override programmer (default: linke, or linke-v467)")
    parser.add_argument("--serial", help="Programmer USB serial")
    parser.add_argument("--backup", type=Path, help="New file for a complete boot-region backup")
    parser.add_argument("--dry-run", action="store_true", help="Show commands without accessing hardware")
    parser.add_argument("--pause", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    result = 0

    try:
        targets = load_targets()

        if args.list:

            print(f"{'Family':10} {'Part number':16} Variants")

            for part in sorted({target.part for target in targets.values()}):

                variants = part_variants(targets, part)
                target = next(iter(variants.values()))

                print(f"{target.family:10} {part:16} {', '.join(variants)}")

            return 0

        target = select_target(targets, args.target, args.variant)
        image = validate_image(target, args.image or find_image(target, args.loaders, args.speed))
        executable = find_minichlink(args.minichlink)
        backup = args.backup or ROOT / "backups" / f"{target.part}-{datetime.now():%Y%m%d-%H%M%S-%f}.bin"

        print(f"Selected {target.part}, {target.port}: {image}", flush=True)

        if not args.dry_run:
            print("This replaces the system bootloader. Check the chip marking and USB variant.")
            print("Use the patched arduino-ch32fun minichlink build. Follow its BOOT/Enter prompts.")

            if input(f"Type {target.part} to install: ").strip().upper() != target.part:

                print("Installation cancelled.")

                return 1

        install(target, executable, image, backup, args.programmer, args.serial, args.dry_run)
        
    except (OSError, ValueError, subprocess.CalledProcessError, EOFError) as error:
        print(f"Error: {error}", file=sys.stderr)
        result = 1

    except KeyboardInterrupt:
        print("Installation interrupted; check the bootloader before resetting.", file=sys.stderr)
        result = 130

    finally:

        if args.pause:
            try:
                input("Press Enter to close this window.")

            except (EOFError, KeyboardInterrupt):
                pass

    return result


if __name__ == "__main__":
    sys.exit(main())
