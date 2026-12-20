#include "compass-core.h"

#include <errno.h>

gboolean
compass_usage_parse(const char *meminfo, CompassUsage *result)
{
    static const char *const keys[] = {
        "MemTotal", "MemFree", "Active(anon)", "Inactive(anon)", "Active(file)", "Inactive(file)"
    };
    guint64 value[G_N_ELEMENTS(keys)] = {0};
    guint seen = 0;
    g_auto(GStrv) lines = g_strsplit(meminfo, "\n", -1);
    for (char **line = lines; *line; line++) {
        char *separator = strchr(*line, ':');
        if (!separator)
            continue;
        *separator = '\0';
        for (guint i = 0; i < G_N_ELEMENTS(keys); i++) {
            if (!g_str_equal(*line, keys[i]))
                continue;
            const char *number = separator + 1;
            while (g_ascii_isspace(*number))
                number++;
            if ((seen & (1u << i)) || !g_ascii_isdigit(*number))
                return FALSE;
            char *end;
            errno = 0;
            value[i] = g_ascii_strtoull(number, &end, 10);
            if (errno == ERANGE || !g_ascii_isspace(*end) || !g_str_equal(g_strstrip(end), "kB"))
                return FALSE;
            seen |= 1u << i;
            break;
        }
    }

    if (seen != (1u << G_N_ELEMENTS(keys)) - 1 || value[0] == 0)
        return FALSE;

    // Each LRU class is disjoint. Subtraction also catches inconsistent samples
    // without allowing the component sums to overflow.
    guint64 remaining = value[0];
    for (guint i = 1; i < G_N_ELEMENTS(keys); i++) {
        if (value[i] > remaining)
            return FALSE;
        remaining -= value[i];
    }
    *result = (CompassUsage) {
        .system = remaining,
        .application = value[2] + value[3],
        .data = value[4] + value[5],
        .free = value[1]
    };
    return TRUE;
}

int
compass_prefix(const char *query, const char *const *titles, guint length)
{
    if (!*query)
        return -1;
    g_autofree char *folded = g_utf8_casefold(query, -1);
    int prefix = -1;
    for (guint i = 0; i < length; i++) {
        g_autofree char *title = g_utf8_casefold(titles[i], -1);
        if (g_str_equal(title, folded))
            return i;
        if (prefix < 0 && g_str_has_prefix(title, folded))
            prefix = i;
    }
    return prefix;
}

int
compass_move(int selected, int length, int step, gboolean wrap)
{
    if (length <= 0)
        return -1;
    if (wrap)
        return ((selected + 1 + step + length + 1) % (length + 1)) - 1;
    return CLAMP(selected + step, 0, length - 1);
}
