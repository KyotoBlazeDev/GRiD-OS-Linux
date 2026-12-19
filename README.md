# GRiD-OS

GRiD-OS is an amd64 live system built from **Debian** 13.8 Xfce. Start **GRiD-OS Live** from the boot menu. Xfce uses the GRiD-Compass theme and GRiD Wallpaper, and opens GRiD Compass GTK at sign-in. Open **GRiD Executive** from the desktop, the Applications menu, or the Executive file in the Compass GTK Programs list. Scroll or use the arrow keys in the application list, then press Enter or double-click to open a selection. Type in the search box to filter installed desktop entries. Press F1 or Ctrl+? for Executive Help. Ctrl acts as CODE, so Ctrl+Enter confirms the selected application and Ctrl+Esc clears the search. Executive flags known administrator launchers such as GUFW before opening them. The desktop authentication agent handles any password prompt. **Install GRiD-OS** opens the Calamares graphical installer.

Compass program labels include the Linux application they open. **Do (Bash)** opens Development Executive, also the Xfce default terminal. The terminal takes its title and prompt cues from the [Compass-Emu reference](https://github.com/ConventionalMemories/Compass-Emu). Its default font is Compass 1101 Extended from the local Vector-W8-GTK theme. APT installs required dependencies by default.

[Project support and issues](https://github.com/KyotoBlazeDev/GRiD-OS-Linux/issues) · [Source on main](https://github.com/KyotoBlazeDev/GRiD-OS-Linux/tree/main)

## Showcase

| Compass 1101 in MAME | Compass GTK in QEMU |
| --- | --- |
| <img src="assets/showcase/gridmanager-mame.png" width="480" alt="Original amber GRiDManager command menu on a Compass 1101 in MAME"> | <img src="assets/showcase/gridmanager-gtk-qemu.png" width="480" alt="GRiDManager command menu in Compass GTK on the GRiD-OS live desktop in QEMU"> |

## Build

Use the **Debian** 13.8 amd64 Xfce live ISO and install the build dependencies `xorriso`, `squashfs-tools`, `imagemagick` (with the `magick` command), and `python3`. The build runs as a regular user.

```sh
./scripts/build-iso.sh "$HOME/Downloads/debian-live-13.8.0-amd64-xfce.iso"
cd dist
sha256sum -c GRiD-OS-13-amd64.iso.sha256
```

## Compass 1101

Install **Debian**'s `mame` package, then choose **Compass 1101** in Executive. Select the directory holding the MAME `grid1101.zip` or `grid1101/` ROM set and a compatible `.bubble` image. Use a working copy of the bubble image so you can keep the original. Firmware and bubble images are supplied separately. The Linux Executive is an original GTK/Xfce application launcher inspired by the Compass.

The local MAME run verified that the Compass file selector scrolls past the visible rows and that the Programs folder contains Executive. In Compass GTK, type a subject or program prefix into the active field, or navigate with the arrow keys, Page Up, Page Down, or the mouse wheel in Programs. Enter confirms the selection.

[MAME GRiD Compass driver notes](https://wiki.mamedev.org/index.php/Driver:Gridcomp)

## Logo credit

GRiD logo by Grid Systems Corporation, public domain, via Wikimedia Commons. [GRiD.svg](https://commons.wikimedia.org/wiki/File:GRiD.svg)

## **Debian** trademark

**Debian** is a registered trademark of Software in the Public Interest, Inc. GRiD-OS is an independent derivative. The **Debian** project does not sponsor or endorse it. [**Debian** trademark policy](https://www.debian.org/trademark)

GRiD Compass GTK is sourced from the local GRID-Compass-GTK project. Its theme license and source notes are included with the live system.

The desktop G icon is cropped from the local Compass GRUB theme’s startup artwork.

## Compass applications and help

The Help page ends with the running Linux kernel, distribution and GTK versions, plus package versions for installed Compass companion apps.

**MediaRepair (GNOME Disks)** opens the disk utility, where you can select a volume and check or repair a supported filesystem. Live-build includes `gnome-disk-utility`. Images made with `scripts/build-iso.sh` inherit the base ISO packages. If Disks is absent, install it with `sudo apt install gnome-disk-utility`. [GNOME Disks repair guide](https://help.gnome.org/gnome-help/disk-repair.html)

**Duplicate Media** detects removable drives and saves a read-only copy to a new local image file. **Initialize Media** lets you choose FAT or ext4 and confirm formatting an eligible partition on a removable USB drive. Compass excludes entire drives with ext4 volumes and rechecks the selected device before asking UDisks to format it. Internal and in-use drives are also excluded. [UDisks block-device API](https://storaged.org/doc/udisks2-api/latest/gdbus-org.freedesktop.UDisks2.Block.html)

F1 or Ctrl+? opens scrollable Help. In Programs, Printers opens Printer Settings, GRiDPrint opens Writer, GRiDWrite opens Mousepad, GRiDPlan opens Calc, and GRiDPlot opens Draw. The Programs catalog follows the Compass file form and uses documented Compass application names. [GRiD Compass Owner’s Guide](https://www.klyball.com/GriD/_GRiD%20Compass%20Owners%20Guide.pdf#page=40), [GRiD Compass 1101 software reference](https://oldcomputers.net/grid1101.html)
