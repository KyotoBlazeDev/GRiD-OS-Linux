#pragma once

#include <gio/gio.h>

typedef struct {
    char *path;
    char *device;
    guint64 size;
    guint64 number;
    GVariant *identity;
} GridMedium;

void grid_medium_free(GridMedium *medium);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GridMedium, grid_medium_free)
GPtrArray *grid_media_discover(gboolean formatting, GError **error);
GridMedium *grid_media_candidate(GVariant *objects, const char *path, gboolean formatting);
gboolean grid_media_perform(const GridMedium *medium, const char *filesystem,
                            const char *destination, GError **error);
gboolean grid_media_save(int source, guint64 size, const char *destination, GError **error);
