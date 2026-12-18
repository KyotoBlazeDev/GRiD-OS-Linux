#!/usr/bin/python3
"""GRiD Compass theme preview for GTK 3 and 4."""
import argparse
from datetime import datetime
from pathlib import Path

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
loop = GLib.MainLoop()
import ctypes
fontconfig = ctypes.CDLL("libfontconfig.so.1")
fontconfig.FcConfigAppFontAddFile(None, bytes(Path("/usr/share/fonts/truetype/gridos/Compass1101Extended.ttf")))
win = Gtk.Window(title='GRiD Compass • GTK ' + args.gtk)
win.set_resizable(False)
win.connect('close-request' if four else 'destroy', lambda *_: loop.quit())
for path in [Path("/usr/share/themes/GRiD-Compass") / ('gtk-' + version) / 'gtk.css', root / 'menu.css']:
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
    ('Duplicate Media', 'Run', 'Thunar', 'thunar.desktop'),
    ('Executive', 'Run', 'GRiD Executive', 'grid-executive.desktop'),
    ('GRiD 53', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 64', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiD 80', 'Font', 'Xfce Appearance', 'xfce-ui-settings.desktop'),
    ('GRiDManager', 'Run Sign-on', 'Thunar', 'thunar.desktop'),
    ('Hard', 'Untyped', 'Thunar', 'thunar.desktop'),
    ('Initialize Media', 'Run', 'File Manager', 'xfce4-file-manager.desktop'),
]
files = [(f"{name} ({app})", kind) for name, kind, app, _ in programs]

# Coordinates below are in 320 x 240 display pixels.
def picture(asset, rect):
    x, y, w, h = rect
    source = GdkPixbuf.Pixbuf.new_from_file(str(root / 'assets' / (asset + '.png')))
    pix = source.new_subpixbuf(x, y, w, h).scale_simple(w*2, h*2, GdkPixbuf.InterpType.NEAREST)
    if four:
        return Gtk.Picture.new_for_paintable(Gdk.Texture.new_for_pixbuf(pix))
    return Gtk.Image.new_from_pixbuf(pix)


stack.add_named(picture('help', (0, 0, 320, 240)), 'help')
pages = {}
current = 'subjects'
file_index = 0
file_kind = ''
help_return_page = 'subjects'
boot_timer = 0


class FileForm(Gtk.Fixed):
    def place(self, widget, x, y, w, h, name):
        widget.set_name(name)
        widget.set_size_request(w*2, h*2)
        self.put(widget, x*2, y*2)
        return widget

    def cell(self, text, x, y, width, align=0):
        return self.place(Gtk.Label(label=text, xalign=align), x, y, width, 10, 'cell')

    def __init__(self, name, rows, x, width, field_y, field_width):
        super().__init__()
        self.page = name
        self.index = -1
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
            self.caret = self.place(Gtk.Stack(), 90, field_y+8, 7, 4, 'caret')
            self.caret.add_named(picture('files', (90, 190, 7, 4)), 'start')
            self.caret.add_named(picture('kind', (114, 200, 7, 4)), 'after')
            self.caret_y = field_y+8
        self.fields = []
        for n, key_name in enumerate(['Device', 'Subject', 'Title', 'Kind', 'Password']):
            self.cell(key_name, 14, 164+10*n, 70)
            self.fields.append(self.cell('', 94, 164+10*n, 200))
        self.fields[0].set_text('Bubble Memory')
        if name != 'subjects':
            self.fields[1].set_text('Programs')
        self.buttons = []
        self.rows = rows
        self.strip_x = x
        if rows:
            self.blank = self.place(picture(name, (x, 24, width, 12)), x, 24, width, 12, 'blank')
            self.strip = self.place(Gtk.Box(), x, 34, width, 12, 'strip')
            self.pointer = self.place(picture('selected', (11, 32, 7, 4)), x, 32, 7, 4, 'marker')
            for i, (title, kind) in enumerate(rows):
                button = self.place(Gtk.Button(), x, 36+10*i, width, 10, 'file')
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
        self.message()
        pages[name] = self
        stack.add_named(self, name)

    def message(self, error=False):
        if getattr(self, 'error', None) == error:
            return
        self.error = error
        if self.buttons:
            self.caret.set_visible(error or (self.index < 0 and self.page != 'subjects'))
        self.footer.set_label('Select a file and confirm or\nSystem error: 34' if error
                              else 'Select a file and confirm or\nPress CODE-? for help')
        self.footer.set_tooltip_text('System error 34. Select a row first.' if error
                                     else 'Confirm selection. Press F1 for help.')

    def choose(self, index):
        self.message()
        self.index = index
        self.blank.set_visible(index < 0)
        self.strip.set_visible(index >= 0)
        self.pointer.set_visible(index >= 0)
        self.move(self.strip, self.strip_x*2, (34+10*index)*2)
        self.move(self.pointer, self.strip_x*2, (32+10*index)*2)
        value, kind = self.rows[index] if index >= 0 else ('', '')
        if self.page == 'subjects':
            self.fields[1].set_text(value)
        elif self.page == 'files':
            self.fields[2].set_text(value)
            self.fields[3].set_text(kind)
        else:
            value = value or files[file_index][1]
            self.fields[3].set_text(value)
        self.move(self.caret, (90+6*len(value))*2, self.caret_y*2)
        self.caret.set_visible(index < 0 and self.page != 'subjects')
        self.caret.set_visible_child_name('after' if value else 'start')
        for i, button in enumerate(self.buttons):
            button.set_name('chosen' if i == index else 'file')

    def click_row(self, button, index):
        self.choose(index)
        confirm()


FileForm('subjects', [('Programs', '')], 50, 217, 172, 218)
FileForm('files', files, 11, 295, 182, 218)
FileForm('kind', [('Com', ''), ('Run', ''), ('Sign-on', '')], 104, 109, 192, 218)
FileForm('password', [], 0, 0, 202, 7)


def show_form(name):
    global current
    current = name
    pages[name].message()
    stack.set_visible_child_name(name)
    if name in ('kind', 'password'):
        pages[name].fields[2].set_text(files[file_index][0])
    if name == 'password':
        pages[name].fields[3].set_text(file_kind)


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
    global file_index, file_kind
    page = pages[current]
    if current == 'password':
        name, _, _, desktop_id = programs[file_index]
        try:
            app = Gio.DesktopAppInfo.new(desktop_id)
            if not app.launch([], win.get_display().get_app_launch_context()):
                raise OSError("The desktop could not start the application.")
        except (TypeError, GLib.Error, OSError):
            page.footer.set_label(f"Failed to start application\n{name}")
        else:
            main_menu()
    elif current == 'kind':
        file_kind = page.fields[3].get_text()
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
    if page == 'boot':
        main_menu()
    elif code == Gdk.KEY_Escape:
        if page == 'help':
            stack.set_visible_child_name(help_return_page)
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
            stack.set_visible_child_name('help')
    elif code == Gdk.KEY_F3:
        main_menu()
        pages[current].message(True)
    elif page not in pages:
        return False
    elif code in (Gdk.KEY_Return, Gdk.KEY_KP_Enter, Gdk.KEY_space):
        confirm()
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
