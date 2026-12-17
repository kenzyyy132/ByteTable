/* ByteTable GUI — window shell: top bar with pill navigation, page stack, status bar,
 * keyboard shortcuts and drag and drop. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "app.h"
#include "bt_version.h"

/* ---------------- theme, icons, app icon (compiled-in resources) ---------------- */

static void on_css_error(GtkCssProvider *p, GtkCssSection *section, GError *error, gpointer data)
{
    (void)p;
    (void)data;
    g_warning("theme.css line %u: %s", gtk_css_section_get_start_line(section) + 1, error->message);
}

static void load_theme(void)
{
    /* dark variant for everything GTK draws itself (file dialogs, menus) */
    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", TRUE, NULL);

    GtkCssProvider *provider = gtk_css_provider_new();
    g_signal_connect(provider, "parsing-error", G_CALLBACK(on_css_error), NULL);
    gtk_css_provider_load_from_resource(provider, "/org/bytetable/theme.css");
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);

    /* makes "bt-import-symbolic" etc. available like normal theme icons */
    gtk_icon_theme_add_resource_path(gtk_icon_theme_get_default(), "/org/bytetable/icons");

    GdkPixbuf *icon = gdk_pixbuf_new_from_resource_at_scale("/org/bytetable/bytetable.svg", 128, 128, TRUE, NULL);
    if (icon != NULL) {
        gtk_window_set_default_icon(icon);
        g_object_unref(icon);
    }
}

/* ---------------- status bar ---------------- */

void app_status(App *app, MsgKind kind, const char *fmt, ...)
{
    static const char *classes[] = {"status-info", "status-ok", "status-error"};
    static const char *icons[] = {"bt-info-symbolic", "bt-check-symbolic", "bt-error-symbolic"};
    va_list args;
    va_start(args, fmt);
    char *raw = g_strdup_vprintf(fmt, args);
    va_end(args);
    /* engine messages may quote CSV bytes that are not UTF-8 (e.g. Latin-1);
     * GTK needs valid UTF-8, so invalid bytes are shown as U+FFFD */
    char *text = g_utf8_make_valid(raw, -1);
    g_free(raw);

    gtk_label_set_text(GTK_LABEL(app->status_label), text);
    gtk_widget_set_tooltip_text(app->status_label, text);
    gtk_image_set_from_icon_name(GTK_IMAGE(app->status_icon), icons[kind], GTK_ICON_SIZE_MENU);
    for (int i = 0; i < 3; i++)
        ui_set_class(app->status_bar, classes[i], i == (int)kind);
    g_free(text);
}

static void set_seg(GtkWidget *seg, const char *text, const char *state)
{
    gtk_label_set_text(GTK_LABEL(seg), text);
    ui_set_class(seg, "ok", g_strcmp0(state, "ok") == 0);
    ui_set_class(seg, "bad", g_strcmp0(state, "bad") == 0);
}

static void set_nav_state(App *app, int page, const char *state)
{
    GtkWidget *img = app->nav_state[page];
    ui_set_class(img, "ok", g_strcmp0(state, "ok") == 0);
    ui_set_class(img, "bad", g_strcmp0(state, "bad") == 0);
    if (state == NULL)
        gtk_image_clear(GTK_IMAGE(img));
    else
        gtk_image_set_from_icon_name(GTK_IMAGE(img), g_strcmp0(state, "ok") == 0 ? "bt-check-symbolic"
                                                                                 : "bt-error-symbolic",
                                     GTK_ICON_SIZE_MENU);
}

/* Everything here is derived from the real application state. */
void app_refresh_meta(App *app)
{
    char buf[160];

    if (app->csv_loaded) {
        char *base = g_filename_display_basename(app->csv_path);
        set_seg(app->st_file, base, NULL);
        gtk_header_bar_set_subtitle(GTK_HEADER_BAR(app->header), base);
        g_free(base);
        size_t records = app->csv.row_count - 1, cols = app->csv.rows[0].count;
        snprintf(buf, sizeof buf, "%zu record%s × %zu column%s", records, PLURAL(records), cols, PLURAL(cols));
        set_seg(app->st_shape, buf, NULL);
    } else {
        set_seg(app->st_file, "No CSV loaded", NULL);
        set_seg(app->st_shape, "—", NULL);
    }

    if (app->val_state == VAL_OK)
        set_seg(app->st_valid, "Valid", "ok");
    else if (app->val_state == VAL_FAIL) {
        snprintf(buf, sizeof buf, "%zu problem%s", app->errors.total, app->errors.total == 1 ? "" : "s");
        set_seg(app->st_valid, buf, "bad");
    } else
        set_seg(app->st_valid, "Not validated", NULL);

    if (app->bin_bytes == NULL)
        set_seg(app->st_format, "No binary open", NULL);
    else if (app->bin_ok) {
        /* the version field read from the file itself (bytes 4-5, little-endian) */
        snprintf(buf, sizeof buf, "BTBL v%u", (unsigned)(app->bin_bytes[4] | (app->bin_bytes[5] << 8)));
        set_seg(app->st_format, buf, "ok");
    } else
        set_seg(app->st_format, "Not BTBL", "bad");

    set_nav_state(app, PAGE_IMPORT, app->csv_loaded ? "ok" : NULL);
    set_nav_state(app, PAGE_SCHEMA, app->val_state == VAL_OK ? "ok" : app->val_state == VAL_FAIL ? "bad" : NULL);
    set_nav_state(app, PAGE_CONVERT, app->conv_done ? "ok" : NULL);
    set_nav_state(app, PAGE_READER, app->bin_bytes == NULL ? NULL : app->bin_ok ? "ok" : "bad");
    set_nav_state(app, PAGE_HEX, NULL);
    convert_refresh_steps(app);
}

/* ---------------- navigation ---------------- */

static const char *PAGE_NAMES[PAGE_COUNT] = {"import", "schema", "convert", "reader", "hex"};

void app_show_page(App *app, int page)
{
    gtk_stack_set_visible_child_name(GTK_STACK(app->stack), PAGE_NAMES[page]);
    for (int i = 0; i < PAGE_COUNT; i++)
        ui_set_class(app->nav[i], "active", i == page);
}

/* "file.btbl" opens in the reader, anything else is treated as a CSV. */
void app_open_path(App *app, const char *path)
{
    if (g_str_has_suffix(path, ".btbl")) {
        app_open_binary(app, path);
        app_show_page(app, PAGE_READER);
    } else {
        app_load_csv(app, path);
        app_show_page(app, PAGE_IMPORT);
    }
}

static void on_nav_clicked(GtkWidget *button, gpointer data)
{
    app_show_page(data, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "page")));
}

static GtkWidget *nav_item(App *app, int page, const char *icon, const char *text, const char *tip)
{
    GtkWidget *b = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_box_pack_start(GTK_BOX(box), ui_icon(icon, 15), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui_label(text, NULL, 0), FALSE, FALSE, 0);
    app->nav_state[page] = ui_icon("bt-check-symbolic", 11);
    ui_add_class(app->nav_state[page], "nav-state");
    gtk_widget_set_size_request(app->nav_state[page], 11, -1);
    gtk_box_pack_start(GTK_BOX(box), app->nav_state[page], FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b), box);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(b, tip);
    ui_add_class(b, "nav-item");
    g_object_set_data(G_OBJECT(b), "page", GINT_TO_POINTER(page));
    g_signal_connect(b, "clicked", G_CALLBACK(on_nav_clicked), app);
    app->nav[page] = b;
    return b;
}

static void on_top_open(GtkWidget *b, gpointer data)
{
    (void)b;
    app_open_csv_dialog(data);
}

/* Top bar (the window title bar): brand on the left, the five pages in one
 * floating pill in the middle, file actions on the right. */
static void build_topbar(App *app)
{
    GtkHeaderBar *hb = GTK_HEADER_BAR(app->header);
    ui_add_class(app->header, "topbar");

    GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui_add_class(brand, "brand");
    GdkPixbuf *logo = gdk_pixbuf_new_from_resource_at_scale("/org/bytetable/bytetable.svg", 30, 30, TRUE, NULL);
    GtkWidget *logo_img = logo != NULL ? gtk_image_new_from_pixbuf(logo) : gtk_image_new();
    if (logo != NULL)
        g_object_unref(logo);
    gtk_box_pack_start(GTK_BOX(brand), logo_img, FALSE, FALSE, 0);
    GtkWidget *word = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(word), "<b>Byte</b>Table");
    ui_add_class(word, "wordmark");
    gtk_box_pack_start(GTK_BOX(brand), word, FALSE, FALSE, 0);
    char tip[96];
    snprintf(tip, sizeof tip, "ByteTable %s, format BTBL v%d. CSC4041 Project 63", bt_version(), BTBL_VERSION);
    gtk_widget_set_tooltip_text(brand, tip);
    gtk_header_bar_pack_start(hb, brand);

    GtkWidget *pill = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    ui_add_class(pill, "nav-pill");
    gtk_widget_set_valign(pill, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(pill), nav_item(app, PAGE_IMPORT, "bt-import-symbolic", "Import", "Import CSV (Ctrl+1)"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pill), nav_item(app, PAGE_SCHEMA, "bt-schema-symbolic", "Schema", "Schema and validation (Ctrl+2)"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pill), nav_item(app, PAGE_CONVERT, "bt-convert-symbolic", "Convert", "Convert to BTBL (Ctrl+3)"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pill), nav_item(app, PAGE_READER, "bt-reader-symbolic", "Reader", "Binary reader (Ctrl+4)"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pill), nav_item(app, PAGE_HEX, "bt-hex-symbolic", "Hex", "Hex inspector (Ctrl+5)"), FALSE, FALSE, 0);
    gtk_header_bar_set_custom_title(hb, pill);

    GtkWidget *tools = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_valign(tools, GTK_ALIGN_CENTER);
    GtkWidget *open = gtk_button_new_from_icon_name("bt-open-symbolic", GTK_ICON_SIZE_BUTTON);
    ui_add_class(open, "round");
    gtk_widget_set_tooltip_text(open, "Open a CSV file (Ctrl+O)");
    g_signal_connect(open, "clicked", G_CALLBACK(on_top_open), app);
    GtkWidget *demo = demo_menu_button_new(app, "demo-button", TRUE);
    gtk_widget_set_valign(demo, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(open, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(tools), demo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tools), open, FALSE, FALSE, 0);
    gtk_header_bar_pack_end(hb, tools);
}

static GtkWidget *build_status_bar(App *app)
{
    app->status_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ui_add_class(app->status_bar, "statusbar");
    app->status_icon = gtk_image_new();
    gtk_box_pack_start(GTK_BOX(app->status_bar), app->status_icon, FALSE, FALSE, 0);
    app->status_label = ui_label("", "status-msg", 0);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(app->status_bar), app->status_label, TRUE, TRUE, 0);

    GtkWidget **segs[] = {&app->st_file, &app->st_shape, &app->st_valid, &app->st_format};
    const char *tips[] = {"Loaded CSV file", "Data records and columns in the CSV",
                          "Result of the last validation", "Binary file open in the reader"};
    for (size_t i = 0; i < G_N_ELEMENTS(segs); i++) {
        *segs[i] = ui_label("", "status-seg", 0);
        gtk_label_set_ellipsize(GTK_LABEL(*segs[i]), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_max_width_chars(GTK_LABEL(*segs[i]), 26);
        gtk_widget_set_tooltip_text(*segs[i], tips[i]);
        gtk_box_pack_start(GTK_BOX(app->status_bar), *segs[i], FALSE, FALSE, 0);
    }
    return app->status_bar;
}

/* ---------------- keyboard shortcuts ---------------- */

static gboolean on_accel_page(GtkAccelGroup *g, GObject *o, guint key, GdkModifierType mods, gpointer data)
{
    (void)g;
    (void)o;
    (void)mods;
    app_show_page(data, (int)(key - GDK_KEY_1));
    return TRUE;
}

static gboolean on_accel_open(GtkAccelGroup *g, GObject *o, guint key, GdkModifierType mods, gpointer data)
{
    (void)g;
    (void)o;
    (void)key;
    if (mods & GDK_SHIFT_MASK)
        app_open_binary_dialog(data);
    else
        app_open_csv_dialog(data);
    return TRUE;
}

/* F5 and Ctrl+Enter work from every page: show the page that holds the button,
 * then press it. (A widget accelerator would only fire while its button is
 * visible, i.e. only on that page.) */
static gboolean on_accel_validate(GtkAccelGroup *g, GObject *o, guint key, GdkModifierType mods, gpointer data)
{
    (void)g;
    (void)o;
    (void)key;
    (void)mods;
    App *app = data;
    app_show_page(app, PAGE_SCHEMA);
    gtk_button_clicked(GTK_BUTTON(app->btn_validate));
    return TRUE;
}

static gboolean on_accel_convert(GtkAccelGroup *g, GObject *o, guint key, GdkModifierType mods, gpointer data)
{
    (void)g;
    (void)o;
    (void)key;
    (void)mods;
    App *app = data;
    app_show_page(app, PAGE_CONVERT);
    gtk_button_clicked(GTK_BUTTON(app->btn_convert));
    return TRUE;
}

static void add_shortcuts(App *app)
{
    gtk_accel_group_connect(app->accel, GDK_KEY_F5, 0, 0,
                            g_cclosure_new(G_CALLBACK(on_accel_validate), app, NULL));
    gtk_accel_group_connect(app->accel, GDK_KEY_Return, GDK_CONTROL_MASK, 0,
                            g_cclosure_new(G_CALLBACK(on_accel_convert), app, NULL));
    for (guint i = 0; i < PAGE_COUNT; i++)
        gtk_accel_group_connect(app->accel, GDK_KEY_1 + i, GDK_CONTROL_MASK, 0,
                                g_cclosure_new(G_CALLBACK(on_accel_page), app, NULL));
    gtk_accel_group_connect(app->accel, GDK_KEY_o, GDK_CONTROL_MASK, 0,
                            g_cclosure_new(G_CALLBACK(on_accel_open), app, NULL));
    gtk_accel_group_connect(app->accel, GDK_KEY_o, GDK_CONTROL_MASK | GDK_SHIFT_MASK, 0,
                            g_cclosure_new(G_CALLBACK(on_accel_open), app, NULL));
}

/* ---------------- drag and drop a file onto the window ---------------- */

static void on_drop(GtkWidget *w, GdkDragContext *ctx, gint x, gint y, GtkSelectionData *sel,
                    guint info, guint time, gpointer data)
{
    (void)w;
    (void)ctx;
    (void)x;
    (void)y;
    (void)info;
    (void)time;
    char **uris = gtk_selection_data_get_uris(sel);
    if (uris != NULL && uris[0] != NULL) {
        char *path = g_filename_from_uri(uris[0], NULL, NULL); /* only local files */
        if (path != NULL) {
            app_open_path(data, path);
            g_free(path);
        } else {
            app_status(data, MSG_ERROR, "Only local files can be dropped here.");
        }
    }
    g_strfreev(uris);
    /* GTK_DEST_DEFAULT_ALL finishes the drag for us */
}

/* ---------------- main ---------------- */

static void on_destroy(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;
    gtk_main_quit();
}

int main(int argc, char *argv[])
{
    gtk_init(&argc, &argv);
    load_theme();

    App *app = g_new0(App, 1); /* zeroed: every pointer NULL, every flag FALSE */
    app->hex_sel = SIZE_MAX;

    app->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(app->window), 1280, 800);
    ui_add_class(app->window, "bytetable");
    g_signal_connect(app->window, "destroy", G_CALLBACK(on_destroy), NULL);
    app->accel = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(app->window), app->accel);
    add_shortcuts(app);

    app->header = gtk_header_bar_new();
    gtk_header_bar_set_title(GTK_HEADER_BAR(app->header), "ByteTable");
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(app->header), TRUE);
    gtk_window_set_titlebar(GTK_WINDOW(app->window), app->header);
    build_topbar(app);

    gtk_drag_dest_set(app->window, GTK_DEST_DEFAULT_ALL, NULL, 0, GDK_ACTION_COPY);
    gtk_drag_dest_add_uri_targets(app->window);
    g_signal_connect(app->window, "drag-data-received", G_CALLBACK(on_drop), app);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(content, "workspace");
    gtk_container_add(GTK_CONTAINER(app->window), content);
    app->stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(app->stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_stack_set_transition_duration(GTK_STACK(app->stack), 175);
    gtk_box_pack_start(GTK_BOX(content), app->stack, TRUE, TRUE, 0);
    /* the status bar must exist before pages may report status */
    gtk_box_pack_end(GTK_BOX(content), build_status_bar(app), FALSE, FALSE, 0);

    gtk_stack_add_named(GTK_STACK(app->stack), page_import_new(app), PAGE_NAMES[PAGE_IMPORT]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_schema_new(app), PAGE_NAMES[PAGE_SCHEMA]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_convert_new(app), PAGE_NAMES[PAGE_CONVERT]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_reader_new(app), PAGE_NAMES[PAGE_READER]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_hex_new(app), PAGE_NAMES[PAGE_HEX]);
    /* An entry, a spin button and a text view are drop targets of their own (for text), and
     * GTK gives a drop to the innermost target under the pointer: without this, a file
     * dropped on one of them would never reach on_drop. */
    gtk_drag_dest_unset(app->conv_entry);
    gtk_drag_dest_unset(app->hex_spin);
    gtk_drag_dest_unset(app->hex_view);

    gtk_widget_show_all(app->window);
    gtk_window_set_focus(GTK_WINDOW(app->window), NULL); /* no focus ring until the user presses Tab */
    app_show_page(app, PAGE_IMPORT);
    app_refresh_meta(app);
    app_status(app, MSG_INFO, "Ready. Open a CSV file (Ctrl+O) or drop one onto the window.");

    /* "bytetable-gui file.csv" or "bytetable-gui file.btbl" opens it directly;
     * with BYTETABLE_TOUR set, the automated walkthrough opens it instead. */
    const char *tour_dir = g_getenv("BYTETABLE_TOUR");
    if (tour_dir != NULL && argc > 1)
        tour_start(app, tour_dir, argv[1]);
    else if (argc > 1)
        app_open_path(app, argv[1]);

    gtk_main();

    csv_state_free(app);
    bin_state_free(app);
    bt_error_list_clear(&app->errors);
    g_free(app);
    return 0;
}
