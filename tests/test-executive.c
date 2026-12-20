#include "executive-core.h"

static void
test_match(void)
{
    g_autofree char *query = g_utf8_casefold("ÉDITEUR", -1);
    g_assert_cmpint(grid_match("Éditeur", NULL, query), ==, GRID_MATCH_EXACT);
    g_assert_cmpint(grid_match("Éditeur de texte", NULL, query), ==, GRID_MATCH_PREFIX);
    g_assert_cmpint(grid_match("Mon éditeur", NULL, query), ==, GRID_MATCH_TITLE);
    g_assert_cmpint(grid_match("Writer", "Un éditeur", query), ==, GRID_MATCH_DESCRIPTION);
    g_assert_cmpint(grid_match("Writer", NULL, query), ==, GRID_MATCH_NONE);
    g_assert_cmpint(grid_match("Writer", NULL, ""), ==, GRID_MATCH_TITLE);
}

static GDesktopAppInfo *
desktop_app(const char *exec, gboolean elevated)
{
    g_autoptr(GKeyFile) file = g_key_file_new();
    g_key_file_set_string(file, "Desktop Entry", "Type", "Application");
    g_key_file_set_string(file, "Desktop Entry", "Name", "Test application");
    g_key_file_set_string(file, "Desktop Entry", "Exec", exec);
    g_key_file_set_boolean(file, "Desktop Entry", "X-KDE-SubstituteUID", elevated);
    return g_desktop_app_info_new_from_keyfile(file);
}

static void
test_authentication(void)
{
    g_autoptr(GDesktopAppInfo) normal = desktop_app("/bin/true", FALSE);
    g_autoptr(GDesktopAppInfo) explicit = desktop_app("/bin/true", TRUE);
    g_autoptr(GDesktopAppInfo) helper = desktop_app("/bin/true /usr/bin/pkexec", FALSE);
    g_assert_nonnull(normal);
    g_assert_false(grid_needs_authentication(normal));
    g_assert_true(grid_needs_authentication(explicit));
    g_assert_true(grid_needs_authentication(helper));
}

static void
test_missing_entry(void)
{
    g_autoptr(GError) error = NULL;
    g_assert_false(grid_launch("org.gridos.MissingTestApplication.desktop", NULL, &error));
    g_assert_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND);
}

static void
test_catalog_sort(void)
{
    g_assert_cmpstr(grid_sort_name(GRID_DEVICE), ==, "Device");
    g_assert_cmpstr(grid_sort_name(GRID_KIND), ==, "Kind");
    g_assert_cmpint(grid_compare_catalog("Run", "Text", "Zebra", "Alpha"), <, 0);
    g_assert_cmpint(grid_compare_catalog("Programs", "Programs", "Alpha", "Zebra"), <, 0);
    g_assert_cmpint(grid_compare_catalog("Programs", "Programs", "Alpha", "Alpha"), ==, 0);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/executive/match", test_match);
    g_test_add_func("/executive/catalog-sort", test_catalog_sort);
    g_test_add_func("/executive/authentication", test_authentication);
    g_test_add_func("/executive/missing-entry", test_missing_entry);
    return g_test_run();
}
