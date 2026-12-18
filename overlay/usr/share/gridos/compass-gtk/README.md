# GRiD Compass 1101

![Startup](startup.png)
![Interactive GTK menu](menu.png)

Run `./compass.py` for GTK 3 or `./compass.py --gtk 4` for GTK 4.
Debian packages include python3-gi, libfontconfig1 and gir1.2-gtk-3.0 or
gir1.2-gtk-4.0. The preview loads its font and theme locally.

Any key skips the splash. Use `--menu` to start at the Subject prompt.
Press Down and Enter to choose Programs. Move through the list to update
Title and Kind. Press Enter to open Kind. Accept the current value with
Enter or choose Com, Run or Sign-on. Press Enter again at Password to
preview GTK controls. Mouse users can click a choice or confirm with the
amber footer. Esc resets the form or dismisses help and errors.

![Kind selection in MAME](assets/kind.png)

The selected subject, selected file and Kind references came from a
GRiD 1101 MAME session on 16 December 2026. The demo covers the visible
file list and the form sequence. It does not implement the full OS.

Press F1 or ? for the original CODE-? help screen. F2 replays startup.
Confirming a blank selection shows system error 34. F3 previews this error.
Use Esc or move the selection to dismiss it.

This is a theme demonstration. Every file opens the same control gallery.
No GRiD programs run and the Password prompt collects no input. The date
and clock are live. The selector, prompt outlines, footer and help use
original MAME pixels. The rows and file details use the ROM font.

## GRUB startup menu

The [GRUB theme](grub/README.md) includes a bottom-right activity indicator,
a QEMU preview and separate setup instructions. The GTK installer leaves
the bootloader unchanged.

## Desktop theme

![GTK 3 widgets, sample panel buttons and Xfwm4 frame](assets/gtk3-xfwm.png)
![GTK 4 controls](assets/gtk4.png)

The theme uses black surfaces, amber file selections with a notched edge,
outlined fields and an inverted status bar. Xfwm4 uses an amber active
title strip and a black inactive title strip. The GTK 3 panel stylesheet
styles existing panel items without moving plugins or replacing icons.

## Xfce installation

Run `sh install.sh` from the extracted package. Select GRiD-Compass under
Appearance → Style. In Window Manager → Style choose GRiD-Compass for 1× or
GRiD-Compass-xhdpi for 2×. For matching window titles, choose Compass 1101
in Window Manager. The font is clearest at multiples of 10 pixels.
The panel CSS loads with GTK 3. Applications using their own styles may
override the theme. The installer leaves existing selections intact.

To uninstall, switch back to the previous style and title font. Remove the
GRiD-Compass and GRiD-Compass-xhdpi folders under ~/.local/share/themes
and adjust the path for XDG_DATA_HOME. Keep the font if it was already installed.
The installer preserves existing theme folders and reuses an identical font.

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
