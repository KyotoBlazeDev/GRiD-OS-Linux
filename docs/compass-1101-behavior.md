# Compass 1101 behavior audit

Behavior observed with one CCOS build or bubble image applies to that
configuration until corroborated elsewhere.

| Workflow | Evidence | GRiD-OS behavior and remaining work |
| --- | --- | --- |
| Run Executive | The Owner’s Guide lists Executive as kind Run in the Programs subject. | Retain the Programs entry and Xfce launchers. The title finder launches Linux desktop entries. The native file form goes through Subject, Title and Kind. Linux launches do not display a Password input. |
| Choose a file | Executive 36.1.13 Help identifies Device, Subject, Title, and Kind and says Password is optional. The captured Kind screen offers choices, and the Programs selector scrolls past visible rows. | Preserve the form terminology and arrow-driven selection. Linux Kind is read-only at confirmation. Exact and prefix ranking, description filtering, Page keys, and mouse activation are modern mappings. |
| Help and confirmation | Executive 36.1.13 Help documents Return advancing through fields, arrow keys moving the highlight, and Esc returning from Help. The File Form footer names CODE-? for Help. | Enter runs a desktop entry. Ctrl maps to CODE. Ctrl+Enter, Ctrl+Esc, Ctrl+? and F1 are Linux controls. F5–F8 sorting and F11 fullscreen are modern shortcuts. |
| @SystemErrors | The selected File Form capture lists @SystemErrors with kind Text. | The Linux entry opens failed-unit status and current-boot system journal errors. Optional access through desktop polkit is a modern adaptation. |
| GRiDManager Usage | The MAME capture shows System, Application, Data and Free at the bottom in an amber strip. The legend gives units in thousands of characters. | The current manager reports Linux RAM in MiB. The C and Python managers use distinct Linux LRU categories and a residual System bucket. See the accounting notes below. |
| Authentication | The Owner’s Guide describes GRiDManager sign-on for GRiD Central and GRiD Server. The MAME Password step needs further verification. | The Executive warning collects no credentials. The desktop agent handles privileged prompts. GRiDManager exposes Usage, Quit and Cancel, with the historical sign-on commands recorded here for later networking research. |
| Original execution | The MAME driver models the Compass 1101 with documented limitations. | The optional MAME launcher takes locally supplied firmware and a bubble image. Disk-image and networking work is separate. |

- [GRiD Compass Owner’s Guide, software requirements](https://www.klyball.com/GriD/_GRiD%20Compass%20Owners%20Guide.pdf#page=40)
- [MAME Compass driver notes](https://wiki.mamedev.org/index.php/Driver:Gridcomp)
- [MAME Compass driver source](https://github.com/mamedev/mame/blob/master/src/mame/gridcomp/gridcomp.cpp)
- [Provenance notes for existing captures and assets](../overlay/usr/share/gridos/compass-gtk/README.md)

## Fullscreen session cross-check

The original [keyboard diagram][keyboard] shows dedicated arrow keys and
separate CTRL and CODE keys. The [Executive Help capture][help], labeled
Executive 36.1.13 and GRiD-OS 3.1.0, documents the choices and navigation
above. The [selected file][selected] and [Kind choices][kind] captures show
an amber selection strip and a matching footer. Help describes Programs as
reserved for GRiD software in that version. The Linux catalog uses it for
Linux applications and companion tools.

F5–F8 sorting, F11 window/fullscreen switching, themed GTK modal dialogs,
and focus return through Xfce are modern behavior. The sources reviewed
leave original sorting commands and the application-exit sequence
unverified. The Owner’s Guide refers readers to *Getting Started with the
GRiD Compass* for operating-system keyboard behavior. The Science Museum
Group also catalogs a copy of the *Management Tools Reference*.

[keyboard]: https://www.klyball.com/GriD/_GRiD%20Compass%20Owners%20Guide.pdf#page=19
[help]: ../overlay/usr/share/gridos/compass-gtk/assets/help.png
[selected]: ../overlay/usr/share/gridos/compass-gtk/assets/selected.png
[kind]: ../overlay/usr/share/gridos/compass-gtk/assets/kind.png

- [Science Museum Group collection record](https://collection.sciencemuseumgroup.org.uk/objects/co8357858/grid-compass-laptop-computer-1982-1990-laptop-computer)

The C Executive reuses existing repository assets. The existing ROM-derived
fonts and artwork still need a redistribution review before release.

## Catalog display

The C file form offers Historical Mode on F9. It presents the underlying
catalog titles and leaves the Linux launch targets in place. The modern view
adds Linux application descriptions in parentheses. GRiD 53, 64, and 80
change the form’s text size for the current session. These are modern size
presets using the project’s Compass font. Original ROM metrics for those
three entries remain unverified. The native Compass `--scale 1` option uses
a 320×240 canvas and `--scale 2` uses a 640×480 canvas. The independent
`--amber` option applies the black and amber palette to text, selection and
controls in the Compass interface.

## Usage accounting on Trixie

- **Application** is Active(anon) plus Inactive(anon). These lists include
  swap-backed shared memory and are a Linux accounting approximation.
- **Data** is Active(file) plus Inactive(file), two separate file-backed lists.
- **Free** is MemFree. MemAvailable includes reclaimable pages and is excluded.
- **System** is the residual after the other three categories are subtracted
  from MemTotal. It includes the kernel and pages outside those LRU lists.

The parser uses each published LRU counter once. It rejects missing, duplicate,
out-of-range, and inconsistent readings. The four buckets reconcile before
rounding. The kernel samples counters sequentially, so the numbers are a
snapshot approximation. The screenshots show real values in whole MiB.

[Linux 6.12 meminfo implementation](https://github.com/torvalds/linux/blob/v6.12/fs/proc/meminfo.c) ·
[Linux 6.12 LRU classes](https://github.com/torvalds/linux/blob/v6.12/include/linux/mmzone.h)

## Removable media

Initialize Media and Duplicate Media are modern Linux operations. Both C
builds use a shared UDisks backend. The separate Python edition keeps its
PyGObject tools.

Initialize Media offers FAT and ext4 for eligible removable USB data
partitions. It requires explicit confirmation and rechecks the chosen
partition and the entire drive before requesting UDisks authorization.
Internal, read-only, mounted, ext4, swap, crypto, RAID and held devices
stay protected. The app refreshes the list after a format attempt so a retry
uses fresh device information.

Duplicate Media obtains a read-only exclusive descriptor from UDisks,
checks its block device identity and size, and saves a raw image. It
publishes a completed image without replacing any existing path, including
a symlink, and cleans up incomplete copies. The local destination filesystem
must support hard links. This does not interpret GRiD disk or bubble-memory
formats.

The GTK media tests use a synthetic UDisks service on a private D-Bus
session. They cover discovery and keyboard cancellation of the format
confirmation and save dialog without calling either device operation.
Core tests exercise eligibility, identity changes, exact copies, existing
output paths and short-read cleanup.

[UDisks block-device API](https://storaged.org/doc/udisks2-api/latest/gdbus-org.freedesktop.UDisks2.Block.html)
