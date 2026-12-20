#include "executive-core.h"

gboolean
grid_has_live_installer(void)
{
    if (!g_file_test("/run/live/medium", G_FILE_TEST_IS_DIR))
        return FALSE;
    g_autoptr(GDesktopAppInfo) installer = g_desktop_app_info_new("calamares-install-debian.desktop");
    return installer != NULL;
}

GridMatch
grid_match(const char *title, const char *description, const char *query)
{
    g_autofree char *name = g_utf8_casefold(title, -1);
    if (!*query)
        return GRID_MATCH_TITLE;
    if (g_str_equal(name, query))
        return GRID_MATCH_EXACT;
    if (g_str_has_prefix(name, query))
        return GRID_MATCH_PREFIX;
    if (strstr(name, query))
        return GRID_MATCH_TITLE;
    g_autofree char *detail = g_utf8_casefold(description ? description : "", -1);
    return strstr(detail, query) ? GRID_MATCH_DESCRIPTION : GRID_MATCH_NONE;
}

static gint
compare_apps(gconstpointer a, gconstpointer b)
{
    gint order = g_utf8_collate(g_app_info_get_display_name(G_APP_INFO(a)),
                                g_app_info_get_display_name(G_APP_INFO(b)));
    return order ? order : g_strcmp0(g_app_info_get_id(G_APP_INFO(a)),
                                    g_app_info_get_id(G_APP_INFO(b)));
}

GList *
grid_applications(void)
{
    GList *entries = g_app_info_get_all();
    for (GList *item = entries, *next; item; item = next) {
        next = item->next;
        GAppInfo *app = item->data;
        if (!G_IS_DESKTOP_APP_INFO(app) || !g_app_info_should_show(app)
            || g_strcmp0(g_app_info_get_id(app), "grid-executive.desktop") == 0) {
            entries = g_list_delete_link(entries, item);
            g_object_unref(app);
        }
    }
    return g_list_sort(entries, compare_apps);
}

gboolean
grid_needs_authentication(GDesktopAppInfo *app)
{
    static const char * const helpers[] = {
        "pkexec", "gksu", "gksudo", "kdesu", "lxqt-sudo", "sudo", "gufw", NULL
    };
    const char *id = g_app_info_get_id(G_APP_INFO(app));
    if (g_desktop_app_info_get_boolean(app, "X-KDE-SubstituteUID")
        || g_strcmp0(id, "gufw.desktop") == 0 || g_strcmp0(id, "org.gufw.Gufw.desktop") == 0)
        return TRUE;

    const char *command = g_app_info_get_commandline(G_APP_INFO(app));
    g_auto(GStrv) arguments = NULL;
    if (!command || !g_shell_parse_argv(command, NULL, &arguments, NULL))
        return FALSE;
    for (char **arg = arguments; *arg; arg++) {
        g_autofree char *basename = g_path_get_basename(*arg);
        if (g_strv_contains(helpers, basename))
            return TRUE;
    }
    return FALSE;
}

gboolean
grid_launch(const char *id, GAppLaunchContext *context, GError **error)
{
    g_autoptr(GDesktopAppInfo) app = g_desktop_app_info_new(id);
    if (!app) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                            "The desktop entry is no longer available.");
        return FALSE;
    }
    return g_app_info_launch(G_APP_INFO(app), NULL, context, error);
}

const char *
grid_sort_name(GridSort sort)
{
    static const char *const names[] = {"Device", "Title", "Subject", "Kind"};
    return names[sort];
}

gint
grid_compare_catalog(const char *left, const char *right,
                     const char *left_title, const char *right_title)
{
    gint order = g_utf8_collate(left, right);
    return order ? order : g_utf8_collate(left_title, right_title);
}
