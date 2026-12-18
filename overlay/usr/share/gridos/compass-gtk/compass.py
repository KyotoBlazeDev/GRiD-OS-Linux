#!/usr/bin/python3
"""GRiD Compass theme preview for GTK 3 and 4."""
import argparse
import ctypes
from datetime import datetime
from pathlib import Path
from platform import release
from subprocess import PIPE, DEVNULL, run
from threading import Thread

import gi
import media

parser = argparse.ArgumentParser()
parser.add_argument('--gtk', choices=['3', '4'], default='3')
parser.add_argument('--menu', action='store_true')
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
win = Gtk.Window(title='GRiD Compass • GTK ' + args.gtk)
win.set_resizable(False)


def media_in_progress(*_):
    return any(page.busy for page in media_pages.values())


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


stack = Gtk.Stack()
if four:
    win.set_child(stack)
else:
    win.add(stack)
pixels = GdkPixbuf.Pixbuf.new_from_file(str(root / 'startup.png'))
pixels = pixels.scale_simple(640, 480, GdkPixbuf.InterpType.NEAREST)
splash = Gtk.Picture.new_for_paintable(Gdk.Texture.new_for_pixbuf(pixels)) if four else Gtk.Image.new_from_pixbuf(pixels)
splash.set_size_request(640, 480)
stack.add_named(splash, 'boot')
programs = [
    ('@SystemErrors', 'Text', 'Xfce Task Manager', 'xfce4-taskmanager.desktop'),
    ('CCOS', 'System', 'Xfce Settings', 'xfce-settings-manager.desktop'),
    ('Common', 'Shared', 'Mousepad', 'org.xfce.mousepad.desktop'),
    ('Do', 'Run Com', 'Bash', 'grid-development-executive.desktop'),
    ('Duplicate Media', 'Run', None, None),
    ('Executive', 'Run', 'GRiD Executive', 'grid-executive.desktop'),
    ('GRiD 53', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 64', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 80', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiDManager', 'Run Sign-on', None, None),
    ('Hard', 'Untyped', 'Thunar', 'thunar.desktop'),
    ('Initialize Media', 'Run', None, None),
    ('MediaRepair', 'Run', 'GNOME Disks', 'org.gnome.DiskUtility.desktop'),
    ('Modem', 'Device', None, None),
    ('PhoneLink', 'Device', None, None),
    ('Screen.Init', 'ScreenImage', 'Desktop Settings', 'xfce-backdrop-settings.desktop'),
    ('ScreenWatch', 'Run', 'Screenshooter', 'xfce4-screenshooter.desktop'),
    ('Serial', 'Device', None, None),
    ('User', 'Profile', 'Session Settings', 'xfce-session-settings.desktop'),
    ('UserSentry', 'Run', 'Task Manager', 'xfce4-taskmanager.desktop'),
    ('Version', 'Run', 'About Xfce', 'xfce4-about.desktop'),
    ('Printers', 'Run', 'Printer Settings', 'system-config-printer.desktop'),
    ('GRiDPrint', 'Run', 'LibreOffice Writer', 'libreoffice-writer.desktop'),
    ('GRiDWrite', 'Run', 'Mousepad', 'org.xfce.mousepad.desktop'),
    ('GRiDPlan', 'Run', 'LibreOffice Calc', 'libreoffice-calc.desktop'),
    ('GRiDPlot', 'Run', 'LibreOffice Draw', 'libreoffice-draw.desktop'),
]
files = [(f"{name} ({app})" if app else name, kind) for name, kind, app, _ in programs]
VISIBLE_ROWS = 12

# Coordinates below are in 320 x 240 display pixels.
def picture(asset, rect):
    x, y, w, h = rect
    source = GdkPixbuf.Pixbuf.new_from_file(str(root / 'assets' / (asset + '.png')))
    pix = source.new_subpixbuf(x, y, w, h).scale_simple(w*2, h*2, GdkPixbuf.InterpType.NEAREST)
    if four:
        return Gtk.Picture.new_for_paintable(Gdk.Texture.new_for_pixbuf(pix))
    return Gtk.Image.new_from_pixbuf(pix)


def help_versions():
    os_name = GLib.get_os_info('NAME') or 'Linux'
    os_version = GLib.get_os_info('VERSION') or GLib.get_os_info('VERSION_ID')
    gtk_version = f'{Gtk.get_major_version()}.{Gtk.get_minor_version()}.{Gtk.get_micro_version()}'
    lines = ['System and application versions',
             ' '.join(filter(None, (os_name, os_version))),
             f'Linux kernel {release()}', f'GTK runtime {gtk_version}']
    debian_version = GLib.get_os_info('DEBIAN_VERSION_FULL')
    if debian_version and GLib.get_os_info('ID') == 'gridos':
        lines.append(f'Debian base {debian_version}')

    packages = {
        'bash': 'Bash',
        'xfce4-session': 'Xfce Session',
        'xfce4-settings': 'Xfce Settings',
        'xfce4-taskmanager': 'Xfce Task Manager',
        'xfce4-screenshooter': 'Xfce Screenshooter',
        'xfdesktop4': 'Xfce Desktop',
        'thunar': 'Thunar',
        'mousepad': 'Mousepad',
        'gnome-disk-utility': 'GNOME Disks',
        'system-config-printer': 'Printer Settings',
        'libreoffice-writer': 'LibreOffice Writer',
        'libreoffice-calc': 'LibreOffice Calc',
        'libreoffice-draw': 'LibreOffice Draw',
    }
    try:
        result = run(['/usr/bin/dpkg-query', '-W',
                      '-f=${Package}\t${Version}\t${db:Status-Status}\n', *packages],
                     stdout=PIPE, stderr=DEVNULL, text=True)
    except FileNotFoundError:
        return '\n'.join(lines)
    installed = {package: version for package, version, status in
                 (line.split('\t') for line in result.stdout.splitlines())
                 if status == 'installed'}
    lines.extend(f'{name} {installed[package]}' for package, name in packages.items()
                 if package in installed)
    return '\n'.join(lines)


help_page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
help_scroll = Gtk.ScrolledWindow(vexpand=True)
help_scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
help_text = Gtk.TextView(editable=False, cursor_visible=False,
                         wrap_mode=Gtk.WrapMode.WORD, left_margin=16,
                         right_margin=16, top_margin=14, bottom_margin=14)
help_text.get_buffer().set_text(
    "Compass File Form\n\n"
    "Choose Programs in the Subject field. Type a subject or title prefix to find an entry. "
    "Use Up and Down to move through the choices, or Page Up and Page Down to move a screen at a time.\n\n"
    "Device     Shows the storage context.\n\n"
    "Subject    Groups related entries. Programs contains the application catalog.\n\n"
    "Title      Identifies the selected entry. Names in parentheses show the Linux app it opens.\n\n"
    "Kind       Shows the historical classification, such as Run or Device.\n\n"
    "Password   Completes the historical form. Linux applications handle their own authentication.\n\n"
    "GRiDManager opens a command menu. Sign-on and Edit Sign-on form open the connection "
    "fields. Sign-off clears the local form directly. The form has no connection service.\n\n"
    "Printers   Opens Printer Settings. GRiDPrint opens Writer, with print options in its File menu.\n\n"
    "MediaRepair opens GNOME Disks. Select a volume and use its menu to check or repair "
    "a supported filesystem.\n\n"
    "Duplicate Media saves removable media to an image file. Initialize Media lists USB "
    "data partitions eligible for manual formatting. Drives with ext4 volumes are protected.\n\n"
    "GRiDWrite opens Mousepad. GRiDPlan opens Calc. GRiDPlot opens Draw.\n\n"
    "Press Enter to confirm the current field. Ctrl+? or F1 opens this help. "
    "Use the arrow keys, Page Up and Page Down, or the mouse wheel to read more.\n\n"
    + help_versions()
)
if four:
    help_scroll.set_child(help_text)
else:
    help_scroll.add(help_text)
put(help_page, help_scroll)
help_footer = Gtk.Button(label="Esc · Return to the File Form")
help_footer.set_name("accept")
help_footer.connect("clicked", lambda _: show_form(help_return_page))
put(help_page, help_footer)
stack.add_named(help_page, 'help')
pages = {}
current = 'subjects'
file_index = 0
file_kind = ''
help_return_page = 'subjects'
boot_timer = 0


class CompassForm(Gtk.Fixed):
    def place(self, widget, x, y, w, h, name):
        widget.set_name(name)
        widget.set_size_request(w*2, h*2)
        self.put(widget, x*2, y*2)
        return widget

    def cell(self, text, x, y, width, align=0):
        return self.place(Gtk.Label(label=text, xalign=align), x, y, width, 10, 'cell')


class SignOnForm(CompassForm):
    instruction = 'Sign-on: Fill in form and confirm'

    def __init__(self):
        super().__init__()
        self.place(Gtk.Box(), 0, 150, 320, 90, 'frame')
        self.place(Gtk.Box(), 1, 168, 318, 1, 'rule')
        self.entries = []
        for index, name in enumerate(('Connection type', 'Company', 'Group', 'User', 'Password')):
            y = 172 + index * 10
            label = self.cell(name, 13, y, 96)
            entry = self.place(Gtk.Entry(width_chars=1), 109, y, 199, 10, 'sign-on-input')
            label.set_mnemonic_widget(entry)
            entry.connect('activate', self.advance, index)
            self.entries.append(entry)
        self.password = self.entries[-1]
        self.password.set_visibility(False)
        self.password.set_input_purpose(Gtk.InputPurpose.PASSWORD)
        self.footer = self.place(Gtk.Button(label=self.instruction), 0, 229, 320, 11, 'accept')
        self.footer.connect('clicked', self.submit)

    def clear(self):
        for entry in self.entries:
            entry.set_text('')
        self.entries[0].set_text('GRiDlink')

    def start(self):
        self.password.set_text('')
        self.footer.set_label(self.instruction)

    def advance(self, _, index):
        if index + 1 < len(self.entries):
            self.entries[index + 1].grab_focus()
        else:
            self.submit()

    def submit(self, *_):
        for entry in self.entries[:-1]:
            if not entry.get_text().strip():
                self.footer.set_label('Fill in the connection and user fields')
                entry.grab_focus()
                return
        self.password.set_text('')
        self.footer.set_label('Sign-on unavailable. No connection service configured.')


class ManagerForm(CompassForm):
    commands = (
        ('', '', 'Sign-on'),
        ('', '', 'Sign-off'),
        ('', '', 'Edit Sign-on form'),
        ('', '', 'Set time'),
        ('', '', 'Assign password'),
        ('', '', 'Add or remove a device'),
        ('', '', 'Select start-up file'),
        ('', '', 'Cancel start-up file'),
        ('', '', 'Change file protection'),
        ('Duplicate', 'D', 'Duplicate files'),
        ('Erase', 'E', 'Erase subjects or files'),
        ('Move', 'M', 'Move files'),
        ('Options', 'O', 'Set system characteristics'),
        ('Quit', 'Q', 'Quit'),
        ('Transfer', 'T', 'Write, Exchange, Print files'),
        ('Usage', 'U', 'Show memory and device usage'),
        ('Cancel', 'Esc', 'Cancel'),
    )
    instruction = 'Commands: Select item and confirm'

    def __init__(self):
        super().__init__()
        self.place(Gtk.Box(), 0, 26, 320, 184, 'frame')
        self.buttons = []
        self.index = 0
        for index, (title, shortcut, description) in enumerate(self.commands):
            row = Gtk.Box()
            for value, width in ((title, 128), (f'Ctrl+{shortcut}' if shortcut else '', 118),
                                 (description, 345)):
                field = Gtk.Label(label=value, xalign=0)
                field.set_size_request(width, -1)
                put(row, field)
            button = self.place(Gtk.Button(), 8, 31 + index * 10, 303, 10, 'file')
            if four:
                button.set_child(row)
            else:
                button.add(row)
            button.connect('clicked', self.clicked, index)
            self.buttons.append(button)
        self.footer = self.place(Gtk.Button(label=self.instruction), 0, 209, 320, 31, 'accept')
        self.footer.connect('clicked', lambda *_: self.run_selected())

    def select(self, index):
        self.buttons[self.index].set_name('file')
        self.index = index % len(self.buttons)
        button = self.buttons[self.index]
        button.set_name('manager-selected')
        button.grab_focus()
        self.footer.set_label(self.instruction)

    def clicked(self, _, index):
        self.select(index)
        self.run_selected()

    def run_selected(self):
        title, _, description = self.commands[self.index]
        if description in ('Sign-on', 'Edit Sign-on form'):
            sign_on.start()
            show_form('sign-on')
        elif description == 'Sign-off':
            sign_on.clear()
            self.footer.set_label('Signed off. Local sign-on fields cleared.')
        elif title in ('Quit', 'Cancel'):
            show_form('files')
        else:
            self.footer.set_label(f'{title or description} is unavailable in Compass GTK.')

    def shortcut(self, code, modifiers):
        if code in (Gdk.KEY_Up, Gdk.KEY_Down):
            self.select(self.index + (1 if code == Gdk.KEY_Down else -1))
        elif code in (Gdk.KEY_Return, Gdk.KEY_KP_Enter, Gdk.KEY_space):
            self.run_selected()
        elif modifiers & Gdk.ModifierType.CONTROL_MASK:
            letter = Gdk.keyval_name(Gdk.keyval_to_upper(code))
            for index, (_, shortcut, _) in enumerate(self.commands):
                if letter and shortcut == letter:
                    self.select(index)
                    self.run_selected()
                    return True
            return False
        else:
            return False
        return True


class FileForm(CompassForm):
    def __init__(self, name, rows, x, width, field_y, field_width):
        super().__init__()
        self.page = name
        self.index = -1
        self.first_row = 0
        self.entry = None
        self.date = self.cell('', 12, 3, 100)
        self.clock = self.cell('', 240, 3, 73, 1)
        self.place(Gtk.Box(), 0, 20, 320, 200, 'frame')
        self.place(Gtk.Box(), 0, 158, 320, 1, 'rule')
        self.place(Gtk.Box(), 1, 21, 318, 1, 'rule')
        # Repeat a clean segment of the field border under the moving caret.
        if name == 'password':
            self.place(picture(name, (90, field_y, 7, 12)), 90, field_y, 7, 12, 'outline')
        else:
            self.place(picture('selected', (90, 182, 2, 12)), 90, field_y, 2, 12, 'outline')
            self.place(picture('files', (97, 182, 211, 12)), 97, field_y, 211, 12, 'outline')
            self.place(picture('files', (100, 182, 5, 12)), 92, field_y, 5, 12, 'outline')
        self.fields = []
        for n, key_name in enumerate(['Device', 'Subject', 'Title', 'Kind', 'Password']):
            self.cell(key_name, 14, 164+10*n, 70)
            widget = self.cell('', 94, 164+10*n, 200)
            widget.set_ellipsize(Pango.EllipsizeMode.END)
            self.fields.append(widget)
        self.fields[0].set_text('Bubble Memory')
        if name != 'subjects':
            self.fields[1].set_text('Programs')
        if name in ('subjects', 'files'):
            field = self.fields[1 if name == 'subjects' else 2]
            field.hide()
            if not four:
                field.set_no_show_all(True)
            self.entry = self.place(Gtk.Entry(), 94, field_y+2, 207, 9, 'field-input')
            self.entry.connect('changed', self.entry_changed)
            self.entry.connect('activate', lambda _: confirm())

        self.buttons = []
        self.rows = rows
        self.strip_x = x
        if rows:
            self.blank = self.place(picture(name, (x, 24, width, 12)), x, 24, width, 12, 'blank')
            self.strip = self.place(Gtk.Box(), x, 34, width, 12, 'strip')
            self.pointer = self.place(picture('selected', (11, 32, 7, 4)), x, 32, 7, 4, 'marker')
            for i, (title, kind) in enumerate(rows):
                button = self.place(Gtk.Button(), x, 36, width, 10, 'file')
                button.set_property('focusable' if four else 'can-focus', False)
                contents = Gtk.Box(spacing=8)
                title_label = Gtk.Label(label=title, xalign=0, hexpand=True,
                                 ellipsize=Pango.EllipsizeMode.END)
                put(contents, title_label)
                if kind:
                    put(contents, Gtk.Label(label=kind, xalign=1))
                if four:
                    button.set_child(contents)
                else:
                    button.add(contents)
                button.connect('clicked', self.click_row, i)
                self.buttons.append(button)
        self.footer = self.place(Gtk.Button(), 0, 219, 320, 21, 'accept')
        self.footer.set_property('focusable' if four else 'can-focus', False)
        self.footer.connect('clicked', lambda *_: confirm())
        if name == 'files':
            if four:
                scroll = Gtk.EventControllerScroll.new(Gtk.EventControllerScrollFlags.VERTICAL)
                scroll.connect('scroll', lambda _, dx, dy: self.scroll_rows(dy))
                self.add_controller(scroll)
            else:
                self.add_events(Gdk.EventMask.SCROLL_MASK | Gdk.EventMask.SMOOTH_SCROLL_MASK)
                self.connect('scroll-event', self.on_scroll)
        self.message()
        pages[name] = self
        stack.add_named(self, name)

    def message(self, error=False):
        if getattr(self, 'error', None) == error:
            return
        self.error = error
        self.footer.set_label('Select a file and confirm or\nSystem error: 34' if error
                              else 'Select a file and confirm or\nPress CODE-? for help')
        self.footer.set_tooltip_text('System error 34. Select a row first.' if error
                                     else 'Confirm selection. Press F1 for help.')

    def on_scroll(self, _, event):
        if event.direction == Gdk.ScrollDirection.UP:
            return self.scroll_rows(-1)
        if event.direction == Gdk.ScrollDirection.DOWN:
            return self.scroll_rows(1)
        if event.direction == Gdk.ScrollDirection.SMOOTH:
            _, _, dy = event.get_scroll_deltas()
            return self.scroll_rows(dy)
        return False

    def scroll_rows(self, delta):
        if not delta:
            return False
        step = 1 if delta > 0 else -1
        self.choose(max(0, min(len(self.rows)-1, self.index + step)))
        return True

    def entry_changed(self, entry):
        text = entry.get_text().casefold()
        match = next((i for i, (title, _) in enumerate(self.rows)
                      if text and title.casefold().startswith(text)), -1)
        self.choose(match, update_entry=False)

    def choose(self, index, update_entry=True):
        self.message()
        self.index = index
        if index < 0 and update_entry:
            self.first_row = 0
        elif index >= 0:
            self.first_row = max(0, min(self.first_row, index))
            self.first_row = max(self.first_row, index - VISIBLE_ROWS + 1)
        visible_index = index - self.first_row
        self.blank.set_visible(index < 0 and self.first_row == 0)
        self.strip.set_visible(index >= 0)
        self.pointer.set_visible(index >= 0)
        self.move(self.strip, self.strip_x*2, (34+10*visible_index)*2)
        self.move(self.pointer, self.strip_x*2, (32+10*visible_index)*2)
        value, kind = self.rows[index] if index >= 0 else ('', '')
        if self.entry is not None and update_entry:
            self.entry.handler_block_by_func(self.entry_changed)
            self.entry.set_text(value)
            self.entry.set_position(-1)
            self.entry.handler_unblock_by_func(self.entry_changed)
        if self.page == 'files':
            self.fields[3].set_text(kind)
        elif self.page == 'kind':
            self.fields[3].set_text(value or files[file_index][1])
        for i, button in enumerate(self.buttons):
            row = i - self.first_row
            button.set_visible(0 <= row < VISIBLE_ROWS)
            if 0 <= row < VISIBLE_ROWS:
                self.move(button, self.strip_x*2, (36+10*row)*2)
            button.set_name('chosen' if i == index else 'file')

    def click_row(self, button, index):
        self.choose(index)
        confirm()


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
        self.back = put(self, Gtk.Button(label='Return to the File Form'))
        self.back.connect('clicked', lambda *_: show_form('files'))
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


FileForm('subjects', [('Programs', '')], 50, 217, 172, 218)
FileForm('files', files, 11, 295, 182, 218)
FileForm('kind', [('Com', ''), ('Run', ''), ('Sign-on', '')], 104, 109, 192, 218)
FileForm('password', [], 0, 0, 202, 7)
sign_on = SignOnForm()
sign_on.clear()
stack.add_named(sign_on, 'sign-on')
manager = ManagerForm()
stack.add_named(manager, 'manager')
media_pages = {'Duplicate Media': MediaForm(False), 'Initialize Media': MediaForm(True)}
for name, page in media_pages.items():
    stack.add_named(page, name)


def show_form(name):
    global current
    if name == 'manager':
        stack.set_visible_child_name(name)
        manager.select(manager.index)
        return
    if name == 'sign-on':
        stack.set_visible_child_name(name)
        sign_on.entries[0].grab_focus()
        return
    current = name
    pages[name].message()
    stack.set_visible_child_name(name)
    if pages[name].entry is not None:
        pages[name].entry.grab_focus()
    if name in ('kind', 'password'):
        pages[name].fields[2].set_text(files[file_index][0])
    if name == 'password':
        pages[name].fields[3].set_text(file_kind)


def main_menu(*_):
    global boot_timer
    sign_on.password.set_text('')
    if boot_timer:
        GLib.source_remove(boot_timer)
        boot_timer = 0
    for name in ('subjects', 'files'):
        pages[name].choose(-1)
    show_form('subjects')
    return False


def confirm():
    global file_index, file_kind
    page = pages[current]
    if current == 'password':
        name, _, _, desktop_id = programs[file_index]
        if name in media_pages:
            stack.set_visible_child_name(name)
            media_pages[name].retrieve()
            return
        try:
            if desktop_id is None:
                raise OSError('No Linux application is mapped to this device.')
            app = Gio.DesktopAppInfo.new(desktop_id)
            if app is None and desktop_id == 'org.gnome.DiskUtility.desktop':
                page.footer.set_label('MediaRepair requires GNOME Disks\nInstall gnome-disk-utility')
                return
            if not app.launch([], win.get_display().get_app_launch_context()):
                raise OSError("The desktop could not start the application.")
        except (TypeError, GLib.Error, OSError):
            page.footer.set_label(f"Failed to start application\n{name}")
        else:
            main_menu()
    elif current == 'kind':
        file_kind = page.fields[3].get_text()
        if programs[file_index][0] == 'GRiDManager':
            show_form('manager')
            manager.select(0)
        else:
            show_form('password')
    elif page.index < 0:
        page.message(True)
    elif current == 'subjects':
        pages['files'].choose(-1)
        show_form('files')
    else:
        file_index = page.index
        pages['kind'].choose(-1)
        show_form('kind')


def boot():
    global boot_timer
    sign_on.password.set_text('')
    stack.set_visible_child_name('boot')
    boot_timer = GLib.timeout_add(2400, finish_boot)


def finish_boot():
    global boot_timer
    boot_timer = 0
    if stack.get_visible_child_name() == 'boot':
        main_menu()
    return False




def key(code, modifiers):
    global help_return_page
    page = stack.get_visible_child_name()
    form = pages[current]
    if page in media_pages:
        if code == Gdk.KEY_Escape and not media_pages[page].busy:
            show_form('files')
            return True
        return False
    if page == 'boot':
        main_menu()
    elif code == Gdk.KEY_Escape:
        if page == 'help':
            show_form(help_return_page)
        elif page == 'sign-on':
            sign_on.password.set_text('')
            show_form('manager')
        elif page == 'manager':
            show_form('files')
        elif form.error:
            show_form(current)
        else:
            main_menu()
    elif code == Gdk.KEY_F2:
        boot()
    elif code == Gdk.KEY_F1 or (modifiers & Gdk.ModifierType.CONTROL_MASK
                               and code in (Gdk.KEY_question, Gdk.KEY_slash)):
        if page != 'help':
            help_return_page = page
            destination = {'sign-on': 'Sign-on', 'manager': 'GRiDManager'}.get(page, 'the File Form')
            help_footer.set_label(f'Esc · Return to {destination}')
            stack.set_visible_child_name('help')
            help_scroll.get_vadjustment().set_value(0)
            help_text.grab_focus()
    elif page == 'help' and code in (Gdk.KEY_Down, Gdk.KEY_Up, Gdk.KEY_Page_Up,
                                      Gdk.KEY_Page_Down, Gdk.KEY_Home, Gdk.KEY_End):
        adjustment = help_scroll.get_vadjustment()
        if code == Gdk.KEY_Home:
            value = adjustment.get_lower()
        elif code == Gdk.KEY_End:
            value = adjustment.get_upper() - adjustment.get_page_size()
        else:
            step = (adjustment.get_page_size() * .85 if code in
                    (Gdk.KEY_Page_Up, Gdk.KEY_Page_Down) else 24)
            value = adjustment.get_value() + (step if code in
                    (Gdk.KEY_Down, Gdk.KEY_Page_Down) else -step)
        adjustment.set_value(value)
    elif code == Gdk.KEY_F3:
        main_menu()
        pages[current].message(True)
    elif page == 'manager':
        return manager.shortcut(code, modifiers)
    elif page == 'sign-on' and code in (Gdk.KEY_Return, Gdk.KEY_KP_Enter) and (
            modifiers & Gdk.ModifierType.CONTROL_MASK):
        sign_on.submit()
    elif page not in pages:
        return False
    elif code in (Gdk.KEY_Return, Gdk.KEY_KP_Enter) or (
            code == Gdk.KEY_space and form.entry is None):
        confirm()
    elif form.buttons and code in (Gdk.KEY_Page_Up, Gdk.KEY_Page_Down):
        step = VISIBLE_ROWS if code == Gdk.KEY_Page_Down else -VISIBLE_ROWS
        form.choose(max(0, min(len(form.rows)-1, form.index + step)))
    elif form.buttons and code in (Gdk.KEY_Down, Gdk.KEY_Up, Gdk.KEY_Tab, Gdk.KEY_ISO_Left_Tab):
        reverse_tab = code == Gdk.KEY_Tab and modifiers & Gdk.ModifierType.SHIFT_MASK
        step = 1 if code in (Gdk.KEY_Down, Gdk.KEY_Tab) and not reverse_tab else -1
        form.choose((form.index+1+step) % (len(form.buttons)+1) - 1)
    else:
        return False
    return True


def tick():
    now = datetime.now()
    for form in pages.values():
        form.date.set_text(now.strftime('%-d-%b-%y'))
        form.clock.set_text(now.strftime('%-I:%M %p').lower())
    return True


if four:
    controller = Gtk.EventControllerKey()
    controller.set_propagation_phase(Gtk.PropagationPhase.CAPTURE)
    controller.connect('key-pressed', lambda _, code, scan, state: key(code, state))
    win.add_controller(controller)
else:
    win.connect('key-press-event', lambda _, event: key(event.keyval, event.state))
    win.show_all()
tick()
GLib.timeout_add_seconds(1, tick)
win.present()
main_menu() if args.menu else boot()
loop.run()
