#include "media-ui.h"
#include "media-core.h"

typedef struct {
    GtkWindow *window;
    GtkWidget *devices;
    GtkWidget *filesystem;
    GtkWidget *action, *refresh, *back;
    GtkLabel *status;
    GPtrArray *media;
    gboolean formatting, busy;
} MediaView;

typedef struct {
    const GridMedium *medium;
    char *filesystem;
    char *destination;
} Operation;

static void
operation_free(gpointer data)
{
    Operation *operation = data;
    g_free(operation->filesystem);
    g_free(operation->destination);
    g_free(operation);
}

static void
view_free(gpointer data)
{
    MediaView *view = data;
    g_clear_pointer(&view->media, g_ptr_array_unref);
    g_free(view);
}

static void
append(GtkWidget *box, GtkWidget *widget)
{
#if GTK_MAJOR_VERSION == 4
    gtk_box_append(GTK_BOX(box), widget);
#else
    gtk_box_pack_start(GTK_BOX(box), widget, gtk_widget_get_vexpand(widget), TRUE, 0);
#endif
}

// GtkComboBoxText is kept on GTK 3; GTK 4 uses string-backed dropdowns.
static int
selected(GtkWidget *widget)
{
#if GTK_MAJOR_VERSION == 4
    guint selection = gtk_drop_down_get_selected(GTK_DROP_DOWN(widget));
    return selection == GTK_INVALID_LIST_POSITION ? -1 : (int) selection;
#else
    return gtk_combo_box_get_active(GTK_COMBO_BOX(widget));
#endif
}

static void
controls(MediaView *view)
{
    gtk_widget_set_sensitive(GTK_WIDGET(view->devices), !view->busy);
    gtk_widget_set_sensitive(view->refresh, !view->busy);
    gtk_widget_set_sensitive(view->back, !view->busy);
    gtk_widget_set_sensitive(view->action, !view->busy && selected(view->devices) >= 0);
    if (view->filesystem)
        gtk_widget_set_sensitive(GTK_WIDGET(view->filesystem), !view->busy);
}

#if GTK_MAJOR_VERSION == 4
static void
selection_changed(GObject *object, GParamSpec *property, gpointer data)
{
    (void) object;
    (void) property;
    controls(data);
}
#else
static void
selection_changed(GtkComboBox *box, gpointer data)
{
    (void) box;
    controls(data);
}
#endif

static void
list_result(MediaView *view)
{
#if GTK_MAJOR_VERSION == 4
    GtkStringList *model = GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(view->devices)));
    gtk_string_list_splice(model, 0, g_list_model_get_n_items(G_LIST_MODEL(model)), NULL);
#else
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(view->devices));
#endif
    for (guint i = 0; view->media && i < view->media->len; i++) {
        GridMedium *medium = g_ptr_array_index(view->media, i);
        g_autofree char *name = g_filename_display_name(medium->device);
        g_autofree char *size = g_format_size(medium->size);
        g_autofree char *label = g_strdup_printf("%s  %s", name, size);
#if GTK_MAJOR_VERSION == 4
        gtk_string_list_append(model, label);
#else
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(view->devices), label);
#endif
    }
#if GTK_MAJOR_VERSION == 4
    gtk_drop_down_set_selected(GTK_DROP_DOWN(view->devices), GTK_INVALID_LIST_POSITION);
#else
    gtk_combo_box_set_active(GTK_COMBO_BOX(view->devices), -1);
#endif
}

static void
worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
    (void) cancellable;
    MediaView *view = g_object_get_data(G_OBJECT(source), "media-view");
    Operation *operation = data;
    g_autoptr(GError) error = NULL;
    if (!operation) {
        GPtrArray *list = grid_media_discover(view->formatting, &error);
        if (list)
            g_task_return_pointer(task, list, (GDestroyNotify) g_ptr_array_unref);
        else
            g_task_return_error(task, g_steal_pointer(&error));
    } else if (grid_media_perform(operation->medium, operation->filesystem,
                                  operation->destination, &error)) {
        g_task_return_boolean(task, TRUE);
    } else {
        g_task_return_error(task, g_steal_pointer(&error));
    }
}

static void
retrieve(MediaView *view, const char *notice);

static void
finished(GObject *source, GAsyncResult *result, gpointer unused)
{
    (void) unused;
    MediaView *view = g_object_get_data(source, "media-view");
    GTask *task = G_TASK(result);
    Operation *operation = g_task_get_task_data(task);
    g_autoptr(GError) error = NULL;
    if (operation) {
        gboolean success = g_task_propagate_boolean(task, &error);
        if (operation->filesystem) {
            // A timeout or authorization failure can leave device state uncertain.
            // In either case get a fresh list before allowing another format.
            retrieve(view, success ? "Formatting completed." : error->message);
            return;
        }
        gtk_label_set_text(view->status, success ? "Image saved." : error->message);
    } else {
        g_clear_pointer(&view->media, g_ptr_array_unref);
        view->media = g_task_propagate_pointer(task, &error);
        list_result(view);
        const char *notice = g_object_get_data(G_OBJECT(task), "notice");
        const char *detail = error ? error->message : view->media->len ? "Select a device and confirm."
            : view->formatting ? "No eligible USB data partitions." : "No removable medium to duplicate.";
        g_autofree char *status = notice ? g_strdup_printf("%s\n%s", notice, detail) : NULL;
        gtk_label_set_text(view->status, status ? status : detail);
    }
    view->busy = FALSE;
    controls(view);
    if (!operation)
        gtk_widget_grab_focus(view->media && view->media->len ? view->devices : view->back);
}

static void
start_task(MediaView *view, Operation *operation, const char *notice, const char *status)
{
    view->busy = TRUE;
    controls(view);
    gtk_label_set_text(view->status, status);
    g_autoptr(GTask) task = g_task_new(view->window, NULL, finished, NULL);
    if (operation)
        g_task_set_task_data(task, operation, operation_free);
    if (notice)
        g_object_set_data_full(G_OBJECT(task), "notice", g_strdup(notice), g_free);
    g_task_run_in_thread(task, worker);
}

static void
retrieve(MediaView *view, const char *notice)
{
    start_task(view, NULL, notice, "Retrieving list of devices…");
}

static void
refresh_clicked(GtkButton *button, gpointer data)
{
    (void) button;
    MediaView *view = data;
    if (!view->busy)
        retrieve(view, NULL);
}

static Operation *
new_operation(MediaView *view)
{
    Operation *operation = g_new0(Operation, 1);
    operation->medium = g_ptr_array_index(view->media, selected(view->devices));
    return operation;
}

static void
format_result(MediaView *view, gboolean accepted)
{
    if (accepted) {
        Operation *operation = new_operation(view);
        operation->filesystem = g_strdup(selected(view->filesystem) == 0 ? "vfat" : "ext4");
        start_task(view, operation, NULL, "Formatting partition…");
    } else {
        view->busy = FALSE;
        controls(view);
    }
}

static void
save_result(MediaView *view, GFile *file)
{
    g_autofree char *path = file ? g_file_get_path(file) : NULL;
    if (path) {
        Operation *operation = new_operation(view);
        operation->destination = g_steal_pointer(&path);
        start_task(view, operation, NULL, "Copying medium to image…");
    } else {
        if (file)
            gtk_label_set_text(view->status, "Choose a local folder for the image.");
        view->busy = FALSE;
        controls(view);
    }
}

#if GTK_MAJOR_VERSION == 4
static void
format_response(GObject *dialog, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkWindow) window = data;
    MediaView *view = g_object_get_data(G_OBJECT(window), "media-view");
    format_result(view, gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(dialog), result, NULL) == 1);
}

static void
save_response(GObject *dialog, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkWindow) window = data;
    MediaView *view = g_object_get_data(G_OBJECT(window), "media-view");
    g_autoptr(GError) error = NULL;
    g_autoptr(GFile) file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(dialog), result, &error);
    save_result(view, file);
    if (error && !g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED)
        && !g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED))
        gtk_label_set_text(view->status, error->message);
}
#else
static void
format_response(GtkDialog *dialog, int response, gpointer data)
{
    gtk_widget_destroy(GTK_WIDGET(dialog));
    format_result(data, response == GTK_RESPONSE_OK);
}

static void
save_response(GtkNativeDialog *dialog, int response, gpointer data)
{
    g_autoptr(GFile) file = response == GTK_RESPONSE_ACCEPT
        ? gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog)) : NULL;
    g_object_unref(dialog);
    save_result(data, file);
}
#endif

static void
action_clicked(GtkButton *button, gpointer data)
{
    (void) button;
    MediaView *view = data;
    int index = selected(view->devices);
    if (view->busy || index < 0 || !view->media || (guint) index >= view->media->len)
        return;
    if (view->formatting && selected(view->filesystem) < 0)
        return;
    const GridMedium *medium = g_ptr_array_index(view->media, index);
    view->busy = TRUE;
    controls(view);
    if (view->formatting) {
        g_autofree char *size = g_format_size(medium->size);
        g_autofree char *device = g_filename_display_name(medium->device);
        g_autofree char *detail = g_strdup_printf("Erase %s (%s) and format it as %s?",
            device, size, selected(view->filesystem) == 0 ? "FAT" : "ext4");
#if GTK_MAJOR_VERSION == 4
        g_autoptr(GtkAlertDialog) dialog = gtk_alert_dialog_new("Confirm partition format");
        const char *const buttons[] = {"Cancel", "Erase and format", NULL};
        gtk_alert_dialog_set_detail(dialog, detail);
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);
        gtk_alert_dialog_set_modal(dialog, TRUE);
        gtk_alert_dialog_choose(dialog, view->window, NULL, format_response, g_object_ref(view->window));
#else
        GtkWidget *dialog = gtk_message_dialog_new(view->window,
            GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING,
            GTK_BUTTONS_NONE, "Confirm partition format");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail);
        gtk_dialog_add_buttons(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL,
                              "Erase and format", GTK_RESPONSE_OK, NULL);
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
        g_signal_connect(dialog, "response", G_CALLBACK(format_response), view);
        gtk_window_present(GTK_WINDOW(dialog));
#endif
    } else {
        g_autofree char *base = g_filename_display_basename(medium->device);
        g_autofree char *name = g_strconcat(base, ".img", NULL);
#if GTK_MAJOR_VERSION == 4
        g_autoptr(GtkFileDialog) dialog = gtk_file_dialog_new();
        gtk_file_dialog_set_title(dialog, "Save media image");
        gtk_file_dialog_set_modal(dialog, TRUE);
        gtk_file_dialog_set_initial_name(dialog, name);
        gtk_file_dialog_save(dialog, view->window, NULL, save_response, g_object_ref(view->window));
#else
        GtkFileChooserNative *dialog = gtk_file_chooser_native_new("Save media image", view->window,
            GTK_FILE_CHOOSER_ACTION_SAVE, "Save image", "Cancel");
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), name);
        gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(dialog), TRUE);
        gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(dialog), TRUE);
        g_signal_connect(dialog, "response", G_CALLBACK(save_response), view);
        gtk_native_dialog_show(GTK_NATIVE_DIALOG(dialog));
#endif
    }
}

static void
back_clicked(GtkButton *button, gpointer data)
{
    (void) button;
    MediaView *view = data;
    if (!view->busy)
        gtk_window_close(view->window);
}

#if GTK_MAJOR_VERSION == 4
static gboolean
close_request(GtkWindow *window, gpointer data)
{
    (void) window;
    return ((MediaView *) data)->busy;
}

static gboolean
keydown(GtkEventControllerKey *controller, guint key, guint hardware, GdkModifierType state, gpointer data)
{
    (void) controller;
    (void) hardware;
    (void) state;
    if (key != GDK_KEY_Escape)
        return FALSE;
    back_clicked(NULL, data);
    return TRUE;
}
#else
static gboolean
close_request(GtkWidget *window, GdkEvent *event, gpointer data)
{
    (void) window;
    (void) event;
    return ((MediaView *) data)->busy;
}

static gboolean
keydown(GtkWidget *window, GdkEventKey *event, gpointer data)
{
    (void) window;
    if (event->keyval != GDK_KEY_Escape)
        return FALSE;
    back_clicked(NULL, data);
    return TRUE;
}
#endif

static GtkWidget *
selector(const char *const *items)
{
#if GTK_MAJOR_VERSION == 4
    return gtk_drop_down_new_from_strings(items);
#else
    GtkWidget *widget = gtk_combo_box_text_new();
    for (; *items; items++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(widget), *items);
    return widget;
#endif
}

void
grid_media_open(GtkWindow *parent, gboolean formatting)
{
    MediaView *view = g_new0(MediaView, 1);
    view->formatting = formatting;
    view->window = GTK_WINDOW(gtk_application_window_new(gtk_window_get_application(parent)));
    g_object_set_data_full(G_OBJECT(view->window), "media-view", view, view_free);
    gtk_widget_set_name(GTK_WIDGET(view->window), "compass-media");
    gtk_window_set_title(view->window, formatting ? "Initialize Media" : "Duplicate Media");
    gtk_window_set_default_size(view->window, 600, 320);
    gtk_window_set_transient_for(view->window, parent);
    gtk_window_set_modal(view->window, TRUE);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    GtkWidget *label = gtk_label_new(formatting ? "Partition" : "Source medium");
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    append(box, label);
    const char *const empty[] = {NULL};
    view->devices = selector(empty);
    gtk_label_set_mnemonic_widget(GTK_LABEL(label), GTK_WIDGET(view->devices));
    append(box, GTK_WIDGET(view->devices));

    if (formatting) {
        label = gtk_label_new("Filesystem");
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        append(box, label);
        const char *const filesystems[] = {"FAT", "ext4", NULL};
        view->filesystem = selector(filesystems);
        gtk_label_set_mnemonic_widget(GTK_LABEL(label), GTK_WIDGET(view->filesystem));
#if GTK_MAJOR_VERSION == 3
        gtk_combo_box_set_active(GTK_COMBO_BOX(view->filesystem), 0);
#endif
        append(box, GTK_WIDGET(view->filesystem));
    }

    view->action = gtk_button_new_with_label(formatting ? "Format partition…" : "Save image…");
    view->refresh = gtk_button_new_with_label("Retrieve devices");
    view->back = gtk_button_new_with_label("Return to the File Form");
    view->status = GTK_LABEL(gtk_label_new(NULL));
    g_object_set(view->status, "wrap", TRUE, NULL);
    gtk_widget_set_vexpand(GTK_WIDGET(view->status), TRUE);
    append(box, view->action);
    append(box, view->refresh);
    append(box, view->back);
    append(box, GTK_WIDGET(view->status));
    g_signal_connect(view->action, "clicked", G_CALLBACK(action_clicked), view);
    g_signal_connect(view->refresh, "clicked", G_CALLBACK(refresh_clicked), view);
    g_signal_connect(view->back, "clicked", G_CALLBACK(back_clicked), view);
#if GTK_MAJOR_VERSION == 4
    gtk_window_set_child(view->window, box);
    g_signal_connect(view->devices, "notify::selected", G_CALLBACK(selection_changed), view);
    g_signal_connect(view->window, "close-request", G_CALLBACK(close_request), view);
    GtkEventController *controller = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
    g_signal_connect(controller, "key-pressed", G_CALLBACK(keydown), view);
    gtk_widget_add_controller(GTK_WIDGET(view->window), controller);
#else
    gtk_container_add(GTK_CONTAINER(view->window), box);
    g_signal_connect(view->devices, "changed", G_CALLBACK(selection_changed), view);
    g_signal_connect(view->window, "delete-event", G_CALLBACK(close_request), view);
    g_signal_connect(view->window, "key-press-event", G_CALLBACK(keydown), view);
    gtk_widget_show_all(GTK_WIDGET(view->window));
#endif
    gtk_window_present(view->window);
    retrieve(view, NULL);
}
