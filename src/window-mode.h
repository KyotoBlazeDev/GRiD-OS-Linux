#pragma once

#include <gtk/gtk.h>

static inline void
grid_toggle_fullscreen(GtkWindow *window)
{
#if GTK_MAJOR_VERSION == 4
    gboolean fullscreen = gtk_window_is_fullscreen(window);
#else
    GdkWindow *surface = gtk_widget_get_window(GTK_WIDGET(window));
    gboolean fullscreen = surface && (gdk_window_get_state(surface) & GDK_WINDOW_STATE_FULLSCREEN);
#endif
    if (fullscreen)
        gtk_window_unfullscreen(window);
    else
        gtk_window_fullscreen(window);
}
