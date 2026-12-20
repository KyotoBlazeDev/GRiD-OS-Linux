"""Publish one synthetic drive on a private D-Bus session."""
from pathlib import Path
import sys

from gi.repository import Gio, GLib

root = "/org/freedesktop/UDisks2"
service = "org.freedesktop.UDisks2"
objects = GLib.Variant.parse(
    GLib.VariantType.new("a{oa{sa{sv}}}"),
    Path("tests/media-fixture.gvariant").read_text(), None, None,
)
manager = Gio.DBusNodeInfo.new_for_xml("""
<node>
  <interface name="org.freedesktop.DBus.ObjectManager">
    <method name="GetManagedObjects"><arg type="a{oa{sa{sv}}}" direction="out"/></method>
  </interface>
</node>
""")
block = Gio.DBusNodeInfo.new_for_xml("""
<node>
  <interface name="org.freedesktop.UDisks2.Block">
    <method name="Format"><arg type="s"/><arg type="a{sv}"/></method>
    <method name="OpenDevice"><arg type="s"/><arg type="a{sv}"/><arg type="h" direction="out"/></method>
  </interface>
</node>
""")
ready, unexpected = map(Path, sys.argv[1:])
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
loop = GLib.MainLoop()


def method(_, sender, path, interface, name, arguments, invocation):
    if name == "GetManagedObjects":
        invocation.return_value(GLib.Variant.new_tuple(objects))
    else:
        unexpected.write_text(f"{path} {name}\n")
        invocation.return_dbus_error(f"{service}.Error.Test", "Unexpected media operation")


bus.register_object(root, manager.interfaces[0], method, None, None)
for suffix in ("fixture", "fixture1"):
    bus.register_object(f"{root}/block_devices/{suffix}", block.interfaces[0], method, None, None)
Gio.bus_own_name_on_connection(
    bus, service, Gio.BusNameOwnerFlags.NONE,
    lambda *_: ready.touch(), lambda *_: loop.quit(),
)
loop.run()
