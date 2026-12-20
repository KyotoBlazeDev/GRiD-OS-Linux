#pragma once

#include <gio/gdesktopappinfo.h>

#define GRID_INSTALLER_HINT "Press F11 to exit fullscreen and access the installer."

gboolean grid_has_live_installer(void);

typedef enum {
    GRID_MATCH_NONE,
    GRID_MATCH_DESCRIPTION,
    GRID_MATCH_TITLE,
    GRID_MATCH_PREFIX,
    GRID_MATCH_EXACT
} GridMatch;

GridMatch grid_match(const char *title, const char *description, const char *query);
GList *grid_applications(void);
gboolean grid_needs_authentication(GDesktopAppInfo *app);
gboolean grid_launch(const char *id, GAppLaunchContext *context, GError **error);

typedef enum { GRID_DEVICE, GRID_TITLE, GRID_SUBJECT, GRID_KIND } GridSort;

const char *grid_sort_name(GridSort sort);
gint grid_compare_catalog(const char *left, const char *right,
                          const char *left_title, const char *right_title);
