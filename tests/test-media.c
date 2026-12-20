#define _GNU_SOURCE
#include "media-core.h"

#include <fcntl.h>
#include <glib/gstdio.h>
#include <unistd.h>

#define DISK "/org/freedesktop/UDisks2/block_devices/fixture"
#define PARTITION DISK "1"

static GVariant *
fixture(const char *match, const char *replacement)
{
    g_autofree char *text = NULL;
    g_assert_true(g_file_get_contents("tests/media-fixture.gvariant", &text, NULL, NULL));
    g_autoptr(GString) modified = g_string_new(text);
    if (match)
        g_assert_cmpuint(g_string_replace(modified, match, replacement, 0), >, 0);
    g_autoptr(GError) error = NULL;
    GVariant *result = g_variant_parse(G_VARIANT_TYPE("a{oa{sa{sv}}}"),
                                      modified->str, NULL, NULL, &error);
    g_assert_no_error(error);
    return result;
}

static void
test_candidates(void)
{
    g_autoptr(GVariant) objects = fixture(NULL, NULL);
    g_autoptr(GridMedium) format = grid_media_candidate(objects, PARTITION, TRUE);
    g_autoptr(GridMedium) copy = grid_media_candidate(objects, DISK, FALSE);
    g_assert_nonnull(format);
    g_assert_nonnull(copy);
    g_assert_cmpstr(format->device, ==, "/dev/grid-test1");
    g_assert_cmpuint(copy->size, ==, 1000000);
    g_assert_null(grid_media_candidate(objects, DISK, TRUE));
    g_assert_null(grid_media_candidate(objects, PARTITION, FALSE));

    g_autoptr(GVariant) changed = fixture("uint64 23", "uint64 24");
    g_autoptr(GridMedium) replacement = grid_media_candidate(changed, PARTITION, TRUE);
    g_assert_nonnull(replacement);
    g_assert_false(g_variant_equal(format->identity, replacement->identity));
}

static void
test_protections(void)
{
    const char *const restrictions[][2] = {
        {"'vfat'", "'ext4'"},
        {"'Removable': <true>", "'Removable': <false>"},
        {"'MediaAvailable': <true>", "'MediaAvailable': <false>"},
        {"'ReadOnly': <false>", "'ReadOnly': <true>"},
        {"'HintSystem': <false>", "'HintSystem': <true>"},
        {"'HintIgnore': <false>", "'HintIgnore': <true>"},
        {"'usb'", "'ata'"},
        {"@aay []", "@aay [b'/mnt/grid']"},
        {"'0x0c'", "'0xef'"},
        {"'IsContainer': <false>", "'IsContainer': <true>"},
        {"'MDRaidMember': <objectpath '/'>", "'MDRaidMember': <objectpath '/raid'>"}
    };
    for (guint i = 0; i < G_N_ELEMENTS(restrictions); i++) {
        g_autoptr(GVariant) objects = fixture(restrictions[i][0], restrictions[i][1]);
        g_assert_null(grid_media_candidate(objects, PARTITION, TRUE));
    }
}

static void
test_copy(void)
{
    g_autoptr(GError) error = NULL;
    g_autofree char *directory = g_dir_make_tmp("grid-media-test-XXXXXX", &error);
    g_assert_no_error(error);
    g_autofree char *input = g_build_filename(directory, "source", NULL);
    g_autofree char *output = g_build_filename(directory, "copy.img", NULL);
    g_autofree char *partial = g_build_filename(directory, "partial.img", NULL);
    g_autofree char *symbolic = g_build_filename(directory, "symlink.img", NULL);
    const char content[] = {'G', '\0', 'R', 'i', 'D'};
    g_assert_true(g_file_set_contents(input, content, sizeof(content), &error));
    int fd = g_open(input, O_RDONLY | O_CLOEXEC, 0);
    g_assert_cmpint(fd, >=, 0);
    g_assert_true(grid_media_save(fd, sizeof(content), output, &error));
    g_assert_no_error(error);
    g_autofree char *copied = NULL;
    gsize bytes;
    g_assert_true(g_file_get_contents(output, &copied, &bytes, &error));
    g_assert_cmpmem(copied, bytes, content, sizeof(content));
    g_assert_false(grid_media_save(fd, 1, output, &error));
    g_assert_error(error, G_IO_ERROR, G_IO_ERROR_EXISTS);
    g_clear_error(&error);
    g_assert_cmpint(symlink("missing", symbolic), ==, 0);
    g_assert_false(grid_media_save(fd, 1, symbolic, &error));
    g_assert_error(error, G_IO_ERROR, G_IO_ERROR_EXISTS);
    g_clear_error(&error);
    g_assert_cmpint(lseek(fd, 0, SEEK_SET), ==, 0);
    g_assert_false(grid_media_save(fd, sizeof(content) + 1, partial, &error));
    g_assert_nonnull(error);
    g_assert_false(g_file_test(partial, G_FILE_TEST_EXISTS));
    close(fd);
    g_assert_cmpint(g_unlink(symbolic), ==, 0);
    g_assert_cmpint(g_unlink(output), ==, 0);
    g_assert_cmpint(g_unlink(input), ==, 0);
    g_assert_cmpint(g_rmdir(directory), ==, 0);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/media/candidates", test_candidates);
    g_test_add_func("/media/protections", test_protections);
    g_test_add_func("/media/copy", test_copy);
    return g_test_run();
}
