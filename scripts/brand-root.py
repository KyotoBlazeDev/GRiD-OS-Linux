#!/usr/bin/env python3
"""Replace live-system assets while preserving the source SquashFS metadata."""
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys

source, stage, output = map(Path, sys.argv[1:])
repo = Path(__file__).resolve().parents[1]
logo = repo / "assets/GRiD.svg"
shutil.copytree(repo / "overlay", stage, dirs_exist_ok=True)
assets = stage / "usr/share/gridos"
assets.mkdir(parents=True, exist_ok=True)
shutil.copyfile(logo, assets / "GRiD.svg")
(assets / "CREDITS").write_text(
    "GRiD logo by Grid Systems Corporation, public domain, via Wikimedia Commons.\n"
    "https://commons.wikimedia.org/wiki/File:GRiD.svg\n"
    "\nDebian is a registered trademark of Software in the Public Interest, Inc.\n"
    "GRiD-OS is an independent derivative. The Debian project does not sponsor or endorse it.\n"
    "https://www.debian.org/trademark\n"
)
credit_dir = stage / "usr/share/doc/gridos"
credit_dir.mkdir(parents=True, exist_ok=True)
shutil.copyfile(assets / "CREDITS", credit_dir / "copyright")

with source.open("rb") as original:
    metadata = []
    for line in original:
        metadata.append(line)
        if line == b"# START OF DATA - DO NOT MODIFY\n":
            metadata.append(original.readline())
            break
    else:
        raise ValueError("SquashFS pseudo-file data marker is missing")

    replacements = {}
    for path in stage.rglob("*"):
        if (path.is_file() or path.is_symlink()) and "__pycache__" not in path.parts:
            replacements[path.relative_to(stage).as_posix()] = path

    raster = assets / '.logo-raster.png'
    subprocess.run(['magick', '-background', 'none', str(logo), '-resize',
                    '512x512', str(raster)], check=True)
    swirl_assets = re.compile(
        r"usr/share/(?:icons/.*(?:debian-swirl|emblem-debian)[^/]*"
        r"|desktop-base/debian-logos/logo[^/]*"
        r"|pixmaps/(?:debian-logo|install-debian)"
        r"|plymouth/(?:debian-logo|themes/(?:joy/debian_logo(?:16)?|spacefun/swirlaxy)))"
        r"\.(?:svg|png)"
    )
    for line in metadata:
        name = line.partition(b" ")[0].decode(errors="surrogateescape")
        if swirl_assets.fullmatch(name):
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            if path.suffix == ".svg":
                shutil.copyfile(logo, path)
            else:
                size = re.search(r"(\d+)x\d+|-(\d+)\.png", name)
                pixels = next((value for value in size.groups() if value), "256") if size else "256"
                subprocess.run(["magick", "-background", "none", str(raster), "-resize",
                                f"{pixels}x{pixels}", "-gravity", "center", "-extent",
                                f"{pixels}x{pixels}", str(path)], check=True)
            replacements[name] = path

    raster.unlink()

    with output.open("wb") as branded:
        directories = {str(parent) for name in replacements for parent in Path(name).parents
                       if str(parent) != "."}
        for line in metadata[:-2]:
            if line.startswith(b"#") or not line.strip():
                branded.write(line)
                continue
            fields = line.split(maxsplit=6)
            name = fields[0].decode(errors="surrogateescape")
            if fields[1] == b"D":
                directories.discard(name)
            if name in replacements and fields[1] in (b"R", b"S", b"L", b"F"):
                continue
            branded.write(line)
        for name in sorted(directories):
            branded.write(f"{name} d 755 0 0\n".encode())
        for name, path in sorted(replacements.items()):
            if path.is_symlink():
                branded.write(f"{name} s 777 0 0 {path.readlink()}\n".encode())
                continue
            command = "cat " + shlex.quote(str(path.resolve()))
            mode = 0o755 if path.stat().st_mode & 0o111 else 0o644
            branded.write(f"{name} f {mode:o} 0 0 {command}\n".encode())
        branded.writelines(metadata[-2:])
        shutil.copyfileobj(original, branded, 1024 * 1024)
