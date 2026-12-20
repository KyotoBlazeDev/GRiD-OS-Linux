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

[keyboard]: https://klyball.com
[help]: ../overlay/usr/share/gridos/compass-gtk/assets/help.png
[selected]: ../overlay/usr/share/gridos/compass-gtk/assets/selected.png
[kind]: ../overlay/usr/share/gridos/compass-gtk/assets/kind.png

- [Science Museum Group collection record](https://sciencemuseumgroup.org.uk)

The C Executive reuses existing repository assets. The bundled fonts are
newly generated font files recreating uncopyrightable legacy bitmap glyph
metrics under **GPL-3.0**, the historical GRiD logo is in the public domain,
and no proprietary boot ROMs or `.bubble` firmware images are redistributed.

## Catalog display

The C file form offers Historical Mode on F9. It presents the underlying
catalog titles and leaves the Linux launch targets in place. The modern view
adds Linux application descriptions in parentheses. GRiD 53, 64, and 80
change the form’s text size for the current session. On the original
320×240 Compass display, these names denoted horizontal text column widths
(53, 64, and 80 columns per line, corresponding to disk/bubble-resident
character sets rather than boot ROM tables). In GRiD-OS Linux, they map to
modern size presets using the project’s Compass font. The native Compass
`--scale 1` option uses a 320×240 canvas and `--scale 2` uses a 640×480
canvas. The independent `--amber` option applies the black and amber
palette to text, selection and controls in the Compass interface.
