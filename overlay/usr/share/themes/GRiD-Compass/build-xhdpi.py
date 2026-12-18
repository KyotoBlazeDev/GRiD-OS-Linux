#!/usr/bin/env python3
"""Build the 2× Xfwm4 theme in the supplied output directory."""

import argparse
from pathlib import Path
import re

SOURCE = Path(__file__).resolve().parent / "xfwm4"
SCALE = 2


def scale_xpm(source, destination):
    lines = source.read_text().splitlines()
    width, height, palette_size, chars_per_pixel = map(int, lines[2][1:-2].split())
    palette_end = 3 + palette_size
    rows = []
    for line in lines[palette_end : palette_end + height]:
        row = line.split('"')[1]
        scaled = "".join(
            row[index : index + chars_per_pixel] * SCALE
            for index in range(0, len(row), chars_per_pixel)
        )
        rows.extend([scaled] * SCALE)

    header = f'"{width * SCALE} {height * SCALE} {palette_size} {chars_per_pixel}",'
    prefix = "\n".join([*lines[:2], header, *lines[3:palette_end]])
    destination.write_text(prefix + "\n" + ",\n".join(f'"{row}"' for row in rows) + "\n};\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="GRiD-Compass-xhdpi theme directory")
    output = parser.parse_args().output / "xfwm4"
    output.mkdir(parents=True, exist_ok=True)

    for path in sorted(SOURCE.glob("*.xpm")):
        scale_xpm(path, output / path.name)

    dimensions = re.compile(
        r"^((?:button_offset|button_spacing|frame_border_top|maximized_offset|"
        r"title_horizontal_offset|title_vertical_offset_(?:active|inactive))=)(-?\d+)$",
        re.MULTILINE,
    )
    config = (SOURCE / "themerc").read_text()
    config = dimensions.sub(lambda m: f"{m[1]}{int(m[2]) * SCALE}", config)
    (output / "themerc").write_text(config)


if __name__ == "__main__":
    main()
