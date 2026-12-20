#include <fontconfig/fontconfig.h>
#include <gtk/gtk.h>
#include <sys/utsname.h>

#include "compass-core.h"
#include "executive-core.h"
#include "media-ui.h"
#include "window-mode.h"

#define COMPASS_WIDTH 320
#define COMPASS_HEIGHT 240
#define ROWS 12
#define READY "Select a file and confirm or\nPress CODE-? for help"
#define ASSET_PATH "/usr/share/gridos/compass-gtk"

typedef enum { BOOT, SUBJECT, FILES, KIND, MANAGER, USAGE, HELP, PAGE_COUNT } Page;
typedef enum { SHOW_USAGE, QUIT_MANAGER, CANCEL_MANAGER } Command;

typedef struct {
    const char *title;
    const char *description;
    const char *kind;
    const char *desktop;
    const char *media;
} Program;

static const Program programs[] = {
    {"@SystemErrors", "Linux diagnostics", "Text", "grid-system-errors.desktop", NULL},
    {"CCOS", "Xfce Settings", "System", "xfce-settings-manager.desktop", NULL},
    {"Common", "Mousepad", "Shared", "org.xfce.mousepad.desktop", NULL},
    {"Do", "Bash", "Run Com", "grid-development-executive.desktop", NULL},
    {"Duplicate Media", NULL, "Run", NULL, "duplicate"},
    {"Executive", "GRiD Executive", "Run", "grid-executive.desktop", NULL},
    {"GRiD 53", NULL, "Font", NULL, NULL},
    {"GRiD 64", NULL, "Font", NULL, NULL},
    {"GRiD 80", NULL, "Font", NULL, NULL},
    {"GRiDManager", NULL, "Run Sign-on", NULL, NULL},
    {"Hard", "Thunar", "Untyped", "thunar.desktop", NULL},
    {"Initialize Media", NULL, "Run", NULL, "initialize"},
    {"MediaRepair", "GNOME Disks", "Run", "org.gnome.DiskUtility.desktop", NULL},
    {"Screen.Init", "Desktop Settings", "ScreenImage", "xfce-backdrop-settings.desktop", NULL},
    {"ScreenWatch", "Screenshooter", "Run", "xfce4-screenshooter.desktop", NULL},
    {"User", "Session Settings", "Profile", "xfce-session-settings.desktop", NULL},
    {"UserSentry", "Task Manager", "Run", "xfce4-taskmanager.desktop", NULL},
    {"Version", "About Xfce", "Run", "xfce4-about.desktop", NULL},
    {"Printers", "Printer Settings", "Run", "system-config-printer.desktop", NULL},
    {"GRiDPrint", "LibreOffice Writer", "Run", "libreoffice-writer.desktop", NULL},
    {"GRiDWrite", "Mousepad", "Run", "org.xfce.mousepad.desktop", NULL},
    {"GRiDPlan", "LibreOffice Calc", "Run", "libreoffice-calc.desktop", NULL},
    {"GRiDPlot", "LibreOffice Draw", "Run", "libreoffice-draw.desktop", NULL}
};

static const char *const page_names[] = {
    "boot", "subjects", "files", "kind", "manager", "usage", "help"
};

typedef struct {
    GtkWindow *window;
    GtkStack *stack;
    GtkWidget *pages[PAGE_COUNT];
    GtkWidget *entry[2];
    GtkLabel *date[3], *clock[3];
    GtkWidget *footer[3];
    GtkWidget *subject_row;
    GtkWidget *file_row[ROWS];
    GtkLabel *row_title[ROWS], *row_kind[ROWS];
    GtkWidget *command_row[3];
    GtkLabel *kind_title, *kind_value, *file_kind;
    GtkWidget *usage;
    GtkLabel *usage_text;
    GtkScrolledWindow *help_scroll;
    GtkWidget *help_text;
    const char *assets;
    const char *titles[G_N_ELEMENTS(programs)];
    char *modern_titles[G_N_ELEMENTS(programs)];
    const Program *catalog[G_N_ELEMENTS(programs)];
    int selection[2];
    int first_row;
    Command command;
    Page page, help_return;
    gboolean updating, menu, historical, amber, live_installer;
    int font_columns;
    guint boot_timer, clock_timer;
} Compass;

// Form coordinates are expressed in the existing 2× layout units.
static gint display_scale = 2;

static int
canvas_px(int coordinate)
{
    return (coordinate * display_scale + 1) / 2;
}

static void show_page(Compass *ui, Page page);
static void confirm(Compass *ui);
static void choose(Compass *ui, Page page, int selected, gboolean update_text);

static void
append(GtkWidget *box, GtkWidget *widget)
{
#if GTK_MAJOR_VERSION == 4
    gtk_box_append(GTK_BOX(box), widget);
#else
    gtk_box_pack_start(GTK_BOX(box), widget, gtk_widget_get_vexpand(widget), TRUE, 0);
#endif
}

static void
button_child(GtkWidget *button, GtkWidget *child)
{
#if GTK_MAJOR_VERSION == 4
    gtk_button_set_child(GTK_BUTTON(button), child);
#else
    gtk_container_add(GTK_CONTAINER(button), child);
#endif
}

static GtkWidget *
place(GtkWidget *fixed, GtkWidget *widget, int x, int y, int width, int height, const char *name)
{
    if (name)
        gtk_widget_set_name(widget, name);
    gtk_widget_set_size_request(widget, canvas_px(width), canvas_px(height));
    gtk_fixed_put(GTK_FIXED(fixed), widget, canvas_px(x), canvas_px(y));
    return widget;
}

static GtkLabel *
cell(GtkWidget *fixed, const char *value, int x, int y, int width, float align)
{
    GtkWidget *label = gtk_label_new(value);
    gtk_label_set_xalign(GTK_LABEL(label), align);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    return GTK_LABEL(place(fixed, label, x, y, width, 20, NULL));
}

static GtkWidget *
new_page(Compass *ui, Page page, GtkWidget *widget)
{
    ui->pages[page] = widget;
    gtk_widget_set_size_request(widget, COMPASS_WIDTH * display_scale, COMPASS_HEIGHT * display_scale);
    gtk_stack_add_named(ui->stack, widget, page_names[page]);
    return widget;
}

static void
set_text(GtkWidget *entry, const char *text)
{
#if GTK_MAJOR_VERSION == 4
    gtk_editable_set_text(GTK_EDITABLE(entry), text);
#else
    gtk_entry_set_text(GTK_ENTRY(entry), text);
#endif
    gtk_editable_set_position(GTK_EDITABLE(entry), -1);
}

static void
update_titles(Compass *ui)
{
    for (guint i = 0; i < G_N_ELEMENTS(ui->catalog); i++) {
        const Program *program = ui->catalog[i];
        ui->titles[i] = ui->historical ? program->title : ui->modern_titles[program - programs];
    }
}

static const char *
form_prompt(const Compass *ui, Page page)
{
    if (page == KIND)
        return ui->live_installer
            ? "Confirm Kind to continue\n" GRID_INSTALLER_HINT
            : "Confirm Kind to continue\nPress CODE-? for help";
    return ui->live_installer
        ? "Select a file and confirm · F1 for Help\n" GRID_INSTALLER_HINT
        : READY;
}

static void
choose(Compass *ui, Page page, int selected, gboolean update_text)
{
    const char *title = selected < 0 ? "" : page == SUBJECT ? "Programs" : ui->titles[selected];
    int form = page - SUBJECT;
    ui->selection[form] = selected;
    gtk_button_set_label(GTK_BUTTON(ui->footer[form]), form_prompt(ui, page));
    if (update_text) {
        ui->updating = TRUE;
        set_text(ui->entry[form], title);
        ui->updating = FALSE;
    }

    if (page == SUBJECT) {
        gtk_widget_set_name(ui->subject_row, selected == 0 ? "chosen" : "file");
        return;
    }

    if (selected < 0 && update_text)
        ui->first_row = 0;
    else if (selected >= 0)
        ui->first_row = CLAMP(ui->first_row, MAX(0, selected - ROWS + 1), selected);

    for (int i = 0; i < ROWS; i++) {
        int index = ui->first_row + i;
        GtkWidget *row = ui->file_row[i];
        gboolean visible = index < (int) G_N_ELEMENTS(programs);
        gtk_widget_set_visible(row, visible);
        if (visible) {
            gtk_label_set_text(ui->row_title[i], ui->titles[index]);
            gtk_label_set_text(ui->row_kind[i], ui->catalog[index]->kind);
            gtk_widget_set_name(row, index == selected ? "chosen" : "file");
        }
    }
    gtk_label_set_text(ui->file_kind, selected < 0 ? "" : ui->catalog[selected]->kind);
}

static void
entry_changed(GtkEditable *editable, gpointer data)
{
    Compass *ui = data;
    if (ui->updating || (ui->page != SUBJECT && ui->page != FILES))
        return;
#if GTK_MAJOR_VERSION == 4
    const char *text = gtk_editable_get_text(editable);
#else
    const char *text = gtk_entry_get_text(GTK_ENTRY(editable));
#endif
    static const char *const subjects[] = {"Programs"};
    int index = ui->page == SUBJECT ? compass_prefix(text, subjects, G_N_ELEMENTS(subjects))
        : compass_prefix(text, ui->titles, G_N_ELEMENTS(programs));
    choose(ui, ui->page, index, FALSE);
}

static void
accept(GtkButton *button, gpointer data)
{
    (void) button;
    confirm(data);
}

static void
row_clicked(GtkButton *button, gpointer data)
{
    Compass *ui = data;
    int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "row"));
    choose(ui, ui->page, ui->page == SUBJECT ? 0 : ui->first_row + row, TRUE);
    confirm(ui);
}

static GtkWidget *
form_row(GtkWidget *form, const char *title, int x, int y, int width, int index, Compass *ui)
{
    GtkWidget *row = place(form, title ? gtk_button_new_with_label(title) : gtk_button_new(),
                           x, y, width, 20, "file");
#if GTK_MAJOR_VERSION == 4
    gtk_widget_add_css_class(row, "catalog-row");
#else
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "catalog-row");
#endif
#if GTK_MAJOR_VERSION == 4
    gtk_widget_set_focusable(row, FALSE);
#else
    gtk_widget_set_can_focus(row, FALSE);
#endif
    g_object_set_data(G_OBJECT(row), "row", GINT_TO_POINTER(index));
    g_signal_connect(row, "clicked", G_CALLBACK(row_clicked), ui);
    return row;
}

static gboolean
move_form(Compass *ui, int step, gboolean wrap)
{
    int length = ui->page == SUBJECT ? 1 : G_N_ELEMENTS(programs);
    choose(ui, ui->page, compass_move(ui->selection[ui->page - SUBJECT], length, step, wrap), TRUE);
    return TRUE;
}

#if GTK_MAJOR_VERSION == 4
static gboolean
scroll_rows(GtkEventControllerScroll *controller, double dx, double dy, gpointer data)
{
    (void) controller;
    (void) dx;
    return dy != 0 && move_form(data, dy > 0 ? 1 : -1, FALSE);
}
#else
static gboolean
scroll_rows(GtkWidget *widget, GdkEventScroll *event, gpointer data)
{
    (void) widget;
    double dx = 0, dy = 0;
    if (event->direction == GDK_SCROLL_UP)
        dy = -1;
    else if (event->direction == GDK_SCROLL_DOWN)
        dy = 1;
    else
        gdk_event_get_scroll_deltas((GdkEvent *) event, &dx, &dy);
    return dy != 0 && move_form(data, dy > 0 ? 1 : -1, FALSE);
}
#endif

static void
make_form(Compass *ui, Page page)
{
    int form = page - SUBJECT;
    GtkWidget *fixed = new_page(ui, page, gtk_fixed_new());
    ui->date[form] = cell(fixed, "", 24, 6, 200, 0);
    ui->clock[form] = cell(fixed, "", 480, 6, 146, 1);
    place(fixed, gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), 0, 40, 640, 400, "frame");
    place(fixed, gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), 0, 316, 640, 2, "rule");

    const char *const labels[] = {"Device", "Subject", "Title", "Kind", "Password"};
    for (guint i = 0; i < G_N_ELEMENTS(labels); i++)
        cell(fixed, labels[i], 28, 328 + i * 20, 140, 0);
    cell(fixed, "Bubble Memory", 188, 328, 410, 0);
    if (page != SUBJECT)
        cell(fixed, "Programs", 188, 348, 410, 0);
    if (page == SUBJECT || page == FILES) {
        ui->entry[form] = place(fixed, gtk_entry_new(), 180, page == SUBJECT ? 346 : 366,
                                438, 24, "field-input");
        g_object_set(ui->entry[form], "width-chars", 1, NULL);
        g_signal_connect(ui->entry[form], "changed", G_CALLBACK(entry_changed), ui);
    }

    if (page == SUBJECT) {
        ui->subject_row = form_row(fixed, "Programs", 100, 72, 434, 0, ui);
    } else if (page == FILES) {
        ui->file_kind = cell(fixed, "", 188, 388, 410, 0);
        for (int i = 0; i < ROWS; i++) {
            ui->file_row[i] = form_row(fixed, NULL, 22, 72 + i * 20, 590, i, ui);
            GtkWidget *content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, canvas_px(8));
            ui->row_title[i] = GTK_LABEL(gtk_label_new(ui->titles[i]));
            gtk_label_set_xalign(ui->row_title[i], 0);
            gtk_label_set_ellipsize(ui->row_title[i], PANGO_ELLIPSIZE_END);
            gtk_widget_set_hexpand(GTK_WIDGET(ui->row_title[i]), TRUE);
#if GTK_MAJOR_VERSION == 3
            gtk_box_pack_start(GTK_BOX(content), GTK_WIDGET(ui->row_title[i]), TRUE, TRUE, 0);
#else
            append(content, GTK_WIDGET(ui->row_title[i]));
#endif
            ui->row_kind[i] = GTK_LABEL(gtk_label_new(programs[i].kind));
            append(content, GTK_WIDGET(ui->row_kind[i]));
            button_child(ui->file_row[i], content);
        }
#if GTK_MAJOR_VERSION == 4
        GtkEventController *scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
        g_signal_connect(scroll, "scroll", G_CALLBACK(scroll_rows), ui);
        gtk_widget_add_controller(fixed, scroll);
#else
        gtk_widget_add_events(fixed, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
        g_signal_connect(fixed, "scroll-event", G_CALLBACK(scroll_rows), ui);
#endif
    } else {
        ui->kind_title = cell(fixed, "", 188, 368, 410, 0);
        ui->kind_value = cell(fixed, "", 188, 388, 410, 0);
    }

    ui->footer[form] = place(fixed, gtk_button_new_with_label(form_prompt(ui, page)), 0, 438, 640, 42, "accept");
    g_signal_connect(ui->footer[form], "clicked", G_CALLBACK(accept), ui);
}

static void
select_command(Compass *ui, Command command)
{
    ui->command = command;
    for (guint i = 0; i < G_N_ELEMENTS(ui->command_row); i++)
        gtk_widget_set_name(ui->command_row[i], i == (guint) command ? "manager-selected" : "file");
    gtk_widget_grab_focus(ui->command_row[command]);
}

static void
command_clicked(GtkButton *button, gpointer data)
{
    Compass *ui = data;
    select_command(ui, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "command")));
    confirm(ui);
}

static void
make_manager(Compass *ui)
{
    GtkWidget *fixed = new_page(ui, MANAGER, gtk_fixed_new());
    place(fixed, gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), 0, 52, 640, 368, "frame");
    static const char *const names[] = {"Usage", "Quit", "Cancel"};
    static const char *const shortcuts[] = {"Ctrl+U", "Ctrl+Q", "Esc"};
    static const char *const descriptions[] = {"Show system memory usage", "Quit", "Cancel"};
    for (guint i = 0; i < G_N_ELEMENTS(names); i++) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, canvas_px(6));
        const char *const labels[] = {names[i], shortcuts[i], descriptions[i]};
        for (guint j = 0; j < G_N_ELEMENTS(labels); j++) {
            GtkWidget *label = gtk_label_new(labels[j]);
            gtk_label_set_xalign(GTK_LABEL(label), 0);
            gtk_widget_set_size_request(label, canvas_px(j < 2 ? 118 : 300), -1);
            append(row, label);
        }
        GtkWidget *button = place(fixed, gtk_button_new(), 16, 62 + 22 * i, 606, 22, "file");
        button_child(button, row);
        g_object_set_data(G_OBJECT(button), "command", GINT_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(command_clicked), ui);
        ui->command_row[i] = button;
    }
    GtkWidget *footer = place(fixed, gtk_button_new_with_label("Commands: Select item and confirm"),
                              0, 418, 640, 62, "accept");
    g_signal_connect(footer, "clicked", G_CALLBACK(accept), ui);

    fixed = new_page(ui, USAGE, gtk_fixed_new());
    ui->usage = place(fixed, gtk_button_new(), 0, 440, 640, 40, "usage-strip");
    ui->usage_text = GTK_LABEL(gtk_label_new(NULL));
    gtk_label_set_justify(ui->usage_text, GTK_JUSTIFY_CENTER);
    gtk_label_set_ellipsize(ui->usage_text, PANGO_ELLIPSIZE_END);
    button_child(ui->usage, GTK_WIDGET(ui->usage_text));
    g_signal_connect(ui->usage, "clicked", G_CALLBACK(accept), ui);
}

static void
refresh_usage(Compass *ui)
{
    g_autofree char *source = NULL;
    CompassUsage usage;
    if (!g_file_get_contents("/proc/meminfo", &source, NULL, NULL)
        || !compass_usage_parse(source, &usage)) {
        gtk_label_set_text(ui->usage_text, "Memory usage unavailable\nEsc returns to Commands");
        return;
    }
    g_autofree char *text = g_strdup_printf(
        "System: %" G_GUINT64_FORMAT "  Application: %" G_GUINT64_FORMAT
        "  Data: %" G_GUINT64_FORMAT "  Free: %" G_GUINT64_FORMAT "\nUsage (MiB)",
        usage.system / 1024, usage.application / 1024, usage.data / 1024, usage.free / 1024);
    gtk_label_set_text(ui->usage_text, text);
}

static void
show_page(Compass *ui, Page page)
{
    ui->page = page;
    gtk_stack_set_visible_child_name(ui->stack, page_names[page]);
    if (page == SUBJECT || page == FILES)
        gtk_widget_grab_focus(ui->entry[page - SUBJECT]);
    else if (page == KIND)
        gtk_widget_grab_focus(ui->footer[page - SUBJECT]);
    else if (page == MANAGER)
        select_command(ui, ui->command);
    else if (page == USAGE)
        gtk_widget_grab_focus(ui->usage);
    else if (page == HELP) {
        gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(ui->help_scroll), 0);
        gtk_widget_grab_focus(ui->help_text);
    }
}

static void
reset(Compass *ui)
{
    choose(ui, SUBJECT, -1, TRUE);
    choose(ui, FILES, -1, TRUE);
    show_page(ui, SUBJECT);
}

static void
apply_catalog_font(Compass *ui, int columns)
{
    GtkWidget *canvas = GTK_WIDGET(ui->stack);
    const char *const classes[] = {"grid-font-53", "grid-font-64", "grid-font-80"};
    int index = columns == 53 ? 0 : columns == 64 ? 1 : 2;
    for (guint i = 0; i < G_N_ELEMENTS(classes); i++) {
#if GTK_MAJOR_VERSION == 4
        gtk_widget_remove_css_class(canvas, classes[i]);
#else
        gtk_style_context_remove_class(gtk_widget_get_style_context(canvas), classes[i]);
#endif
    }
#if GTK_MAJOR_VERSION == 4
    gtk_widget_add_css_class(canvas, classes[index]);
#else
    gtk_style_context_add_class(gtk_widget_get_style_context(canvas), classes[index]);
#endif
    ui->font_columns = columns;
}

static gboolean
use_catalog_font(Compass *ui, const Program *program)
{
    if (!g_str_equal(program->kind, "Font"))
        return FALSE;
    int columns = g_ascii_strtoll(program->title + strlen("GRiD "), NULL, 10);
    apply_catalog_font(ui, columns);
    show_page(ui, FILES);
    g_autofree char *notice = g_strdup_printf("GRiD %d display font selected\nPress CODE-? for help", columns);
    gtk_button_set_label(GTK_BUTTON(ui->footer[FILES - SUBJECT]), notice);
    return TRUE;
}

static void
confirm(Compass *ui)
{
    switch (ui->page) {
    case SUBJECT:
    case FILES: {
        int selected = ui->selection[ui->page - SUBJECT];
        if (selected < 0) {
            gtk_button_set_label(GTK_BUTTON(ui->footer[ui->page - SUBJECT]),
                                 "Select a file and confirm or\nSystem error: 34");
        } else if (ui->page == SUBJECT) {
            choose(ui, FILES, -1, TRUE);
            show_page(ui, FILES);
        } else {
            gtk_label_set_text(ui->kind_title, ui->titles[selected]);
            gtk_label_set_text(ui->kind_value, ui->catalog[selected]->kind);
            gtk_button_set_label(GTK_BUTTON(ui->footer[KIND - SUBJECT]),
                                 form_prompt(ui, KIND));
            show_page(ui, KIND);
        }
        break;
    }
    case KIND: {
        const Program *program = ui->catalog[ui->selection[FILES - SUBJECT]];
        if (use_catalog_font(ui, program))
            break;
        g_autoptr(GError) error = NULL;
        gboolean launched;
        if (program->media) {
            show_page(ui, FILES);
            grid_media_open(ui->window, g_str_equal(program->media, "initialize"));
            break;
        } else if (program->desktop) {
            g_autoptr(GdkAppLaunchContext) context =
                gdk_display_get_app_launch_context(gtk_widget_get_display(GTK_WIDGET(ui->window)));
            launched = grid_launch(program->desktop, G_APP_LAUNCH_CONTEXT(context), &error);
        } else {
            ui->command = SHOW_USAGE;
            show_page(ui, MANAGER);
            break;
        }
        if (launched)
            reset(ui);
        else
            gtk_button_set_label(GTK_BUTTON(ui->footer[KIND - SUBJECT]),
                                 error ? error->message : "The desktop could not launch the application.");
        break;
    }
    case MANAGER:
        if (ui->command == SHOW_USAGE) {
            refresh_usage(ui);
            show_page(ui, USAGE);
        } else {
            show_page(ui, FILES);
        }
        break;
    case USAGE:
        show_page(ui, MANAGER);
        break;
    case HELP:
        show_page(ui, ui->help_return);
        break;
    default:
        break;
    }
}

static gboolean
finish_boot(gpointer data)
{
    Compass *ui = data;
    ui->boot_timer = 0;
    reset(ui);
    return G_SOURCE_REMOVE;
}

static const char *
program_key(const Program *program, GridSort sort)
{
    switch (sort) {
    case GRID_DEVICE: return "Bubble Memory";
    case GRID_SUBJECT: return "Programs";
    case GRID_KIND: return program->kind;
    case GRID_TITLE: return program->title;
    }
    return "";
}

static gint
compare_programs(gconstpointer left, gconstpointer right, gpointer data)
{
    GridSort sort = GPOINTER_TO_INT(data);
    const Program *a = *(const Program *const *) left;
    const Program *b = *(const Program *const *) right;
    return grid_compare_catalog(program_key(a, sort), program_key(b, sort), a->title, b->title);
}

static void
sort_programs(Compass *ui, GridSort sort)
{
    int index = ui->selection[FILES - SUBJECT];
    const Program *selected = index >= 0 ? ui->catalog[index] : NULL;
    g_sort_array(ui->catalog, G_N_ELEMENTS(ui->catalog), sizeof(ui->catalog[0]),
                      compare_programs, GINT_TO_POINTER(sort));
    for (guint i = 0; i < G_N_ELEMENTS(ui->catalog); i++) {
        if (ui->catalog[i] == selected)
            index = i;
    }
    update_titles(ui);
    choose(ui, FILES, index, selected != NULL);
    g_autofree char *notice = g_strdup_printf("Sorted by %s\nPress CODE-? for help", grid_sort_name(sort));
    gtk_button_set_label(GTK_BUTTON(ui->footer[FILES - SUBJECT]), notice);
}

static void
toggle_historical(Compass *ui)
{
    ui->historical = !ui->historical;
    update_titles(ui);
    int selection = ui->selection[FILES - SUBJECT];
    choose(ui, FILES, selection, TRUE);
    if (ui->page == KIND && selection >= 0)
        gtk_label_set_text(ui->kind_title, ui->titles[selection]);
    if (ui->page == FILES || ui->page == SUBJECT) {
        const char *mode = ui->historical ? "Historical Mode" : "Modern Mode";
        g_autofree char *notice = g_strdup_printf("%s\nPress CODE-? for help", mode);
        gtk_button_set_label(GTK_BUTTON(ui->footer[ui->page - SUBJECT]), notice);
    }
}

static gboolean
key(Compass *ui, guint code, GdkModifierType state)
{
    if (code == GDK_KEY_F11) {
        grid_toggle_fullscreen(ui->window);
        return TRUE;
    }
    if (code == GDK_KEY_F9 && (ui->page == SUBJECT || ui->page == FILES || ui->page == KIND)) {
        toggle_historical(ui);
        return TRUE;
    }
    if (ui->page == FILES && code >= GDK_KEY_F5 && code <= GDK_KEY_F8) {
        sort_programs(ui, code - GDK_KEY_F5);
        return TRUE;
    }
    if (ui->page == BOOT) {
        g_clear_handle_id(&ui->boot_timer, g_source_remove);
        reset(ui);
        return TRUE;
    }
    gboolean enter = code == GDK_KEY_Return || code == GDK_KEY_KP_Enter;
    gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;
    if (ui->page == USAGE) {
        if (enter || code == GDK_KEY_Escape || code == GDK_KEY_space) {
            confirm(ui);
            return TRUE;
        }
        return FALSE;
    }
    if (code == GDK_KEY_Escape) {
        if (ui->page == HELP)
            show_page(ui, ui->help_return);
        else if (ui->page == KIND || ui->page == MANAGER)
            show_page(ui, FILES);
        else
            reset(ui);
        return TRUE;
    }
    if (code == GDK_KEY_F2) {
        show_page(ui, BOOT);
        ui->boot_timer = g_timeout_add(2400, finish_boot, ui);
        return TRUE;
    }
    if (code == GDK_KEY_F1 || (ctrl && (code == GDK_KEY_question || code == GDK_KEY_slash))) {
        if (ui->page != HELP) {
            ui->help_return = ui->page;
            show_page(ui, HELP);
        }
        return TRUE;
    }
    if (ui->page == HELP) {
        GtkAdjustment *scroll = gtk_scrolled_window_get_vadjustment(ui->help_scroll);
        double value = gtk_adjustment_get_value(scroll);
        double span = gtk_adjustment_get_page_size(scroll);
        switch (code) {
        case GDK_KEY_Up: value -= 24; break;
        case GDK_KEY_Down: value += 24; break;
        case GDK_KEY_Page_Up: value -= span * .85; break;
        case GDK_KEY_Page_Down: value += span * .85; break;
        case GDK_KEY_Home: value = 0; break;
        case GDK_KEY_End: value = gtk_adjustment_get_upper(scroll) - span; break;
        default: return FALSE;
        }
        gtk_adjustment_set_value(scroll, CLAMP(value, 0, MAX(0, gtk_adjustment_get_upper(scroll) - span)));
        return TRUE;
    }
    if (enter || (code == GDK_KEY_space && (ui->page == MANAGER || ui->page == KIND))) {
        confirm(ui);
        return TRUE;
    }
    if (ui->page == MANAGER) {
        if (ctrl && (gdk_keyval_to_lower(code) == GDK_KEY_u || gdk_keyval_to_lower(code) == GDK_KEY_q)) {
            select_command(ui, gdk_keyval_to_lower(code) == GDK_KEY_u ? SHOW_USAGE : QUIT_MANAGER);
            confirm(ui);
        } else if (code == GDK_KEY_Up || code == GDK_KEY_Down) {
            int count = G_N_ELEMENTS(ui->command_row);
            select_command(ui, (ui->command + count + (code == GDK_KEY_Up ? -1 : 1)) % count);
        } else {
            return FALSE;
        }
        return TRUE;
    }
    if (ui->page == SUBJECT || ui->page == FILES) {
        switch (code) {
        case GDK_KEY_Up:
        case GDK_KEY_ISO_Left_Tab: return move_form(ui, -1, TRUE);
        case GDK_KEY_Down: return move_form(ui, 1, TRUE);
        case GDK_KEY_Tab: return move_form(ui, state & GDK_SHIFT_MASK ? -1 : 1, TRUE);
        case GDK_KEY_Page_Up: return move_form(ui, -ROWS, FALSE);
        case GDK_KEY_Page_Down: return move_form(ui, ROWS, FALSE);
        default: break;
        }
    }
    return FALSE;
}

#if GTK_MAJOR_VERSION == 4
static gboolean
on_key(GtkEventControllerKey *controller, guint code, guint hardware, GdkModifierType state, gpointer data)
{
    (void) controller;
    (void) hardware;
    return key(data, code, state);
}
#else
static gboolean
on_key(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    (void) widget;
    return key(data, event->keyval, event->state);
}
#endif

static gboolean
update_clock(gpointer data)
{
    Compass *ui = data;
    g_autoptr(GDateTime) now = g_date_time_new_now_local();
    g_autofree char *date = g_date_time_format(now, "%e-%b-%y");
    g_autofree char *clock = g_date_time_format(now, "%l:%M %P");
    for (guint i = 0; i < G_N_ELEMENTS(ui->date); i++) {
        gtk_label_set_text(ui->date[i], g_strstrip(date));
        gtk_label_set_text(ui->clock[i], g_strstrip(clock));
    }
    return G_SOURCE_CONTINUE;
}

static void
make_help(Compass *ui)
{
    GtkWidget *page = new_page(ui, HELP, gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
#if GTK_MAJOR_VERSION == 4
    ui->help_scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
#else
    ui->help_scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new(NULL, NULL));
#endif
    gtk_widget_set_vexpand(GTK_WIDGET(ui->help_scroll), TRUE);
    gtk_scrolled_window_set_policy(ui->help_scroll, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    ui->help_text = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(ui->help_text), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(ui->help_text), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(ui->help_text), GTK_WRAP_WORD);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(ui->help_text), canvas_px(16));
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(ui->help_text), canvas_px(16));
    struct utsname kernel = {0};
    uname(&kernel);
    g_autofree char *os = g_get_os_info(G_OS_INFO_KEY_PRETTY_NAME);
    g_autofree char *help = g_strdup_printf(
        "Compass File Form\n\nChoose Programs in the Subject field. Type a title or prefix, "
        "or use the arrow keys, Tab and Page keys to select an item. Enter confirms each form.\n\n"
        "F5–F8 sort Programs by Device, Title, Subject, and Kind. "
        "F9 toggles Historical Mode. F11 toggles fullscreen.\n\n"
        "Choose GRiD 53, 64, or 80 in Programs to change the Compass form font size.\n\n"
        "Kind shows the catalog entry’s classification. Linux apps handle their own authentication.\n\n"
        "GRiDManager Usage (Ctrl+U) shows Linux memory. Escape returns to Commands.\n\n"
        "Duplicate Media and Initialize Media open the existing removable-media tools. "
        "MediaRepair opens GNOME Disks.\n\n"
        "System and application versions\n%s\nLinux kernel %s\nGTK runtime %u.%u.%u",
        os ? os : "Linux", kernel.release, gtk_get_major_version(), gtk_get_minor_version(), gtk_get_micro_version());
    g_autoptr(GString) details = g_string_new(help);
    const char *packages[] = {"/usr/bin/dpkg-query", "-W",
        "-f=${db:Status-Status}\t${Package}\t${Version}\n",
        "bash", "xfce4-session", "xfce4-settings", "xfce4-taskmanager", "xfce4-screenshooter",
        "xfdesktop4", "thunar", "mousepad", "gnome-disk-utility", "system-config-printer",
        "libreoffice-writer", "libreoffice-calc", "libreoffice-draw", NULL};
    g_autoptr(GSubprocess) query = g_subprocess_newv(packages,
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL);
    g_autofree char *versions = NULL;
    if (query && g_subprocess_communicate_utf8(query, NULL, NULL, &versions, NULL, NULL)) {
        g_auto(GStrv) lines = g_strsplit(versions, "\n", -1);
        for (char **line = lines; *line; line++) {
            if (g_str_has_prefix(*line, "installed\t")) {
                char *package = *line + strlen("installed\t");
                char *version = strchr(package, '\t');
                if (version) {
                    *version = ' ';
                    g_string_append_printf(details, "\n%s", package);
                }
            }
        }
    }
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(ui->help_text)), details->str, -1);
#if GTK_MAJOR_VERSION == 4
    gtk_scrolled_window_set_child(ui->help_scroll, ui->help_text);
#else
    gtk_container_add(GTK_CONTAINER(ui->help_scroll), ui->help_text);
#endif
    append(page, GTK_WIDGET(ui->help_scroll));
    GtkWidget *footer = gtk_button_new_with_label("Esc · Return");
    gtk_widget_set_name(footer, "accept");
    g_signal_connect(footer, "clicked", G_CALLBACK(accept), ui);
    append(page, footer);
}

static void
start(GtkApplication *application, gpointer data)
{
    Compass *ui = data;
    ui->live_installer = grid_has_live_installer();
    ui->window = GTK_WINDOW(gtk_application_window_new(application));
    gtk_window_set_title(ui->window, GTK_MAJOR_VERSION == 4 ? "GRiD Compass • GTK 4" : "GRiD Compass • GTK 3");
    gtk_window_set_default_size(ui->window, COMPASS_WIDTH * display_scale, COMPASS_HEIGHT * display_scale);
    gtk_window_set_resizable(ui->window, FALSE);
    gtk_window_fullscreen(ui->window);
    gtk_widget_set_name(GTK_WIDGET(ui->window), "compass");
#if GTK_MAJOR_VERSION == 4
    if (display_scale == 1)
        gtk_widget_add_css_class(GTK_WIDGET(ui->window), "compass-1x");
#else
    if (display_scale == 1)
        gtk_style_context_add_class(gtk_widget_get_style_context(GTK_WIDGET(ui->window)), "compass-1x");
#endif
    ui->stack = GTK_STACK(gtk_stack_new());
    gtk_widget_set_halign(GTK_WIDGET(ui->stack), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(ui->stack), GTK_ALIGN_CENTER);
#if GTK_MAJOR_VERSION == 4
    gtk_window_set_child(ui->window, GTK_WIDGET(ui->stack));
#else
    gtk_container_add(GTK_CONTAINER(ui->window), GTK_WIDGET(ui->stack));
#endif

    g_autofree char *startup = g_build_filename(ui->assets, "startup.png", NULL);
    g_autoptr(GdkPixbuf) source = gdk_pixbuf_new_from_file(startup, NULL);
    if (source) {
        g_autoptr(GdkPixbuf) image = gdk_pixbuf_scale_simple(source, COMPASS_WIDTH * display_scale,
                                                           COMPASS_HEIGHT * display_scale, GDK_INTERP_NEAREST);
#if GTK_MAJOR_VERSION == 4
        g_autoptr(GdkTexture) texture = gdk_texture_new_for_pixbuf(image);
        new_page(ui, BOOT, gtk_picture_new_for_paintable(GDK_PAINTABLE(texture)));
#else
        new_page(ui, BOOT, gtk_image_new_from_pixbuf(image));
#endif
    } else {
        new_page(ui, BOOT, gtk_label_new("GRiD Compass"));
    }
    for (guint i = 0; i < G_N_ELEMENTS(programs); i++) {
        const Program *program = &programs[i];
        ui->catalog[i] = program;
        ui->modern_titles[i] = program->description
            ? g_strdup_printf("%s (%s)", program->title, program->description) : g_strdup(program->title);
    }
    update_titles(ui);
    apply_catalog_font(ui, ui->font_columns);

    make_form(ui, SUBJECT);
    make_form(ui, FILES);
    make_form(ui, KIND);
    make_manager(ui);
    make_help(ui);

    g_autofree char *stylesheet = g_build_filename(ui->assets, "compass-c.css", NULL);
    g_autoptr(GtkCssProvider) css = gtk_css_provider_new();
    gtk_css_provider_load_from_path(css, stylesheet
#if GTK_MAJOR_VERSION == 3
        , NULL
#endif
    );
    g_autoptr(GtkCssProvider) amber_css = NULL;
    if (ui->amber) {
        g_autofree char *palette = g_build_filename(ui->assets, "compass-amber.css", NULL);
        amber_css = gtk_css_provider_new();
#if GTK_MAJOR_VERSION == 4
        gtk_css_provider_load_from_path(amber_css, palette);
        gtk_style_context_add_provider_for_display(gtk_widget_get_display(GTK_WIDGET(ui->window)),
            GTK_STYLE_PROVIDER(amber_css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
#else
        gtk_css_provider_load_from_path(amber_css, palette, NULL);
        gtk_style_context_add_provider_for_screen(gtk_window_get_screen(ui->window),
            GTK_STYLE_PROVIDER(amber_css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
#endif
    }
#if GTK_MAJOR_VERSION == 4
    gtk_style_context_add_provider_for_display(gtk_widget_get_display(GTK_WIDGET(ui->window)),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    GtkEventController *controller = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
    g_signal_connect(controller, "key-pressed", G_CALLBACK(on_key), ui);
    gtk_widget_add_controller(GTK_WIDGET(ui->window), controller);
#else
    gtk_style_context_add_provider_for_screen(gtk_window_get_screen(ui->window),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_signal_connect(ui->window, "key-press-event", G_CALLBACK(on_key), ui);
    gtk_widget_show_all(GTK_WIDGET(ui->window));
#endif

    update_clock(ui);
    ui->clock_timer = g_timeout_add_seconds(1, update_clock, ui);
    if (ui->menu)
        reset(ui);
    else {
        show_page(ui, BOOT);
        ui->boot_timer = g_timeout_add(2400, finish_boot, ui);
    }
    gtk_window_present(ui->window);
}

static gint
validate_display_options(GApplication *application, GVariantDict *options, gpointer unused)
{
    (void) application;
    (void) options;
    (void) unused;
    if (display_scale == 1 || display_scale == 2)
        return -1;
    g_printerr("Compass display scale must be 1 (320×240) or 2 (640×480).\n");
    return 2;
}

int
main(int argc, char **argv)
{
    Compass ui = {.selection = {-1, -1}, .font_columns = 64};
    ui.assets = g_getenv("GRID_COMPASS_ASSETS");
    if (!ui.assets)
        ui.assets = ASSET_PATH;
    g_autofree char *font = g_build_filename(ui.assets, "..", "..", "fonts", "truetype",
                                            "gridos", "Compass1101Extended.ttf", NULL);
    FcConfigAppFontAddFile(NULL, (const FcChar8 *) font);
    GOptionEntry options[] = {
        {"menu", 0, 0, G_OPTION_ARG_NONE, &ui.menu, "Start at the Subject field", NULL},
        {"historical", 0, 0, G_OPTION_ARG_NONE, &ui.historical, "Show original file titles", NULL},
        {"scale", 0, 0, G_OPTION_ARG_INT, &display_scale, "Set the integer display scale (1 or 2)", "N"},
        {"amber", 0, 0, G_OPTION_ARG_NONE, &ui.amber, "Use a strict amber and black palette", NULL},
        {0}
    };
    g_autoptr(GtkApplication) application =
        gtk_application_new("org.gridos.Compass", G_APPLICATION_NON_UNIQUE);
    g_application_add_main_option_entries(G_APPLICATION(application), options);
    g_signal_connect(application, "handle-local-options", G_CALLBACK(validate_display_options), NULL);
    g_signal_connect(application, "activate", G_CALLBACK(start), &ui);
    int status = g_application_run(G_APPLICATION(application), argc, argv);
    g_clear_handle_id(&ui.clock_timer, g_source_remove);
    g_clear_handle_id(&ui.boot_timer, g_source_remove);
    for (guint i = 0; i < G_N_ELEMENTS(ui.modern_titles); i++)
        g_free(ui.modern_titles[i]);
    return status;
}
