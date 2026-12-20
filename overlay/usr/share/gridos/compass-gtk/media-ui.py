#!/usr/bin/python3
"""Temporary GTK frontend for the existing removable-media operations."""
import argparse
import ctypes
from pathlib import Path
from threading import Thread

import gi
import media

parser = argparse.ArgumentParser()
parser.add_argument('--gtk', choices=['3', '4'], default='3')
parser.add_argument('--media', choices=['duplicate', 'initialize'], required=True)
args = parser.parse_args()
version = args.gtk + '.0'
four = args.gtk == '4'
gi.require_version('Gtk', version)
gi.require_version('Gdk', version)
from gi.repository import Gtk, Gdk, Gio, GLib, GdkPixbuf, Pango

root = Path(__file__).resolve().parent
share = root.parent.parent
loop = GLib.MainLoop()
fontconfig = ctypes.CDLL("libfontconfig.so.1")
font = share / 'fonts/truetype/gridos/Compass1101Extended.ttf'
fontconfig.FcConfigAppFontAddFile(None, bytes(font))
win = Gtk.Window(title='Initialize Media' if args.media == 'initialize' else 'Duplicate Media')
win.set_resizable(False)


def media_in_progress(*_):
    return page.busy


if four:
    def close_window(*_):
        if media_in_progress():
            return True
        loop.quit()
        return False

    win.connect('close-request', close_window)
else:
    win.connect('delete-event', media_in_progress)
    win.connect('destroy', lambda *_: loop.quit())
theme = share / 'themes/GRiD-Compass' / ('gtk-' + version) / 'gtk.css'
for path in (theme, root / 'menu.css'):
    css = Gtk.CssProvider()
    css.load_from_path(str(path))
    if four:
        Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), css, 800)
    else:
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), css, 800)


def put(parent, child, name=None):
    if name:
        child.set_name(name)
    if four:
        parent.append(child)
    else:
        parent.add(child)
    return child


def label(parent, value='', align=0):
    return put(parent, Gtk.Label(label=value, xalign=align))


class MediaForm(Gtk.Box):
    def __init__(self, formatting):
        super().__init__(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.formatting = formatting
        self.busy = False
        self.detected = {}
        self.set_size_request(640, 480)
        put(self, Gtk.Label(label='Initialize Media' if formatting else 'Duplicate Media', xalign=0))
        put(self, Gtk.Box(vexpand=True))
        label(self, 'Partition' if formatting else 'Source medium')
        self.devices = put(self, Gtk.ComboBoxText())
        if formatting:
            label(self, 'Filesystem')
            self.filesystem = put(self, Gtk.ComboBoxText())
            self.filesystem.append('vfat', 'FAT')
            self.filesystem.append('ext4', 'ext4')
            self.filesystem.set_active(0)
        self.action = put(self, Gtk.Button(label='Format partition…' if formatting else 'Save image…'))
        self.action.connect('clicked', self.choose_action)
        self.devices.connect('changed', lambda *_: self.update_controls())
        self.refresh = put(self, Gtk.Button(label='Retrieve devices'))
        self.refresh.connect('clicked', lambda *_: self.retrieve())
        self.back = put(self, Gtk.Button(label='Close'))
        self.back.connect('clicked', lambda *_: win.close())
        self.status = put(self, Gtk.Label(wrap=True, justify=Gtk.Justification.CENTER), 'media-status')

    def update_controls(self):
        self.devices.set_sensitive(not self.busy)
        self.action.set_sensitive(not self.busy and self.devices.get_active_id() is not None)
        self.refresh.set_sensitive(not self.busy)
        self.back.set_sensitive(not self.busy)
        if self.formatting:
            self.filesystem.set_sensitive(not self.busy)

    def work(self, message, task, complete):
        self.busy = True
        self.status.set_text(message)
        self.update_controls()

        def finish(result, error):
            self.busy = False
            if error:
                self.status.set_text(error)
            else:
                complete(result)
            self.update_controls()
            return False

        def worker():
            try:
                result = task()
            except (GLib.Error, OSError) as error:
                GLib.idle_add(finish, None, str(error))
            else:
                GLib.idle_add(finish, result, None)

        Thread(target=worker, daemon=True).start()

    def retrieve(self, notice=None):
        self.devices.remove_all()
        self.detected.clear()

        def complete(objects):
            self.detected = objects
            for path, interfaces in sorted(objects.items()):
                if media.eligible(objects, path, self.formatting):
                    block = interfaces[media.BLOCK]
                    name = media.device_name(block)
                    size = GLib.format_size(block['Size'])
                    kind = block['IdType'] or 'unformatted'
                    self.devices.append(path, f'{name}  {size}  {kind}')
            if self.devices.get_model().iter_n_children(None):
                self.status.set_text(notice or 'Select a device and confirm.')
            else:
                empty = ('No eligible USB partitions. Internal, in-use and ext4 media are protected.'
                         if self.formatting else 'No medium to duplicate.')
                self.status.set_text(f'{notice}\n{empty}' if notice else empty)

        self.work('Retrieving list of devices…',
                  lambda: media.devices(Gio.bus_get_sync(Gio.BusType.SYSTEM)), complete)

    def choose_action(self, *_):
        path = self.devices.get_active_id()
        if self.busy or path is None:
            return
        expected = media.identity(self.detected, path)
        block = self.detected[path][media.BLOCK]
        name = media.device_name(block)
        if self.formatting:
            filesystem = self.filesystem.get_active_id()
            dialog = Gtk.Dialog(title='Confirm partition format', transient_for=win, modal=True)
            put(dialog.get_content_area(), Gtk.Label(
                label=f'Erase {name} ({GLib.format_size(block["Size"])}) and format it as '
                      f'{self.filesystem.get_active_text()}?', wrap=True, margin_top=12,
                margin_bottom=12, margin_start=12, margin_end=12))
            dialog.add_button('Cancel', Gtk.ResponseType.CANCEL)
            dialog.add_button('Erase and format', Gtk.ResponseType.OK)
            dialog.set_default_response(Gtk.ResponseType.CANCEL)

            def response(widget, code):
                widget.destroy()
                if code == Gtk.ResponseType.OK:
                    self.work(f'Formatting {name}…',
                              lambda: media.perform(path, expected, filesystem, None), self.retrieve)

            dialog.connect('response', response)
            if not four:
                dialog.show_all()
            dialog.present()
        else:
            chooser = Gtk.FileChooserNative.new('Save media image', win, Gtk.FileChooserAction.SAVE,
                                                'Save image', 'Cancel')
            chooser.set_current_name(Path(name).name + '.img')

            def response(widget, code):
                file = widget.get_file() if code == Gtk.ResponseType.ACCEPT else None
                destination = file.get_path() if file else None
                widget.destroy()
                if destination:
                    self.work(f'Copying {name} to image…',
                              lambda: media.perform(path, expected, None, destination), self.status.set_text)
                elif code == Gtk.ResponseType.ACCEPT:
                    self.status.set_text('Choose a local folder for the image.')

            chooser.connect('response', response)
            chooser.show()



page = MediaForm(args.media == 'initialize')
if four:
    win.set_child(page)
    controller = Gtk.EventControllerKey()
    controller.connect('key-pressed', lambda _, code, __, ___: dismiss(code))
    win.add_controller(controller)
else:
    win.add(page)
    win.connect('key-press-event', lambda _, event: dismiss(event.keyval))
    win.show_all()


def dismiss(code):
    if code == Gdk.KEY_Escape and not page.busy:
        win.close()
        return True
    return False


win.present()
page.retrieve()
loop.run()
