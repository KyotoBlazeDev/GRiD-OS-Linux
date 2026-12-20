#!/usr/bin/python3
"""Selectable PyGObject edition of the GRiD Compass file forms."""
import argparse
import ctypes
from datetime import datetime
from pathlib import Path
from platform import release
from subprocess import PIPE, DEVNULL, run

import gi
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
win.fullscreen()


if four:
    def close_window(*_):
        loop.quit()
        return False

    win.connect('close-request', close_window)
else:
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


stack = Gtk.Stack(halign=Gtk.Align.CENTER, valign=Gtk.Align.CENTER)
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
    ('@SystemErrors', 'Text', 'Linux diagnostics', 'grid-system-errors.desktop'),
    ('CCOS', 'System', 'Xfce Settings', 'xfce-settings-manager.desktop'),
    ('Common', 'Shared', 'Mousepad', 'org.xfce.mousepad.desktop'),
    ('Do', 'Run Com', 'Bash', 'grid-development-executive.desktop'),
    ('Duplicate Media', 'Run', None, None),
    ('Executive', 'Run', 'GRiD Executive', 'grid-executive-python.desktop'),
    ('GRiD 53', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 64', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 80', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiDManager', 'Run Sign-on', None, None),
    ('Hard', 'Untyped', 'Thunar', 'thunar.desktop'),
    ('Initialize Media', 'Run', None, None),
    ('MediaRepair', 'Run', 'GNOME Disks', 'org.gnome.DiskUtility.desktop'),
    ('Screen.Init', 'ScreenImage', 'Desktop Settings', 'xfce-backdrop-settings.desktop'),
    ('ScreenWatch', 'Run', 'Screenshooter', 'xfce4-screenshooter.desktop'),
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
INSTALLER_HINT = 'Press F11 to exit fullscreen and access the installer.'
live_installer = (Path('/run/live/medium').is_dir()
                  and Gio.DesktopAppInfo.new('calamares-install-debian.desktop') is not None)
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
    "Linux applications handle their own authentication.\n\n"
    "GRiDManager Usage shows real Linux memory. Esc returns to Commands.\n\n"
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


def memory_usage(meminfo):
    keys = ('MemTotal', 'MemFree', 'Active(anon)', 'Inactive(anon)',
            'Active(file)', 'Inactive(file)')
    counters = {}
    for line in meminfo.splitlines():
        name, _, field = line.partition(':')
        if name not in keys:
            continue
        parts = field.split()
        if (name in counters or len(parts) != 2 or parts[1] != 'kB'
                or not parts[0].isascii() or not parts[0].isdigit()):
            raise ValueError('Invalid memory counter')
        counters[name] = int(parts[0])
    total, free, active_anon, inactive_anon, active_file, inactive_file = (
        counters[key] for key in keys)
    application = active_anon + inactive_anon
    data = active_file + inactive_file
    system = total - free - application - data
    if not 0 < total < 2**64 or system < 0:
        raise ValueError('Inconsistent memory usage')
    return system, application, data, free


class UsageForm(CompassForm):
    def __init__(self):
        super().__init__()
        self.place(Gtk.Box(), 0, 0, 320, 240, 'usage-screen')
        self.strip = self.place(Gtk.Button(), 0, 220, 320, 20, 'usage-strip')
        self.strip.connect('clicked', lambda *_: show_form('manager'))

    def refresh(self):
        try:
            values = memory_usage(Path('/proc/meminfo').read_text())
        except (OSError, KeyError, ValueError, IndexError):
            self.strip.set_label('Memory usage unavailable\nEsc returns to Commands')
            return
        summary = '  '.join(f'{name}: {value // 1024}' for name, value in
                            zip(('System', 'Application', 'Data', 'Free'), values))
        self.strip.set_label(f'{summary}\nUsage (MiB)')


class ManagerForm(CompassForm):
    commands = (
        ('Usage', 'U', 'Show system memory usage'),
        ('Quit', 'Q', 'Quit'),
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
            for value, width in ((title, 128), (shortcut if shortcut == 'Esc' else f'Ctrl+{shortcut}', 118),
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
        title, _, _ = self.commands[self.index]
        if title == 'Usage':
            usage.refresh()
            stack.set_visible_child_name('usage')
            usage.strip.grab_focus()
        else:
            show_form('files')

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
    def __init__(self, name, rows, x, width, field_y):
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
        self.footer.set_property('focusable' if four else 'can-focus', name == 'kind')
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
        if error:
            message = 'Select a file and confirm or\nSystem error: 34'
        elif live_installer:
            message = f'Select a file and confirm · F1 for Help\n{INSTALLER_HINT}'
        else:
            message = 'Select a file and confirm or\nPress CODE-? for help'
        self.footer.set_label(message)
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


FileForm('subjects', [('Programs', '')], 50, 217, 172)
FileForm('files', files, 11, 295, 182)
FileForm('kind', [], 104, 109, 192)
manager = ManagerForm()
stack.add_named(manager, 'manager')
usage = UsageForm()
stack.add_named(usage, 'usage')


def show_form(name):
    global current
    if name == 'manager':
        stack.set_visible_child_name(name)
        manager.select(manager.index)
        return
    current = name
    pages[name].message()
    stack.set_visible_child_name(name)
    if pages[name].entry is not None:
        pages[name].entry.grab_focus()
    if name == 'kind':
        pages[name].fields[2].set_text(files[file_index][0])
        pages[name].fields[3].set_text(files[file_index][1])
        hint = INSTALLER_HINT if live_installer else 'Press CODE-? for help'
        pages[name].footer.set_label(f'Confirm Kind to continue\n{hint}')
        pages[name].footer.grab_focus()


def main_menu(*_):
    global boot_timer
    if boot_timer:
        GLib.source_remove(boot_timer)
        boot_timer = 0
    for name in ('subjects', 'files'):
        pages[name].choose(-1)
    show_form('subjects')
    return False


def confirm():
    global file_index
    page = pages[current]
    if current == 'kind':
        name, _, _, desktop_id = programs[file_index]
        operation = {'Duplicate Media': 'duplicate', 'Initialize Media': 'initialize'}.get(name)
        if name == 'GRiDManager':
            show_form('manager')
            manager.select(0)
            return
        try:
            if operation:
                Gio.Subprocess.new(['/usr/bin/python3', str(root / 'media-ui.py'),
                                    '--media', operation, '--gtk', '3'], Gio.SubprocessFlags.NONE)
                show_form('files')
                return
            app = Gio.DesktopAppInfo.new(desktop_id)
            if app is None and desktop_id == 'org.gnome.DiskUtility.desktop':
                page.footer.set_label('MediaRepair requires GNOME Disks\nInstall gnome-disk-utility')
                return
            if app is None or not app.launch([], win.get_display().get_app_launch_context()):
                raise OSError('The desktop could not start the application.')
        except (TypeError, GLib.Error, OSError):
            page.footer.set_label(f'Failed to start application\n{name}')
        else:
            main_menu()
    elif page.index < 0:
        page.message(True)
    elif current == 'subjects':
        pages['files'].choose(-1)
        show_form('files')
    else:
        file_index = page.index
        show_form('kind')


def boot():
    global boot_timer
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
    if code == Gdk.KEY_F11:
        fullscreen = win.is_fullscreen() if four else win.get_window().get_state() & Gdk.WindowState.FULLSCREEN
        if fullscreen:
            win.unfullscreen()
        else:
            win.fullscreen()
        return True
    page = stack.get_visible_child_name()
    form = pages[current]
    if page == 'usage':
        if code in (Gdk.KEY_Escape, Gdk.KEY_Return, Gdk.KEY_KP_Enter, Gdk.KEY_space):
            show_form('manager')
            return True
        return False
    if page == 'boot':
        main_menu()
    elif code == Gdk.KEY_Escape:
        if page == 'help':
            show_form(help_return_page)
        elif page in ('kind', 'manager'):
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
            destination = 'GRiDManager' if page == 'manager' else 'the File Form'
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
    elif page == 'manager':
        return manager.shortcut(code, modifiers)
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
