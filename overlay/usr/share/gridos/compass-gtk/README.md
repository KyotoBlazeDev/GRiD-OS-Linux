# GRiD Compass file forms

Run `grid-compass --menu` for GTK 3 or `grid-compass --gtk 4 --menu` for GTK 4.
Run `grid-compass-python --menu` for the Python edition.
Choose Programs and then a title. Type a prefix or use the arrow, Page, or
Tab keys. Enter confirms Subject, Title, and Kind. Press F1 or Ctrl+? for help.

Select GRiDManager and confirm Kind to open Commands. Ctrl+U or Enter on
Usage shows the memory strip. Esc returns to Commands. The existing
removable-media frontend runs separately.

The notes below describe the provenance of the assets from the earlier GTK
preview. They are reference material for the native application.

## Sources and rebuilding

Adapted on 15 December 2026 from Vector-W8-GTK-Theme. The GTK styles, Xfce
panel rules, Xfwm frames and frame builder retain the upstream LGPL 2.1
license in GRiD-Compass/LICENSE. Changes include the black and amber palette,
font, selection states, and theme metadata. Rebuild HiDPI frames with
`python3 GRiD-Compass/build-xhdpi.py GRiD-Compass-xhdpi`.

The supplied startup PNG and MAME Compass 1101 display use #F6A900 and
#000000. The files in assets come from the 15 December 2026 screenshots
at 21-00-33 (subjects), 21-15-41 (files), 21-17-23 (password), 21-18-59 (help) and 21-20-01
(error). Each 652×544 window contains a 640×480 display at (6,58).
Every second pixel recovers its 320×240 raster.

## Compass 1101 ROM font, version 2

![BIOS glyph table in hexadecimal order](assets/rom-font.png)

All 222 slots come from bios1101_0_25.bin, SHA-1
4c52c62fa9bc2f9a9a0a1e7f3beddef6809b9eed. The bitmap at 0x3358
has eight scanlines of 222 bytes each, high bit first. The six high bits
form a glyph row. Two lines of spacing give a 6×10 text cell.
The font includes the original blank space and no hand-drawn replacements.

Printable ASCII uses standard keyboard codes. Extended Unicode aliases are
visual interpretations. For exact access use U+E000 plus the hexadecimal
slot number from the chart, through U+E0DD. For example U+E041 is A.
This is the BIOS repertoire, not a full Unicode typeface.

Rebuild and verify with Pillow and FontTools installed using
`python3 extract-font.py /path/to/bios1101_0_25.bin`.
The script compares all rendered slots at 40 px against the source bits.
The BIOS itself is not included.

If the earlier font is installed, replace Compass1101.ttf under
~/.local/share/fonts/GRiD-Compass and refresh the font cache with
`fc-cache -f`. Restart applications using the font.
