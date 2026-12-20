#include "compass-core.h"

static const char *const valid =
    "MemTotal: 16384 kB\nMemFree: 1024 kB\n"
    "Active(anon): 4096 kB\nInactive(anon): 2048 kB\n"
    "Active(file): 3072 kB\nInactive(file): 1024 kB\n"
    "Active: 7168 kB\nCached: 20000 kB\nShmem: 20000 kB\nMemAvailable: 8192 kB\n";

static void
test_partition(void)
{
    CompassUsage usage;
    g_assert_true(compass_usage_parse(valid, &usage));
    g_assert_cmpuint(usage.system, ==, 5120);
    g_assert_cmpuint(usage.application, ==, 6144);
    g_assert_cmpuint(usage.data, ==, 4096);
    g_assert_cmpuint(usage.free, ==, 1024);
    g_assert_cmpuint(usage.system + usage.application + usage.data + usage.free, ==, 16384);
}

static void
test_invalid(void)
{
    CompassUsage usage = {0};
    g_assert_false(compass_usage_parse("MemTotal: 1 kB\n", &usage));
    g_autofree char *duplicate = g_strconcat(valid, "MemFree: 1024 kB\n", NULL);
    g_assert_false(compass_usage_parse(duplicate, &usage));
    const char *const invalid[] = {"-1 kB", "18446744073709551616 kB", "1 B", "18000 kB"};
    for (guint i = 0; i < G_N_ELEMENTS(invalid); i++) {
        g_autofree char *sample = g_strdup_printf("MemTotal: 16384 kB\nMemFree: %s\n%s",
                                                 invalid[i], strstr(valid, "Active(anon)"));
        g_assert_false(compass_usage_parse(sample, &usage));
    }
    g_assert_cmpuint(usage.free, ==, 0);
}

static void
test_prefix(void)
{
    const char *const titles[] = {"GRiDManager", "GRiDPrint", "GRiD"};
    g_assert_cmpint(compass_prefix("grid", titles, 3), ==, 2);
    g_assert_cmpint(compass_prefix("gridm", titles, 3), ==, 0);
    g_assert_cmpint(compass_prefix("gridp", titles, 3), ==, 1);
    g_assert_cmpint(compass_prefix("", titles, 3), ==, -1);
    g_assert_cmpint(compass_prefix("missing", titles, 3), ==, -1);
}

static void
test_movement(void)
{
    g_assert_cmpint(compass_move(-1, 23, 1, TRUE), ==, 0);
    g_assert_cmpint(compass_move(-1, 23, -1, TRUE), ==, 22);
    g_assert_cmpint(compass_move(22, 23, 1, TRUE), ==, -1);
    g_assert_cmpint(compass_move(0, 23, -12, FALSE), ==, 0);
    g_assert_cmpint(compass_move(15, 23, 12, FALSE), ==, 22);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/compass/usage/partition", test_partition);
    g_test_add_func("/compass/usage/invalid", test_invalid);
    g_test_add_func("/compass/forms/prefix", test_prefix);
    g_test_add_func("/compass/forms/movement", test_movement);
    return g_test_run();
}
