#!/usr/bin/env python3
"""Build and package the complete CH32UF2 Makefile target set."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request

from generate_targets import PART_CATALOG, generate, load_catalog


ROOT = Path(__file__).resolve().parents[1]
TOOLCHAIN_RELEASE = "https://api.github.com/repos/arduino-ch32fun/arduino-ch32fun-toolchain-mainline-gcc/releases/latest"
CH32FUN_URL = "https://github.com/cnlohr/ch32fun.git"
# Keep the hardware headers fixed across both runners.
CH32FUN_COMMIT = "5800582a12eb8eb4e960200c8bbd706aefc98c60"
COMPILER = "riscv-none-elf-gcc"


def run(*command, cwd=ROOT):

    subprocess.run(command, cwd=cwd, check=True)


def output(*command, cwd=ROOT):

    return subprocess.check_output(command, cwd=cwd, text=True).strip()


def download_toolchain(work):

    # The compiler archive must run on the build host. Its output targets CH32.
    host = (platform.system(), platform.machine())

    suffixes = {
        ("Linux", "x86_64"): "linux_x86_64",
        ("Linux", "aarch64"): "linux_aarch64",
    }

    if host not in suffixes:
        raise ValueError(f"No automatic toolchain download for {host}; use --compiler")

    with urllib.request.urlopen(TOOLCHAIN_RELEASE, timeout=60) as response:
        release = json.load(response)

    suffix = f"-picolibc-static-{suffixes[host]}.tar.gz"

    matches = [
        asset for asset in release["assets"]
        if asset["name"].startswith("toolchain-riscv-") and asset["name"].endswith(suffix)
    ]

    if len(matches) != 1:
        raise ValueError(f"Expected one {suffix} toolchain in {release['tag_name']}")

    asset = matches[0]
    digest = asset.get("digest")

    if not digest or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
        raise ValueError(f"Missing SHA-256 digest for {asset['name']}")

    print(f"Downloading {release['tag_name']} {asset['name']}", flush=True)

    archive = work / "toolchain.tar.gz"

    with urllib.request.urlopen(asset["browser_download_url"], timeout=60) as response:

        with archive.open("wb") as stream:
            shutil.copyfileobj(response, stream)

    # Check the digest published by GitHub before extracting the toolchain.
    with archive.open("rb") as stream:

        if hashlib.file_digest(stream, "sha256").hexdigest() != digest.split(":")[1]:
            raise ValueError(f"SHA-256 mismatch for {asset['name']}")

    directory = work / "toolchain"

    with tarfile.open(archive) as package:
        package.extractall(directory, filter="data")

    compiler, = directory.glob(f"**/bin/{COMPILER}")

    return compiler, {"release": release["tag_name"], "archive_sha256": digest}


def checkout_ch32fun(work):

    directory = work / "ch32fun"

    run("git", "init", "--quiet", directory)
    run("git", "fetch", "--quiet", "--depth=1", CH32FUN_URL, CH32FUN_COMMIT, cwd=directory)
    run("git", "checkout", "--quiet", "--detach", "FETCH_HEAD", cwd=directory)

    return directory / "ch32fun"


def copy_helpers(package):

    # Follow the checkout's ignore rules so local example build outputs stay out of the package.
    paths = output("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", "ch32fun")

    for name in paths.rstrip("\0").split("\0"):

        source = ROOT / name

        if not source.is_file():
            continue

        destination = package / name
        destination.parent.mkdir(parents=True, exist_ok=True)

        shutil.copy2(source, destination)


def build_package(args, work):

    # Generate from one catalog snapshot so the build and readmes agree.
    catalog_data = load_catalog()
    catalog = json.loads(catalog_data)["packages"]
    target_file = work / "targets.mk"
    target_file.write_text(generate(catalog))
    target_option = f"TARGET_FILE={target_file}"

    targets = {}

    for line in output("make", "-s", "list-package-targets", target_option).splitlines():

        target, chip, model, stem = line.split()
        targets[target] = (chip, model, stem)

    v467_targets = [target for target, (_, model, _) in targets.items() if model == "ch32v467"]

    if args.compiler:
        compiler = args.compiler.resolve()
        toolchain = {}

    else:
        compiler, toolchain = download_toolchain(work)

    if not compiler.name.endswith("gcc"):
        raise ValueError("--compiler must point to a cross GCC executable ending in gcc")

    toolchain["compiler"] = output(compiler, "--version").splitlines()[0]
    ch32fun = args.ch32fun.resolve() if args.ch32fun else checkout_ch32fun(work)
    ch32fun_commit = output("git", "rev-parse", "HEAD", cwd=ch32fun)

    package = work / "package"
    package.mkdir()

    options = (
        target_option,
        f"-j{args.jobs}",
        f"CH32FUN={ch32fun}",
        f"CROSS_COMPILE={str(compiler).removesuffix('gcc')}",
    )

    # Keep forced full-speed V467 images separate from the standard high-speed builds.
    variants = (
        ("hs", targets, "all", ""),
        ("fs", v467_targets, None, "_fs"),
    )

    images_by_model = {}

    for speed, selected, goal, suffix in variants:

        if not selected:
            continue

        build = work / f"build-{speed}"

        run(
            "make", *options,
            f"BUILD_DIR={build}",
            f"CH32UF2_V467_USB_SPEED={speed}",
            *([goal] if goal else selected),
        )

        # Several Make aliases can point at the same image.
        for chip, model, stem in sorted({targets[target] for target in selected}):

            name = stem + suffix
            destination = package / "loaders" / model
            destination.mkdir(parents=True, exist_ok=True)

            for extension in (".bin", ".elf"):
                filename = name + extension
                shutil.copy2(build / model / filename, destination / filename)

            images_by_model.setdefault(model, []).append((name, chip))

    for model, images in images_by_model.items():

        lines = [
            f"CH32UF2 for {model.upper()}",
            "",
            "Choose the image for your exact package and USB port.",
            "Install it in system boot flash using the chip-specific procedure in ../../README.md.",
            "Each listed image has a .bin and an .elf file.",
            "",
        ]

        for name, chip in sorted(images):
            lines.append(f"{name}  {chip} ({catalog[chip]['package']})")

        readme = package / "loaders" / model / "readme.txt"
        readme.write_text("\n".join(lines) + "\n")

    copy_helpers(package)

    for name in ("LICENSE", "README.md", "install.py", "install_gui.py"):
        shutil.copy2(ROOT / name, package)

    shutil.copy2(target_file, package / "targets.mk")

    # Keep the checked-in manifest as a template and record the build inputs alongside it.
    manifest = json.loads((ROOT / "package.json").read_text())

    manifest["version"] = args.version

    (package / "package.json").write_text(json.dumps(manifest, indent=2) + "\n")

    provenance = {
        "toolchain": toolchain,
        "ch32fun_commit": ch32fun_commit,
        "part_catalog": {"url": PART_CATALOG, "sha256": hashlib.sha256(catalog_data).hexdigest()},
    }

    (package / "BUILD.json").write_text(json.dumps(provenance, indent=2) + "\n")

    filename = f"{manifest['name']}-{args.version}.tar.gz"
    archive = args.output / filename

    # Publish the final filename only after the archive is complete and hashed.
    with tempfile.TemporaryDirectory(dir=args.output) as temporary:

        staged = Path(temporary) / filename

        with tarfile.open(staged, "w:gz") as stream:
            stream.add(package, arcname=".")

        with staged.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()

        staged.replace(archive)

    archive.with_suffix(".gz.sha256").write_text(f"{digest}  {filename}\n")

    packaged = sum(map(len, images_by_model.values()))
    
    print(f"Packaged {packaged} loaders in {archive}", flush=True)


def main():

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    parser.add_argument("--version", default="0.0.0", help="PlatformIO package version (major.minor.patch)")
    parser.add_argument("--compiler", type=Path, help="Use an installed cross GCC instead of downloading the release")
    parser.add_argument("--ch32fun", type=Path, help="Use the ch32fun source directory from an existing checkout")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    args = parser.parse_args()

    if not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.version):
        parser.error("--version must be major.minor.patch")

    if args.jobs < 1:
        parser.error("--jobs must be at least 1")

    args.output.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="ch32uf2-package-") as temporary:
        build_package(args, Path(temporary))


if __name__ == "__main__":
    main()
