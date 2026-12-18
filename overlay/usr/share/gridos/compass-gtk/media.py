"""Device discovery and media operations for Compass."""
import os
from pathlib import Path
import shutil
import stat
import tempfile

from gi.repository import Gio, GLib

SERVICE = 'org.freedesktop.UDisks2'
BLOCK = SERVICE + '.Block'
DRIVE = SERVICE + '.Drive'
PARTITION = SERVICE + '.Partition'
FILESYSTEM = SERVICE + '.Filesystem'
TABLE = SERVICE + '.PartitionTable'
DATA_PARTITIONS = {
    '0x07', '0x0b', '0x0c', '0x83',
    'ebd0a0a2-b9e5-4433-87c0-68b6b72699c7',  # GPT basic data
    '0fc63daf-8483-4772-8e79-3d69d8477de4',  # GPT Linux filesystem
}


def devices(bus):
    reply = bus.call_sync(
        SERVICE, '/org/freedesktop/UDisks2', 'org.freedesktop.DBus.ObjectManager',
        'GetManagedObjects', None, None, Gio.DBusCallFlags.NONE, 10000, None)
    return reply.unpack()[0]


def eligible(objects, path, formatting):
    interfaces = objects.get(path, {})
    block = interfaces.get(BLOCK, {})
    drive_path = block.get('Drive')
    drive = objects.get(drive_path, {}).get(DRIVE, {})
    if (not drive.get('Removable') or not drive.get('MediaAvailable')
            or not block.get('Size') or block.get('HintIgnore', True)
            or block.get('HintSystem', True)):
        return False

    if not formatting:
        return PARTITION not in interfaces

    part = interfaces.get(PARTITION, {})
    parent = objects.get(part.get('Table'), {})
    if (drive.get('ConnectionBus') != 'usb' or block.get('ReadOnly', True)
            or part.get('Type', '').lower() not in DATA_PARTITIONS or part.get('IsContainer', True)
            or TABLE in interfaces or TABLE not in parent
            or parent.get(BLOCK, {}).get('Drive') != drive_path):
        return False

    for related in objects.values():
        device = related.get(BLOCK, {})
        if device.get('Drive') != drive_path:
            continue
        if (device.get('HintSystem', True) or device.get('ReadOnly', True)
                or related.get(FILESYSTEM, {}).get('MountPoints')
                or device.get('IdType') not in ('', 'vfat', 'exfat', 'ntfs')
                or device.get('IdUsage') not in ('', 'filesystem')
                or any(device.get(key) != '/' for key in
                       ('CryptoBackingDevice', 'MDRaid', 'MDRaidMember'))):
            return False
    return True


def device_name(block):
    return os.fsdecode(bytes(block['Device']).rstrip(b'\0'))


def identity(objects, path):
    block = objects[path][BLOCK]
    drive = objects[block['Drive']][DRIVE]
    part = objects[path].get(PARTITION, {})
    return (block['Drive'], drive['TimeDetected'], drive['TimeMediaDetected'],
            block['DeviceNumber'], block['Size'], block['IdUUID'],
            part.get('UUID'), part.get('Offset'), part.get('Type'))


def check_kernel_use(objects, path):
    drive = objects[path][BLOCK]['Drive']
    mounts = {line.split()[2] for line in Path('/proc/self/mountinfo').read_text().splitlines()}
    swaps = {line.split()[0] for line in Path('/proc/swaps').read_text().splitlines()[1:]}
    for interfaces in objects.values():
        block = interfaces.get(BLOCK, {})
        if block.get('Drive') != drive:
            continue
        device = block['DeviceNumber']
        number = f'{os.major(device)}:{os.minor(device)}'
        holders = Path('/sys/dev/block', number, 'holders')
        if number in mounts or device_name(block) in swaps or any(holders.iterdir()):
            raise OSError('The drive is mounted, held by another device, or used for swap.')


def perform(path, expected, filesystem, destination):
    if filesystem not in (None, 'vfat', 'ext4'):
        raise ValueError('Unsupported filesystem.')
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM)
    objects = devices(bus)
    if not eligible(objects, path, bool(filesystem)) or identity(objects, path) != expected:
        raise OSError('Device changed or is protected. Retrieve devices again.')

    if filesystem:
        check_kernel_use(objects, path)
        bus.call_sync(SERVICE, path, BLOCK, 'Format', GLib.Variant('(sa{sv})', (filesystem, {})),
                      None, Gio.DBusCallFlags.ALLOW_INTERACTIVE_AUTHORIZATION, 2**31 - 1, None)
        return 'Formatting completed.'

    destination = Path(destination)
    if os.path.lexists(destination):
        raise FileExistsError(f'{destination.name} already exists.')
    size = objects[path][BLOCK]['Size']
    if shutil.disk_usage(destination.parent).free < size:
        raise OSError('There is not enough free space for the image.')
    options = {'flags': GLib.Variant('i', os.O_EXCL | os.O_CLOEXEC)}
    result, fds = bus.call_with_unix_fd_list_sync(
        SERVICE, path, BLOCK, 'OpenDevice', GLib.Variant('(sa{sv})', ('r', options)),
        None, Gio.DBusCallFlags.ALLOW_INTERACTIVE_AUTHORIZATION, -1, None, None)
    fd = fds.get(result.unpack()[0])
    temp = None
    try:
        with os.fdopen(fd, 'rb') as source:
            info = os.fstat(source.fileno())
            if not stat.S_ISBLK(info.st_mode) or info.st_rdev != expected[3]:
                raise OSError('The source device changed.')
            with tempfile.NamedTemporaryFile(dir=destination.parent, prefix='.grid-image-',
                                             delete=False) as output:
                temp = output.name
                shutil.copyfileobj(source, output, 1024 * 1024)
                if output.tell() != size:
                    raise OSError('The device returned an incomplete image.')
                output.flush()
                os.fsync(output.fileno())
        os.link(temp, destination)
    finally:
        if temp is not None:
            os.unlink(temp)
    return f'Image saved as {destination.name}.'
