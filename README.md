# GRiD-OS

GRiD-OS is an amd64 live system built from **Debian 13 Trixie** Xfce. Debian 14 Forky is the planned follow-up after its official stable release. [Debian release status](https://www.debian.org/releases/) Start **GRiD-OS Live** from the boot menu. Xfce uses the GRiD-Compass theme and GRiD Wallpaper, and opens GRiD Compass GTK at sign-in. Open **GRiD Executive** from the desktop, the Applications menu, or the Executive file in the Compass GTK Programs list. Type a title to filter installed applications. Executive selects an exact title first, then a title that starts with what you typed. Use Up, Down, Page Up, or Page Down to move through the list, then press Enter or double-click to launch. Press Esc from the list to return to the title field. Press F1 or Ctrl+? for Executive Help. Ctrl acts as CODE, so Ctrl+Enter confirms the selected application and Ctrl+Esc clears the search. Executive flags known administrator launchers such as GUFW before opening them. The desktop authentication agent handles any password prompt. **Install GRiD-OS** opens the Calamares graphical installer.

Compass program labels include the Linux application they open. **Do (Bash)** opens Development Executive, also the Xfce default terminal. The terminal takes its title and prompt cues from the [Compass-Emu reference](https://github.com/ConventionalMemories/Compass-Emu). Its default font is Compass 1101 Extended from the local Vector-W8-GTK theme. APT installs required dependencies by default.

[Project support and issues](https://github.com/KyotoBlazeDev/GRiD-OS-Linux/issues) · [Source on main](https://github.com/KyotoBlazeDev/GRiD-OS-Linux/tree/main)

## Showcase

| Compass 1101 in MAME | Compass GTK in QEMU |
| --- | --- |
| <img src="assets/showcase/gridmanager-mame.png" width="480" alt="Original amber GRiDManager command menu on a Compass 1101 in MAME"> | <img src="assets/showcase/gridmanager-gtk-qemu.png" width="480" alt="GRiDManager command menu in Compass GTK on the GRiD-OS live desktop in QEMU"> |

## Build

Use the **Debian** 13.8 amd64 Xfce live ISO and install the build dependencies `xorriso`, `squashfs-tools`, `imagemagick` (with the `magick` command), `python3`, `build-essential`, `pkg-config`, `libgtk-3-dev`, `libgtk-4-dev`, and `libfontconfig-dev`. The build runs as a regular user. The GTK 4 runtime package alone does not
supply the headers or the `gtk4.pc` build metadata. If the preflight reports
that GTK 4 is missing, install its development package on the build host.

```sh
sudo apt install libgtk-4-dev
```

```sh
./scripts/build-iso.sh "$HOME/Downloads/debian-live-13.8.0-amd64-xfce.iso"
cd dist
sha256sum -c GRiD-OS-13-amd64.iso.sha256
```

## Fullscreen and keyboard controls

Compass and Executive open fullscreen. Press **F11** to switch
between fullscreen and windowed mode. The live session shows this shortcut
so you can reach the installer on the desktop. Compass centers its 640 × 480 form
when fullscreen. In the C edition, **F5** sorts by Device, **F6** by Title,
**F7** by Subject, and **F8** by Kind. Equal values sort by title. The
Programs form currently has one device and one subject. Executive stays
open underneath launched desktop applications so Xfce can restore focus
when their windows close.

In the C Compass file forms, **F9** toggles Historical Mode. It hides the
parenthetical Linux app labels and keeps each entry’s launch target.
Start with `grid-compass --menu --historical` to open in that mode.
Confirm **GRiD 53**, **GRiD 64**, or **GRiD 80** in Programs to select a
larger, default, or smaller form font for the current session.

## Compass display options

The native Compass starts fullscreen with a centered 640×480 canvas (2×).
Choose a 320×240 canvas (1×) and the strict amber palette together or
independently. For example:

```sh
grid-compass --gtk 4 --menu --scale 1 --amber
```

Omit `--gtk 4` to use GTK 3. Press F11 for a window at the selected canvas
size. The palette applies to Compass and its in-process controls.
Desktop decorations, system authentication and file picker portals, and
applications launched from Compass use their own themes.

## Choose a language edition

The Xfce Applications menu lists C and Python editions of Compass and
Executive. The live session starts **GRiD Compass (C)**. From a terminal,
run `grid-compass-python --menu` or `grid-executive-python` to launch the
Python editions. The Programs form opens the Executive from the same
language edition. The Python Executive uses GTK 3. Python Compass defaults
to GTK 3 and also accepts `--gtk 4` when `gir1.2-gtk-4.0` is installed.

## Compass and Executive development

Compass and Executive use shared C logic with separate GTK 3 and GTK 4 builds.
Run `make` to build both and `make test` to run the core tests. With Xvfb,
xauth and xdotool installed, run `xvfb-run -a ./tests/executive-keyboard.sh`
to test the keyboard paths in both builds. The live ISO opens GTK 3 by
default. Run `grid-executive --gtk 4` or `grid-compass --gtk 4 --menu` for GTK 4.
Run `xvfb-run -a ./tests/compass-keyboard.sh` to check both Compass builds.
Run `xvfb-run -a dbus-run-session -- ./tests/media-keyboard.sh` to test the
media dialogs on both GTK versions using a private synthetic UDisks service.
With xfwm4, xprop and xmessage installed, run
`xvfb-run -a dbus-run-session -- ./tests/session-keyboard.sh`
to verify fullscreen and Executive focus return. Run
`xvfb-run -a ./tests/compass-catalog.sh` to check catalog row bounds, Historical
Mode, and font switching on both GTK versions.
Run `xvfb-run -a ./tests/compass-display.sh` for the display geometry and palette tests.

See the [Compass 1101 behavior audit](docs/compass-1101-behavior.md) for the
historical evidence and modern mappings.

## Compass 1101

Install **Debian**'s `mame` package, then choose **Compass 1101** in Executive. Select the directory holding the MAME `grid1101.zip` or `grid1101/` ROM set and a compatible `.bubble` image. Use a working copy of the bubble image so you can keep the original. Firmware and bubble images are supplied separately. The original Owner’s Guide lists Executive under the Programs subject with kind Run. GRiD-OS applies that file-form workflow to a GTK/Xfce launcher for Linux applications. Ctrl as CODE and F1 for Help are mappings for modern keyboards. [GRiD Compass Owner’s Guide, p. 30](https://www.klyball.com/GriD/_GRiD%20Compass%20Owners%20Guide.pdf#page=40)

The local MAME run verified that the Compass file selector scrolls past the visible rows and that the Programs folder contains Executive. In Compass GTK, type a subject or program prefix into the active field, or navigate with the arrow keys, Page Up, Page Down, or the mouse wheel in Programs. Enter confirms the selection.

[MAME GRiD Compass driver notes](https://wiki.mamedev.org/index.php/Driver:Gridcomp)

## Logo credit

GRiD logo by Grid Systems Corporation, public domain, via Wikimedia Commons. [GRiD.svg](https://commons.wikimedia.org/wiki/File:GRiD.svg)

## **Debian** trademark

**Debian** is a registered trademark of Software in the Public Interest, Inc. GRiD-OS is an independent derivative. The **Debian** project does not sponsor or endorse it. [**Debian** trademark policy](https://www.debian.org/trademark)

GRiD Compass GTK is sourced from the local GRID-Compass-GTK project. Its theme license and source notes are included with the live system.

The desktop G icon is cropped from the local Compass GRUB theme’s startup artwork.

## Provenance, trademarks, and asset review

GRiD-OS-Linux does not distribute proprietary GRiD Compass boot ROMs (`grid1101`) or GRiD-OS `.bubble` images; users must supply those separately for MAME. While no public enforcement assertions by AST or Samsung have been documented for legacy GRiD assets, that alone does not establish redistribution rights—ROM-derived fonts, historical GRiD-OS captures, and trademark usage remain subject to independent review. See [TRADEMARKS.md](TRADEMARKS.md) for details.

## Compass applications and help

**@SystemErrors** shows failed system units and up to 100 system journal
errors from this boot. It starts with the current user’s access. Press A
then Enter to request administrator journal access through the desktop
polkit agent. The elevated command is a fixed, read-only journal query
with its pager disabled. System Errors is also available from Xfce’s
Applications menu.

**GRiDManager Usage** opens a bottom amber strip with a snapshot of Linux memory in MiB. Select Usage and press Enter, or press Ctrl+U from Commands. Application counts active and inactive pages on the anonymous LRU lists, including swap-backed shared memory. Data counts the separate active and inactive file-backed lists. Free is unused RAM. System is the remaining usable RAM after those categories. The totals reconcile in KiB before each value is rounded down for display. An inconsistent sample shows an unavailable message. Press Esc or Enter to return to Commands.

The Help page ends with the running Linux kernel, distribution and GTK versions, plus package versions for installed Compass companion apps.

**MediaRepair (GNOME Disks)** opens the disk utility, where you can select a volume and check or repair a supported filesystem. Live-build includes `gnome-disk-utility`. Images made with `scripts/build-iso.sh` inherit the base ISO packages. If Disks is absent, install it with `sudo apt install gnome-disk-utility`. [GNOME Disks repair guide](https://help.gnome.org/gnome-help/disk-repair.html)

**Duplicate Media** reads a removable drive through an exclusive read-only handle and saves a raw image to a new local file. The C edition publishes the image only after the full copy succeeds. **Initialize Media** lets you choose FAT or ext4 and confirm formatting an eligible partition on a removable USB drive. Compass excludes entire drives with ext4 volumes and rechecks the selected device before asking UDisks to format it. Internal and in-use drives are also excluded. [UDisks block-device API](https://storaged.org/doc/udisks2-api/latest/gdbus-org.freedesktop.UDisks2.Block.html)

F1 or Ctrl+? opens scrollable Help. In Programs, Printers opens Printer Settings, GRiDPrint opens Writer, GRiDWrite opens Mousepad, GRiDPlan opens Calc, and GRiDPlot opens Draw. The Programs catalog follows the Compass file form and uses documented Compass application names. [GRiD Compass Owner’s Guide](https://www.klyball.com/GriD/_GRiD%20Compass%20Owners%20Guide.pdf#page=40), [GRiD Compass 1101 software reference](https://oldcomputers.net/grid1101.html)
