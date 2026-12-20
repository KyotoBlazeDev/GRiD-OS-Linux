#include <gtk/gtk.h>

#include "executive-core.h"
#include "window-mode.h"

#define ASSET_DIR "/usr/share/gridos"
#define READY "Select an application and press Enter. F1 for Help."

typedef struct {
    GtkWindow *window;
    GtkWidget *search;
    GtkListBox *list;
    GtkScrolledWindow *scroll;
    GtkLabel *fields;
    GtkLabel *status;
    GPtrArray *rows;
    gboolean pending;
    GridSort sort;
    char *rom_directory;
    char *mame;
} Executive;

typedef struct {
    GtkListBoxRow *widget;
    GDesktopAppInfo *app;
    char *title;
    char *description;
    guint position;
} Entry;

static void
entry_free(gpointer data)
{
    Entry *entry = data;
    g_clear_object(&entry->app);
    g_free(entry->title);
    g_free(entry->description);
    g_free(entry);
}

static void
executive_free(gpointer data)
{
    Executive *ui = data;
    g_ptr_array_unref(ui->rows);
    g_free(ui->rom_directory);
    g_free(ui->mame);
    g_free(ui);
}

static void
append(GtkWidget *box, GtkWidget *child)
{
#if GTK_MAJOR_VERSION == 4
    gtk_box_append(GTK_BOX(box), child);
#else
    gtk_container_add(GTK_CONTAINER(box), child);
#endif
}

static void
set_child(GtkWidget *parent, GtkWidget *child)
{
#if GTK_MAJOR_VERSION == 4
    if (GTK_IS_WINDOW(parent))
        gtk_window_set_child(GTK_WINDOW(parent), child);
    else if (GTK_IS_SCROLLED_WINDOW(parent))
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), child);
    else
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(parent), child);
#else
    gtk_container_add(GTK_CONTAINER(parent), child);
#endif
}

#if GTK_MAJOR_VERSION == 3
static void
close_dialog(GtkDialog *dialog, int response, gpointer unused)
{
    (void) response;
    (void) unused;
    gtk_widget_destroy(GTK_WIDGET(dialog));
}
#endif

static void
message(Executive *ui, GtkMessageType type, const char *title, const char *detail)
{
#if GTK_MAJOR_VERSION == 4
    (void) type;
    g_autoptr(GtkAlertDialog) alert = gtk_alert_dialog_new("%s", title);
    gtk_alert_dialog_set_detail(alert, detail);
    gtk_alert_dialog_set_modal(alert, TRUE);
    gtk_alert_dialog_show(alert, ui->window);
#else
    GtkWidget *dialog = gtk_message_dialog_new(ui->window,
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, type, GTK_BUTTONS_CLOSE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail);
    g_signal_connect(dialog, "response", G_CALLBACK(close_dialog), NULL);
    gtk_window_present(GTK_WINDOW(dialog));
#endif
}

static void
help(Executive *ui)
{
    message(ui, GTK_MESSAGE_INFO, "Executive Help",
        "Type a title to select an application. Use the arrow or Page keys to move, "
        "Enter to run, and Esc to return to the title field.\n\n"
        "Ctrl acts as CODE. Ctrl+Enter runs the selection, Ctrl+Esc clears the title, "
        "and Ctrl+? or F1 opens Help. F11 toggles fullscreen.\n\n"
        "F5 sorts by Device, F6 by Title, F7 by Subject, and F8 by Kind.\n\n"
        "Use the desktop authentication prompt for applications that require administrator access.");
}

static void
failed(Executive *ui, const char *detail)
{
    gtk_label_set_text(ui->status, "Failed to start application.");
    message(ui, GTK_MESSAGE_ERROR, "Failed to start application", detail);
}

static void
mame_finished(GObject *source, GAsyncResult *result, gpointer data)
{
    GWeakRef *window = data;
    g_autoptr(GObject) parent = g_weak_ref_get(window);
    g_weak_ref_clear(window);
    g_free(window);
    g_autoptr(GError) error = NULL;
    g_autofree char *diagnostic = NULL;
    gboolean read = g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source), result,
                                                        NULL, &diagnostic, &error);
    if (!parent || (read && g_subprocess_get_successful(G_SUBPROCESS(source))))
        return;
    Executive *ui = g_object_get_data(parent, "executive");
    failed(ui, error ? error->message : (diagnostic && *diagnostic ? diagnostic : "MAME exited early."));
}

static void choose_media(Executive *ui, gboolean bubble);

static void
media_result(Executive *ui, GFile *file, gboolean bubble)
{
    g_autofree char *path = file ? g_file_get_path(file) : NULL;
    if (path && !bubble) {
        ui->rom_directory = g_steal_pointer(&path);
        choose_media(ui, TRUE);
        return;
    }

    ui->pending = FALSE;
    gtk_label_set_text(ui->status, READY);
    if (path) {
        g_autofree char *config = g_build_filename(g_get_user_data_dir(), "gridos", "mame", "cfg", NULL);
        g_autofree char *nvram = g_build_filename(g_get_user_data_dir(), "gridos", "mame", "nvram", NULL);
        g_autoptr(GError) error = NULL;
        const char *argv[] = {ui->mame, "grid1101", "-window", "-skip_gameinfo", "-rompath",
            ui->rom_directory, "-mbm", path, "-cfg_directory", config, "-nvram_directory", nvram, NULL};
        if (g_mkdir_with_parents(config, 0700) || g_mkdir_with_parents(nvram, 0700)) {
            failed(ui, "Could not create the MAME state directories.");
        } else {
            g_autoptr(GSubprocess) process = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDERR_PIPE, &error);
            if (!process) {
                failed(ui, error->message);
            } else {
                GWeakRef *window = g_new0(GWeakRef, 1);
                g_weak_ref_init(window, ui->window);
                g_subprocess_communicate_utf8_async(process, NULL, NULL, mame_finished, window);
            }
        }
    } else if (file) {
        failed(ui, "Choose a local path for Compass media.");
    }
    g_clear_pointer(&ui->rom_directory, g_free);
    g_clear_pointer(&ui->mame, g_free);
}

#if GTK_MAJOR_VERSION == 4
static void
media_response(GObject *source, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkWindow) parent = data;
    gboolean bubble = GPOINTER_TO_INT(g_object_get_data(source, "bubble"));
    g_autoptr(GError) error = NULL;
    g_autoptr(GFile) file = bubble
        ? gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), result, &error)
        : gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(source), result, &error);
    Executive *ui = g_object_get_data(G_OBJECT(parent), "executive");
    media_result(ui, file, bubble);
    if (error && !g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED)
        && !g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED))
        failed(ui, error->message);
}
#else
static void
media_response(GtkNativeDialog *dialog, int response, gpointer data)
{
    Executive *ui = data;
    g_autoptr(GtkWindow) parent = g_object_ref(ui->window);
    gboolean bubble = gtk_file_chooser_get_action(GTK_FILE_CHOOSER(dialog)) == GTK_FILE_CHOOSER_ACTION_OPEN;
    g_autoptr(GFile) file = response == GTK_RESPONSE_ACCEPT
        ? gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog)) : NULL;
    g_object_unref(dialog);
    media_result(ui, file, bubble);
}
#endif

static void
choose_media(Executive *ui, gboolean bubble)
{
    const char *title = bubble ? "Choose a Compass 1101 .bubble image"
                               : "Choose the directory containing grid1101 ROMs";
#if GTK_MAJOR_VERSION == 4
    g_autoptr(GtkFileDialog) dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, title);
    gtk_file_dialog_set_modal(dialog, TRUE);
    g_object_set_data(G_OBJECT(dialog), "bubble", GINT_TO_POINTER(bubble));
    if (bubble)
        gtk_file_dialog_open(dialog, ui->window, NULL, media_response, g_object_ref(ui->window));
    else
        gtk_file_dialog_select_folder(dialog, ui->window, NULL, media_response, g_object_ref(ui->window));
#else
    GtkFileChooserNative *dialog = gtk_file_chooser_native_new(title,
        ui->window, bubble ? GTK_FILE_CHOOSER_ACTION_OPEN : GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
        "Select", "Cancel");
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(dialog), TRUE);
    g_signal_connect(dialog, "response", G_CALLBACK(media_response), ui);
    g_object_set_data_full(G_OBJECT(dialog), "parent", g_object_ref(ui->window), g_object_unref);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(dialog));
#endif
}

static void
launch_app(Executive *ui, const char *id)
{
    g_autoptr(GdkAppLaunchContext) context =
        gdk_display_get_app_launch_context(gtk_widget_get_display(GTK_WIDGET(ui->window)));
    g_autoptr(GError) error = NULL;
    ui->pending = FALSE;
    if (grid_launch(id, G_APP_LAUNCH_CONTEXT(context), &error))
        gtk_label_set_text(ui->status, READY);
    else
        failed(ui, error ? error->message : "The desktop could not launch the application.");
}

#if GTK_MAJOR_VERSION == 4
static void
auth_response(GObject *source, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkWindow) parent = data;
    Executive *ui = g_object_get_data(G_OBJECT(parent), "executive");
    ui->pending = FALSE;
    if (gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), result, NULL) == 1)
        launch_app(ui, g_object_get_data(source, "desktop-id"));
}
#else
static void
auth_response(GtkDialog *dialog, int response, gpointer data)
{
    Executive *ui = data;
    g_autofree char *id = g_strdup(g_object_get_data(G_OBJECT(dialog), "desktop-id"));
    close_dialog(dialog, response, NULL);
    ui->pending = FALSE;
    if (response == GTK_RESPONSE_OK)
        launch_app(ui, id);
}
#endif

static void
activate_row(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
    (void) list;
    Executive *ui = data;
    if (!row || ui->pending)
        return;
    Entry *entry = g_object_get_data(G_OBJECT(row), "entry");
    if (!entry->app) {
        ui->mame = g_find_program_in_path("mame");
        if (!ui->mame && g_file_test("/usr/games/mame", G_FILE_TEST_IS_EXECUTABLE))
            ui->mame = g_strdup("/usr/games/mame");
        if (!ui->mame) {
            failed(ui, "Install the Debian mame package to run Compass 1101.");
            return;
        }
        ui->pending = TRUE;
        choose_media(ui, FALSE);
        return;
    }

    const char *id = g_app_info_get_id(G_APP_INFO(entry->app));
    if (grid_needs_authentication(entry->app)) {
        ui->pending = TRUE;
#if GTK_MAJOR_VERSION == 4
        g_autoptr(GtkAlertDialog) dialog = gtk_alert_dialog_new("Administrator access");
        const char *buttons[] = {"Cancel", "Continue", NULL};
        g_autofree char *detail = g_strdup_printf("%s may open the desktop’s password prompt.", entry->title);
        gtk_alert_dialog_set_detail(dialog, detail);
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);
        gtk_alert_dialog_set_modal(dialog, TRUE);
        g_object_set_data_full(G_OBJECT(dialog), "desktop-id", g_strdup(id), g_free);
        gtk_alert_dialog_choose(dialog, ui->window, NULL, auth_response, g_object_ref(ui->window));
#else
        GtkWidget *dialog = gtk_message_dialog_new(ui->window,
            GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING,
            GTK_BUTTONS_NONE, "Administrator access");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
            "%s may open the desktop’s password prompt.", entry->title);
        gtk_dialog_add_buttons(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL,
                               "Continue", GTK_RESPONSE_OK, NULL);
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
        g_object_set_data_full(G_OBJECT(dialog), "desktop-id", g_strdup(id), g_free);
        g_signal_connect(dialog, "response", G_CALLBACK(auth_response), ui);
        gtk_window_present(GTK_WINDOW(dialog));
#endif
    } else {
        launch_app(ui, id);
    }
}

static void
selection_changed(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
    (void) list;
    Executive *ui = data;
    Entry *entry = row ? g_object_get_data(G_OBJECT(row), "entry") : NULL;
    g_autofree char *fields = g_strdup_printf("Device  %s    Subject  Programs    Title  %s    Kind  %s",
        !entry ? "" : entry->app ? "Local system" : "Compass emulator",
        entry ? entry->title : "", entry ? "Run" : "");
    gtk_label_set_text(ui->fields, fields);
}

static void
filter(GtkEditable *editable, gpointer data)
{
    Executive *ui = data;
#if GTK_MAJOR_VERSION == 4
    const char *text = gtk_editable_get_text(editable);
#else
    const char *text = gtk_entry_get_text(GTK_ENTRY(editable));
#endif
    g_autofree char *query = g_utf8_casefold(text, -1);
    GtkListBoxRow *best = NULL;
    GridMatch highest = GRID_MATCH_NONE;
    for (guint i = 0; i < ui->rows->len; i++) {
        GtkListBoxRow *row = gtk_list_box_get_row_at_index(ui->list, i);
        Entry *entry = g_object_get_data(G_OBJECT(row), "entry");
        GridMatch match = grid_match(entry->title, entry->description, query);
        gtk_widget_set_visible(GTK_WIDGET(entry->widget), match != GRID_MATCH_NONE);
        if (match > highest) {
            highest = match;
            best = entry->widget;
        }
    }
    gtk_list_box_select_row(ui->list, best);
}

static void
add_row(Executive *ui, GDesktopAppInfo *app, const char *title, const char *description)
{
    Entry *entry = g_new0(Entry, 1);
    entry->app = app ? g_object_ref(app) : NULL;
    entry->title = g_strdup(title);
    entry->description = g_strdup(description);
    entry->position = ui->rows->len;
    entry->widget = GTK_LIST_BOX_ROW(gtk_list_box_row_new());
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *name = gtk_label_new(title);
    gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(name), 0);
    gtk_widget_set_hexpand(name, TRUE);
    append(row, name);
    append(row, gtk_label_new("Run"));
    set_child(GTK_WIDGET(entry->widget), row);
    gtk_widget_set_tooltip_text(GTK_WIDGET(entry->widget), description);
    g_object_set_data(G_OBJECT(entry->widget), "entry", entry);
    gtk_list_box_insert(ui->list, GTK_WIDGET(entry->widget), -1);
    g_ptr_array_add(ui->rows, entry);
}

static const char *
entry_key(const Entry *entry, GridSort sort)
{
    switch (sort) {
    case GRID_DEVICE: return entry->app ? "Local system" : "Compass emulator";
    case GRID_SUBJECT: return "Programs";
    case GRID_KIND: return "Run";
    case GRID_TITLE: return entry->title;
    }
    return "";
}

static gint
compare_rows(GtkListBoxRow *left, GtkListBoxRow *right, gpointer data)
{
    Executive *ui = data;
    const Entry *a = g_object_get_data(G_OBJECT(left), "entry");
    const Entry *b = g_object_get_data(G_OBJECT(right), "entry");
    gint order = grid_compare_catalog(entry_key(a, ui->sort), entry_key(b, ui->sort),
                                      a->title, b->title);
    return order ? order : (a->position > b->position) - (a->position < b->position);
}

static gboolean
shortcuts(Executive *ui, guint key, GdkModifierType state)
{
    if (key == GDK_KEY_F11) {
        grid_toggle_fullscreen(ui->window);
        return TRUE;
    }
    if (key >= GDK_KEY_F5 && key <= GDK_KEY_F8) {
        ui->sort = key - GDK_KEY_F5;
        gtk_list_box_set_sort_func(ui->list, compare_rows, ui, NULL);
        g_autofree char *notice = g_strdup_printf("Sorted by %s. F1 for Help.", grid_sort_name(ui->sort));
        gtk_label_set_text(ui->status, notice);
        return TRUE;
    }
    GtkWidget *focus = gtk_window_get_focus(ui->window);
    gboolean in_search = focus && (focus == ui->search || gtk_widget_is_ancestor(focus, ui->search));
    gboolean in_list = focus && (focus == GTK_WIDGET(ui->list)
                                 || gtk_widget_is_ancestor(focus, GTK_WIDGET(ui->list)));
    gboolean code = (state & GDK_CONTROL_MASK) != 0;
    gboolean enter = key == GDK_KEY_Return || key == GDK_KEY_KP_Enter;
    if (key == GDK_KEY_F1 || (code && (key == GDK_KEY_question || key == GDK_KEY_slash))) {
        help(ui);
        return TRUE;
    }
    if (enter && (in_search || in_list || code)) {
        activate_row(ui->list, gtk_list_box_get_selected_row(ui->list), ui);
        return TRUE;
    }
    if (key == GDK_KEY_Escape && (in_list || code)) {
        if (code) {
#if GTK_MAJOR_VERSION == 4
            gtk_editable_set_text(GTK_EDITABLE(ui->search), "");
#else
            gtk_entry_set_text(GTK_ENTRY(ui->search), "");
#endif
        }
        gtk_widget_grab_focus(ui->search);
        return TRUE;
    }
    if ((in_search || in_list) && !(state & gtk_accelerator_get_default_mod_mask())) {
        gboolean page = key == GDK_KEY_Page_Up || key == GDK_KEY_Page_Down;
        if (!page && key != GDK_KEY_Up && key != GDK_KEY_Down)
            return FALSE;
        GtkListBoxRow *selected = gtk_list_box_get_selected_row(ui->list);
        if (selected) {
            int index = gtk_list_box_row_get_index(selected);
            int direction = key == GDK_KEY_Up || key == GDK_KEY_Page_Up ? -1 : 1;
#if GTK_MAJOR_VERSION == 4
            int row_height = MAX(1, gtk_widget_get_height(GTK_WIDGET(selected)));
#else
            int row_height = MAX(1, gtk_widget_get_allocated_height(GTK_WIDGET(selected)));
#endif
            int remaining = page ? MAX(1, (int) gtk_adjustment_get_page_size(
                gtk_scrolled_window_get_vadjustment(ui->scroll)) / row_height - 1) : 1;
            GtkListBoxRow *target = selected;
            for (index += direction; index >= 0 && index < (int) ui->rows->len; index += direction) {
                GtkListBoxRow *row = gtk_list_box_get_row_at_index(ui->list, index);
                if (gtk_widget_get_visible(GTK_WIDGET(row))) {
                    target = row;
                    if (--remaining == 0)
                        break;
                }
            }
            gtk_list_box_select_row(ui->list, target);
            gtk_widget_grab_focus(GTK_WIDGET(target));
        }
        return TRUE;
    }
    return FALSE;
}

#if GTK_MAJOR_VERSION == 4
static gboolean
on_key(GtkEventControllerKey *controller, guint key, guint code, GdkModifierType state, gpointer data)
{
    (void) controller;
    (void) code;
    return shortcuts(data, key, state);
}
#else
static gboolean
on_key(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    (void) widget;
    return shortcuts(data, event->keyval, event->state);
}
#endif

static void
open_help(GtkButton *button, gpointer data)
{
    (void) button;
    help(data);
}

static void
start(GtkApplication *application, gpointer unused)
{
    (void) unused;
    GtkWindow *existing = gtk_application_get_active_window(application);
    if (existing) {
        gtk_window_present(existing);
        return;
    }
    Executive *ui = g_new0(Executive, 1);
    ui->rows = g_ptr_array_new_with_free_func(entry_free);
    ui->window = GTK_WINDOW(gtk_application_window_new(application));
    g_object_set_data_full(G_OBJECT(ui->window), "executive", ui, executive_free);
    gtk_window_set_title(ui->window, "GRiD Executive");
    gtk_window_set_default_size(ui->window, 660, 510);
    gtk_widget_set_name(GTK_WIDGET(ui->window), "executive");

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 14);
    gtk_widget_set_margin_end(box, 14);
    gtk_widget_set_margin_top(box, 14);
    gtk_widget_set_margin_bottom(box, 14);
    set_child(GTK_WIDGET(ui->window), box);
    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    if (g_file_test(ASSET_DIR "/GRiD-G.png", G_FILE_TEST_IS_REGULAR))
        append(header, gtk_image_new_from_file(ASSET_DIR "/GRiD-G.png"));
    GtkWidget *heading = gtk_label_new("Executive");
    gtk_label_set_xalign(GTK_LABEL(heading), 0);
    gtk_widget_set_hexpand(heading, TRUE);
    append(header, heading);
    GtkWidget *button = gtk_button_new_with_label("Help");
    g_signal_connect(button, "clicked", G_CALLBACK(open_help), ui);
    append(header, button);
    append(box, header);

    ui->search = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->search), "Type an application title");
    append(box, ui->search);
#if GTK_MAJOR_VERSION == 4
    ui->scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
#else
    ui->scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new(NULL, NULL));
#endif
    gtk_widget_set_vexpand(GTK_WIDGET(ui->scroll), TRUE);
    gtk_scrolled_window_set_policy(ui->scroll, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    ui->list = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_activate_on_single_click(ui->list, FALSE);
    set_child(GTK_WIDGET(ui->scroll), GTK_WIDGET(ui->list));
    append(box, GTK_WIDGET(ui->scroll));
    ui->fields = GTK_LABEL(gtk_label_new(NULL));
    gtk_label_set_xalign(ui->fields, 0);
    gtk_label_set_ellipsize(ui->fields, PANGO_ELLIPSIZE_END);
    append(box, GTK_WIDGET(ui->fields));
    ui->status = GTK_LABEL(gtk_label_new(READY));
    gtk_widget_set_name(GTK_WIDGET(ui->status), "executive-status");
    gtk_label_set_xalign(ui->status, 0);
    g_object_set(ui->status, "wrap", TRUE, NULL);
    if (grid_has_live_installer()) {
        GtkWidget *hint = gtk_label_new(GRID_INSTALLER_HINT);
        gtk_label_set_xalign(GTK_LABEL(hint), 0);
        g_object_set(hint, "wrap", TRUE, NULL);
        append(box, hint);
    }
    append(box, GTK_WIDGET(ui->status));

    g_signal_connect(ui->list, "row-activated", G_CALLBACK(activate_row), ui);
    g_signal_connect(ui->list, "row-selected", G_CALLBACK(selection_changed), ui);
    g_signal_connect(ui->search, "changed", G_CALLBACK(filter), ui);
    add_row(ui, NULL, "Compass 1101", "Run in MAME with local firmware and bubble media");
    GList *entries = grid_applications();
    for (GList *item = entries; item; item = item->next) {
        GAppInfo *app = item->data;
        add_row(ui, G_DESKTOP_APP_INFO(app), g_app_info_get_display_name(app),
                g_app_info_get_description(app));
    }
    g_list_free_full(entries, g_object_unref);

    g_autoptr(GtkCssProvider) css = gtk_css_provider_new();
    const char *style =
        "#executive, #executive list, #executive entry {background:#000; color:#f6a900;}"
        "#executive row:selected, #executive-status {background:#f6a900; color:#000;}"
        "#executive row {padding:4px 8px;} #executive-status {padding:5px;}"
        "window.dialog, messagedialog {background:#000; color:#f6a900;}"
        "window.dialog button, messagedialog button {background:#000; color:#f6a900;"
        "  border:1px solid #f6a900; border-radius:0; box-shadow:none;}"
        "window.dialog button:focus, messagedialog button:focus {background:#f6a900; color:#000;}";
#if GTK_MAJOR_VERSION == 4
    gtk_css_provider_load_from_string(css, style);
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(GTK_WIDGET(ui->window)),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    GtkEventController *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), ui);
    gtk_widget_add_controller(GTK_WIDGET(ui->window), keys);
#else
    gtk_css_provider_load_from_data(css, style, -1, NULL);
    gtk_style_context_add_provider_for_screen(gtk_window_get_screen(ui->window),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_signal_connect(ui->window, "key-press-event", G_CALLBACK(on_key), ui);
    gtk_widget_show_all(GTK_WIDGET(ui->window));
#endif
    filter(GTK_EDITABLE(ui->search), ui);
    gtk_widget_grab_focus(ui->search);
    gtk_window_fullscreen(ui->window);
    gtk_window_present(ui->window);
}

int
main(int argc, char **argv)
{
    g_autoptr(GtkApplication) application =
        gtk_application_new("org.gridos.Executive", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(application, "activate", G_CALLBACK(start), NULL);
    return g_application_run(G_APPLICATION(application), argc, argv);
}
