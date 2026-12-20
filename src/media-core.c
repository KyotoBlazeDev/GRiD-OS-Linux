#define _GNU_SOURCE
#include "media-core.h"

#include <errno.h>
#include <fcntl.h>
#include <gio/gunixfdlist.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#define SERVICE "org.freedesktop.UDisks2"
#define BLOCK SERVICE ".Block"
#define DRIVE SERVICE ".Drive"
#define PART SERVICE ".Partition"
#define TABLE SERVICE ".PartitionTable"
#define FILESYSTEM SERVICE ".Filesystem"
#define OBJECTS "a{oa{sa{sv}}}"

static GVariant *
interfaces(GVariant *objects, const char *path)
{
    // g_variant_lookup_value expects a string-keyed dictionary; object paths
    // use the same string representation but require the object-path type.
    GVariantIter iterator;
    const char *key;
    GVariant *value;
    g_variant_iter_init(&iterator, objects);
    while (g_variant_iter_next(&iterator, "{&o@a{sa{sv}}}", &key, &value)) {
        if (g_str_equal(key, path))
            return value;
        g_variant_unref(value);
    }
    return NULL;
}

static GVariant *
property_map(GVariant *object, const char *interface)
{
    return object ? g_variant_lookup_value(object, interface, G_VARIANT_TYPE_VARDICT) : NULL;
}

static gboolean
flag(GVariant *map, const char *key, gboolean fallback)
{
    gboolean value;
    return map && g_variant_lookup(map, key, "b", &value) ? value : fallback;
}

static const char *
string(GVariant *map, const char *key, const char *type)
{
    const char *value;
    return map && g_variant_lookup(map, key, type, &value) ? value : NULL;
}

static gboolean
is(GVariant *map, const char *key, const char *type, const char *expected)
{
    return g_strcmp0(string(map, key, type), expected) == 0;
}

static gboolean
whole_drive_safe(GVariant *objects, const char *drive)
{
    GVariantIter iterator;
    GVariant *object;
    g_variant_iter_init(&iterator, objects);
    while (g_variant_iter_next(&iterator, "{o@a{sa{sv}}}", NULL, &object)) {
        g_autoptr(GVariant) owned = object;
        g_autoptr(GVariant) block = property_map(owned, BLOCK);
        if (!is(block, "Drive", "&o", drive))
            continue;
        g_autoptr(GVariant) fs = property_map(owned, FILESYSTEM);
        g_autoptr(GVariant) mounts = fs ? g_variant_lookup_value(fs, "MountPoints", G_VARIANT_TYPE("aay")) : NULL;
        const char *kind = string(block, "IdType", "&s");
        if (flag(block, "HintSystem", TRUE) || flag(block, "ReadOnly", TRUE)
            || (fs && (!mounts || g_variant_n_children(mounts)))
            || !kind || (*kind && !g_str_equal(kind, "vfat")
                && !g_str_equal(kind, "exfat") && !g_str_equal(kind, "ntfs"))
            || (!is(block, "IdUsage", "&s", "") && !is(block, "IdUsage", "&s", "filesystem"))
            || !is(block, "CryptoBackingDevice", "&o", "/")
            || !is(block, "MDRaid", "&o", "/") || !is(block, "MDRaidMember", "&o", "/"))
            return FALSE;
    }
    return TRUE;
}

static gboolean
data_partition(GVariant *objects, GVariant *object, GVariant *part, const char *drive)
{
    static const char *const types[] = {"0x07", "0x0b", "0x0c", "0x83",
        "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7", "0fc63daf-8483-4772-8e79-3d69d8477de4", NULL};
    const char *type = string(part, "Type", "&s");
    const char *table = string(part, "Table", "&o");
    if (!type || !table || flag(part, "IsContainer", TRUE))
        return FALSE;
    g_autofree char *lower = g_ascii_strdown(type, -1);
    g_autoptr(GVariant) self_table = property_map(object, TABLE);
    g_autoptr(GVariant) parent = interfaces(objects, table);
    g_autoptr(GVariant) parent_table = property_map(parent, TABLE);
    g_autoptr(GVariant) parent_block = property_map(parent, BLOCK);
    return !self_table && parent_table && is(parent_block, "Drive", "&o", drive)
        && g_strv_contains(types, lower);
}

void
grid_medium_free(GridMedium *medium)
{
    g_free(medium->path);
    g_free(medium->device);
    g_variant_unref(medium->identity);
    g_free(medium);
}

GridMedium *
grid_media_candidate(GVariant *objects, const char *path, gboolean formatting)
{
    g_autoptr(GVariant) object = interfaces(objects, path);
    g_autoptr(GVariant) block = property_map(object, BLOCK);
    const char *drive_path = string(block, "Drive", "&o");
    if (!drive_path || g_str_equal(drive_path, "/") || flag(block, "HintIgnore", TRUE)
        || flag(block, "HintSystem", TRUE))
        return NULL;
    g_autoptr(GVariant) drive_object = interfaces(objects, drive_path);
    g_autoptr(GVariant) drive = property_map(drive_object, DRIVE);
    g_autoptr(GVariant) part = property_map(object, PART);
    if (!flag(drive, "Removable", FALSE) || !flag(drive, "MediaAvailable", FALSE))
        return NULL;
    if (formatting) {
        if (!is(drive, "ConnectionBus", "&s", "usb") || flag(block, "ReadOnly", TRUE)
            || !data_partition(objects, object, part, drive_path) || !whole_drive_safe(objects, drive_path))
            return NULL;
    } else if (part) {
        return NULL;
    }

    guint64 size, number, detected, media, offset = 0;
    const char *uuid = string(block, "IdUUID", "&s");
    const char *device;
    const char *part_uuid = part ? string(part, "UUID", "&s") : "";
    const char *part_type = part ? string(part, "Type", "&s") : "";
    if (!uuid || !part_uuid || !part_type || !g_variant_lookup(block, "Device", "^&ay", &device)
        || !g_path_is_absolute(device)
        || !g_variant_lookup(block, "Size", "t", &size) || !size
        || !g_variant_lookup(block, "DeviceNumber", "t", &number) || !number
        || !g_variant_lookup(drive, "TimeDetected", "t", &detected)
        || !g_variant_lookup(drive, "TimeMediaDetected", "t", &media)
        || (part && !g_variant_lookup(part, "Offset", "t", &offset)))
        return NULL;

    GridMedium *result = g_new0(GridMedium, 1);
    result->path = g_strdup(path);
    result->device = g_strdup(device);
    result->size = size;
    result->number = number;
    result->identity = g_variant_ref_sink(g_variant_new("(ottttssts)", drive_path,
        detected, media, number, size, uuid, part_uuid, offset, part_type));
    return result;
}

static GVariant *
snapshot(GDBusConnection *bus, GError **error)
{
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(bus, SERVICE, "/org/freedesktop/UDisks2",
        "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL,
        G_VARIANT_TYPE("(" OBJECTS ")"), G_DBUS_CALL_FLAGS_NONE, 10000, NULL, error);
    return reply ? g_variant_get_child_value(reply, 0) : NULL;
}

static gint
compare_devices(gconstpointer left, gconstpointer right)
{
    const GridMedium *a = *(GridMedium *const *) left;
    const GridMedium *b = *(GridMedium *const *) right;
    return g_strcmp0(a->device, b->device);
}

GPtrArray *
grid_media_discover(gboolean formatting, GError **error)
{
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, error);
    g_autoptr(GVariant) objects = bus ? snapshot(bus, error) : NULL;
    if (!objects)
        return NULL;

    GPtrArray *media = g_ptr_array_new_with_free_func((GDestroyNotify) grid_medium_free);
    GVariantIter iterator;
    const char *path;
    g_variant_iter_init(&iterator, objects);
    while (g_variant_iter_next(&iterator, "{&o@a{sa{sv}}}", &path, NULL)) {
        GridMedium *medium = grid_media_candidate(objects, path, formatting);
        if (medium)
            g_ptr_array_add(media, medium);
    }
    g_ptr_array_sort(media, compare_devices);
    return media;
}

static gboolean
io_error(GError **error, int number, const char *message)
{
    g_set_error(error, G_IO_ERROR, g_io_error_from_errno(number), "%s: %s", message, g_strerror(number));
    return FALSE;
}

static gboolean
check_kernel_use(GVariant *objects, const GridMedium *medium, GError **error)
{
    g_autofree char *mounts = NULL;
    g_autofree char *swaps = NULL;
    if (!g_file_get_contents("/proc/self/mountinfo", &mounts, NULL, error)
        || !g_file_get_contents("/proc/swaps", &swaps, NULL, error))
        return FALSE;
    g_auto(GStrv) mount_lines = g_strsplit(mounts, "\n", -1);
    g_auto(GStrv) swap_lines = g_strsplit(swaps, "\n", -1);
    if (!*mounts || !g_str_has_prefix(swaps, "Filename"))
        return io_error(error, EIO, "Kernel mount or swap information is incomplete");
    const char *drive;
    g_variant_get_child(medium->identity, 0, "&o", &drive);
    GVariantIter iterator;
    GVariant *object;
    g_variant_iter_init(&iterator, objects);
    while (g_variant_iter_next(&iterator, "{o@a{sa{sv}}}", NULL, &object)) {
        g_autoptr(GVariant) owned = object;
        g_autoptr(GVariant) block = property_map(owned, BLOCK);
        if (!is(block, "Drive", "&o", drive))
            continue;
        guint64 number;
        const char *device;
        struct stat info;
        if (!g_variant_lookup(block, "DeviceNumber", "t", &number)
            || !g_variant_lookup(block, "Device", "^&ay", &device)
            || stat(device, &info) != 0 || !S_ISBLK(info.st_mode) || info.st_rdev != number)
            return io_error(error, EBUSY, "A device on the selected drive changed");
        g_autofree char *id = g_strdup_printf("%u:%u", major((dev_t) number), minor((dev_t) number));
        g_autofree char *holders_path = g_build_filename("/sys/dev/block", id, "holders", NULL);
        g_autoptr(GDir) holders = g_dir_open(holders_path, 0, error);
        if (!holders)
            return FALSE;
        if (g_dir_read_name(holders))
            return io_error(error, EBUSY, "The drive is held by another device");
        for (char **line = mount_lines; *line && **line; line++) {
            g_auto(GStrv) fields = g_strsplit(*line, " ", 4);
            if (g_strv_length(fields) < 4 || g_str_equal(fields[2], id))
                return io_error(error, EBUSY, "The drive is mounted or mount information is incomplete");
        }
        for (char **line = swap_lines + 1; *line && **line; line++) {
            gsize length = strcspn(*line, " \t");
            g_autofree char *encoded = g_strndup(*line, length);
            g_autofree char *swap = g_strcompress(encoded);
            struct stat entry;
            if (g_str_equal(swap, device)
                || (stat(swap, &entry) == 0 && S_ISBLK(entry.st_mode) && entry.st_rdev == number))
                return io_error(error, EBUSY, "The drive is used for swap");
        }
    }
    return TRUE;
}

gboolean
grid_media_save(int source, guint64 size, const char *destination, GError **error)
{
    g_autofree char *parent = g_path_get_dirname(destination);
    g_autofree char *name = g_path_get_basename(destination);
    int directory = open(parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directory < 0)
        return io_error(error, errno, "Cannot open the destination folder");

    g_autofree char *temporary = NULL;
    g_autofree char *leaf = NULL;
    g_autofree char *buffer = NULL;
    g_autofree char *descriptor_path = NULL;
    gboolean success = FALSE;
    struct stat entry;
    struct statvfs space;
    int exists = fstatat(directory, name, &entry, AT_SYMLINK_NOFOLLOW);
    if (exists == 0 || errno != ENOENT) {
        io_error(error, exists == 0 ? EEXIST : errno, "Cannot create the image");
        goto done;
    }
    if (fstatvfs(directory, &space) < 0) {
        io_error(error, errno, "Cannot check available space");
        goto done;
    }
    if (!space.f_frsize || size / space.f_frsize + (size % space.f_frsize != 0) > space.f_bavail) {
        io_error(error, ENOSPC, "Not enough free space for the image");
        goto done;
    }

    // Anchor creation and publication to the same open directory.
    temporary = g_strdup_printf("/proc/self/fd/%d/.grid-image-XXXXXX", directory);
    int output = g_mkstemp_full(temporary, O_RDWR | O_CLOEXEC, 0600);
    if (output < 0) {
        io_error(error, errno, "Cannot create a temporary image");
        goto done;
    }
    leaf = g_path_get_basename(temporary);
    buffer = g_malloc(1024 * 1024);
    descriptor_path = g_strdup_printf("/proc/self/fd/%d", output);
    guint64 remaining = size;
    while (remaining) {
        ssize_t count = read(source, buffer, MIN(remaining, 1024 * 1024));
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0) {
            io_error(error, count < 0 ? errno : EIO, "The source image could not be read in full");
            break;
        }
        for (ssize_t written = 0; written < count;) {
            ssize_t amount = write(output, buffer + written, count - written);
            if (amount < 0 && errno == EINTR)
                continue;
            if (amount <= 0) {
                io_error(error, amount < 0 ? errno : EIO, "Cannot write the image");
                goto cleanup;
            }
            written += amount;
        }
        remaining -= count;
    }
    if (!remaining) {
        if (fsync(output) < 0)
            io_error(error, errno, "Cannot flush the image");
        else if (linkat(AT_FDCWD, descriptor_path, directory, name, AT_SYMLINK_FOLLOW) < 0)
            io_error(error, errno, "Cannot publish the image");
        else
            success = TRUE;
    }
cleanup:
    close(output);
    unlinkat(directory, leaf, 0);
done:
    close(directory);
    return success;
}

gboolean
grid_media_perform(const GridMedium *medium, const char *filesystem, const char *destination, GError **error)
{
    if (filesystem ? (!g_str_equal(filesystem, "vfat") && !g_str_equal(filesystem, "ext4"))
                   : (!destination || !g_path_is_absolute(destination))) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Unsupported media operation.");
        return FALSE;
    }
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, error);
    g_autoptr(GVariant) objects = bus ? snapshot(bus, error) : NULL;
    if (!objects)
        return FALSE;
    g_autoptr(GridMedium) actual = grid_media_candidate(objects, medium->path, filesystem != NULL);
    if (!actual || !g_variant_equal(actual->identity, medium->identity))
        return io_error(error, EBUSY, "Device changed or is protected. Retrieve devices again");

    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    if (filesystem) {
        if (!check_kernel_use(objects, actual, error)) {
            g_variant_builder_clear(&options);
            return FALSE;
        }
        g_autoptr(GVariant) reply = g_dbus_connection_call_sync(bus, SERVICE, actual->path,
            BLOCK, "Format", g_variant_new("(sa{sv})", filesystem, &options), G_VARIANT_TYPE_UNIT,
            G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION, G_MAXINT, NULL, error);
        return reply != NULL;
    }

    g_variant_builder_add(&options, "{sv}", "flags", g_variant_new_int32(O_EXCL | O_CLOEXEC));
    g_autoptr(GUnixFDList) list = NULL;
    g_autoptr(GVariant) reply = g_dbus_connection_call_with_unix_fd_list_sync(bus, SERVICE, actual->path,
        BLOCK, "OpenDevice", g_variant_new("(sa{sv})", "r", &options), G_VARIANT_TYPE("(h)"),
        G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION, -1, NULL, &list, NULL, error);
    if (!reply)
        return FALSE;
    gint handle;
    g_variant_get(reply, "(h)", &handle);
    if (!list)
        return io_error(error, EIO, "UDisks returned no source descriptor");
    int fd = g_unix_fd_list_get(list, handle, error);
    if (fd < 0)
        return FALSE;
    struct stat info;
    guint64 size;
    gboolean success;
    if (fstat(fd, &info) < 0 || !S_ISBLK(info.st_mode) || info.st_rdev != actual->number
        || ioctl(fd, BLKGETSIZE64, &size) < 0 || size != actual->size)
        success = io_error(error, EBUSY, "The source device changed");
    else
        success = grid_media_save(fd, size, destination, error);
    close(fd);
    return success;
}
