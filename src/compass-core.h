#pragma once

#include <glib.h>

typedef struct {
    guint64 system;
    guint64 application;
    guint64 data;
    guint64 free;
} CompassUsage;

gboolean compass_usage_parse(const char *meminfo, CompassUsage *result);
int compass_prefix(const char *query, const char *const *titles, guint length);
int compass_move(int selected, int length, int step, gboolean wrap);
