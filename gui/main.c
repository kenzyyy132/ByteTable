/* ByteTable GUI — window shell (sidebar, pages, status bar), theme and
 * small widget helpers shared by the pages. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "app.h"
#include "bt_version.h"

/* ---------------- theme: navy / slate / white / muted teal ---------------- */

/* Split into several strings: ISO C only guarantees string literals up to
 * 4095 characters. load_css() joins them. */
static const char *APP_CSS[] = {
    "* { font-family: 'Inter', 'Ubuntu', 'Cantarell', 'DejaVu Sans', sans-serif; }\n"
    "window.bytetable { background-color: #F3F5F8; color: #1E293B; }\n"
    ".content { background-color: #F3F5F8; }\n"
    /* sidebar */
    ".sidebar { background-color: #0F1B2D; padding: 22px 14px 16px 14px; }\n"
    ".brand-logo { background-color: #2A9D8F; color: #FFFFFF; border-radius: 10px;"
    "  font-weight: 800; font-size: 15px; min-width: 40px; min-height: 40px; }\n"
    ".brand-title { color: #FFFFFF; font-size: 19px; font-weight: 800; }\n"
    ".brand-sub { color: #7FA3B8; font-size: 11px; }\n"
    ".nav-section { color: #5B6B82; font-size: 10px; font-weight: 800; letter-spacing: 1px;"
    "  margin: 22px 10px 6px 10px; }\n"
    "button.nav-item { background-image: none; background-color: transparent; border: none;"
    "  box-shadow: none; text-shadow: none; color: #B6C2D3; padding: 9px 12px; border-radius: 8px;"
    "  margin: 1px 0; }\n"
    "button.nav-item label { color: #B6C2D3; font-weight: 600; }\n"
    "button.nav-item image { color: #7F8EA3; }\n"
    "button.nav-item:hover { background-color: #172840; }\n"
    "button.nav-item:hover label { color: #FFFFFF; }\n"
    "button.nav-item.active { background-color: #1C3450; box-shadow: inset 3px 0 0 #2A9D8F; }\n"
    "button.nav-item.active label { color: #FFFFFF; }\n"
    "button.nav-item.active image { color: #5ED3C3; }\n"
    ".sidebar-foot { color: #5B6B82; font-size: 11px; }\n"
    /* page */
    ".page { padding: 26px 32px 18px 32px; }\n"
    ".page-title { font-size: 24px; font-weight: 800; color: #0F1B2D; }\n"
    ".page-subtitle { color: #64748B; font-size: 13px; }\n"
    ".card { background-color: #FFFFFF; border-radius: 12px; border: 1px solid #E2E8F0;"
    "  padding: 16px 18px; box-shadow: 0 1px 3px rgba(15,27,45,0.07); }\n"
    ".card-title { font-weight: 800; font-size: 14px; color: #0F1B2D; }\n"
    ".muted { color: #64748B; font-size: 12px; }\n"
    ".mono { font-family: 'DejaVu Sans Mono', 'Ubuntu Mono', monospace; font-size: 12px; }\n"
    ".path { color: #334155; }\n"
    /* stat cards */
    ".stat-caption { color: #64748B; font-size: 10px; font-weight: 800; letter-spacing: 1px; }\n"
    ".stat-value { color: #0F1B2D; font-size: 22px; font-weight: 800; }\n"
    ".stat-sub { color: #94A3B8; font-size: 11px; }\n"
    ".stat-icon { color: #2A9D8F; background-color: #E6F4F2; border-radius: 9px;"
    "  min-width: 34px; min-height: 34px; }\n"
    ,
    /* buttons and inputs */
    "button.primary { background-image: none; background-color: #2A9D8F; color: #FFFFFF;"
    "  border: none; border-radius: 8px; padding: 7px 16px; box-shadow: none; text-shadow: none; }\n"
    "button.primary label, button.primary image { color: #FFFFFF; font-weight: 700; }\n"
    "button.primary:hover { background-color: #238A7E; }\n"
    "button.primary:disabled { background-color: #A9D5CF; }\n"
    "button.secondary { background-image: none; background-color: #FFFFFF; color: #1E293B;"
    "  border: 1px solid #CBD5E1; border-radius: 8px; padding: 7px 14px; box-shadow: none;"
    "  text-shadow: none; }\n"
    "button.secondary label { font-weight: 600; }\n"
    "button.secondary:hover { background-color: #F1F5F9; }\n"
    "button.secondary:disabled { color: #94A3B8; }\n"
    "entry { border-radius: 8px; border: 1px solid #CBD5E1; background-color: #FFFFFF;"
    "  padding: 6px 10px; box-shadow: none; }\n"
    "entry:focus { border-color: #2A9D8F; }\n"
    /* tables */
    "treeview.view { color: #1E293B; background-color: #FFFFFF; }\n"
    "treeview.view:selected { background-color: #D7EEEB; color: #0F1B2D; }\n"
    "treeview header button { background-image: none; background-color: #F1F5F9; color: #334155;"
    "  border: none; border-bottom: 1px solid #E2E8F0; border-right: 1px solid #E8EDF3;"
    "  box-shadow: none; padding: 6px 10px; }\n"
    "treeview header button label { font-weight: 700; color: #334155; }\n"
    "scrolledwindow.table-frame { border: 1px solid #E2E8F0; border-radius: 8px; }\n"
    ,
    /* banners */
    ".banner { border-radius: 10px; padding: 11px 14px; }\n"
    ".banner label { font-weight: 600; }\n"
    ".banner-ok { background-color: #E6F4F2; border: 1px solid #B9E0DA; }\n"
    ".banner-ok label, .banner-ok image { color: #1F6F66; }\n"
    ".banner-error { background-color: #FDECEC; border: 1px solid #F5C2C2; }\n"
    ".banner-error label, .banner-error image { color: #9B2C2C; }\n"
    ".banner-info { background-color: #EEF2F7; border: 1px solid #DCE3EC; }\n"
    ".banner-info label, .banner-info image { color: #334155; }\n"
    /* lists */
    "list { background-color: transparent; }\n"
    "row.schema-row { padding: 9px 4px; border-bottom: 1px solid #EEF2F6; }\n"
    "row.error-row { padding: 7px 4px; border-bottom: 1px solid #F5EDED; }\n"
    ".col-index { background-color: #0F1B2D; color: #FFFFFF; border-radius: 6px; font-size: 11px;"
    "  font-weight: 800; min-width: 26px; min-height: 24px; }\n"
    ".col-name { font-weight: 700; color: #0F1B2D; }\n"
    ".line-badge { background-color: #FDECEC; color: #9B2C2C; border-radius: 6px; padding: 2px 8px;"
    "  font-size: 11px; font-weight: 800; }\n"
    ".count-badge { background-color: #EEF2F7; color: #334155; border-radius: 10px; padding: 1px 9px;"
    "  font-size: 11px; font-weight: 800; }\n"
    ,
    /* chips */
    ".chip { border-radius: 14px; padding: 4px 11px; font-size: 12px; font-weight: 600; }\n"
    ".chip-int { background-color: #E6F4F2; color: #1F6F66; }\n"
    ".chip-str { background-color: #ECEEFB; color: #3F4A8A; }\n"
    ".legend-hdr { background-color: #134E4A; color: #5EEAD4; }\n"
    ".legend-sch { background-color: #4A3B12; color: #FCD34D; }\n"
    ".legend-rec0 { background-color: #1E293B; color: #E2E8F0; }\n"
    ".legend-rec1 { background-color: #1E293B; color: #93C5FD; }\n"
    ".legend-insp { background-color: #3B4B66; color: #FFFFFF; }\n"
    /* hex view */
    "textview.hexview, textview.hexview text { background-color: #0F1B2D; color: #CBD5E1; }\n"
    "scrolledwindow.hex-frame { border-radius: 10px; background-color: #0F1B2D; }\n"
    ".insp-head { color: #64748B; font-size: 10px; font-weight: 800; letter-spacing: 1px; }\n"
    ".insp-cell { font-size: 12px; color: #1E293B; }\n"
    /* status bar */
    ".statusbar { background-color: #FFFFFF; border-top: 1px solid #E2E8F0; padding: 8px 32px; }\n"
    ".statusbar label { color: #334155; }\n"
    ".status-ok image, .status-ok label { color: #1F6F66; }\n"
    ".status-error image, .status-error label { color: #9B2C2C; }\n"
    ".status-info image { color: #64748B; }\n",
    NULL
};

static void load_css(void)
{
    GtkCssProvider *provider = gtk_css_provider_new();
    GError *error = NULL;
    char *css = g_strjoinv("", (char **)APP_CSS); /* one string, freed below */
    if (!gtk_css_provider_load_from_data(provider, css, -1, &error)) {
        g_warning("theme CSS error: %s", error->message);
        g_error_free(error);
    }
    g_free(css);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

/* ---------------- small widget helpers ---------------- */

void ui_add_class(GtkWidget *w, const char *cls)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

static void ui_remove_class(GtkWidget *w, const char *cls)
{
    gtk_style_context_remove_class(gtk_widget_get_style_context(w), cls);
}

GtkWidget *ui_label(const char *text, const char *cls, float xalign)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(l), xalign);
    if (cls != NULL)
        ui_add_class(l, cls);
    return l;
}

GtkWidget *ui_button(const char *icon, const char *text, const char *cls)
{
    GtkWidget *b = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);
    if (icon != NULL)
        gtk_box_pack_start(GTK_BOX(box), gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON),
                           FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(text), FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b), box);
    if (cls != NULL)
        ui_add_class(b, cls);
    return b;
}

GtkWidget *ui_page_header(const char *title, const char *subtitle, GtkWidget *actions)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_box_pack_start(GTK_BOX(text), ui_label(title, "page-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(text), ui_label(subtitle, "page-subtitle", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), text, TRUE, TRUE, 0);
    if (actions != NULL) {
        gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);
        gtk_box_pack_end(GTK_BOX(row), actions, FALSE, FALSE, 0);
    }
    gtk_widget_set_margin_bottom(row, 18);
    return row;
}

/* A white rounded card with an optional title row. header_extra_box (may be
 * NULL) receives a box on the right side of the title row for extra widgets. */
GtkWidget *ui_card(const char *title, GtkWidget **header_extra_box)
{
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    ui_add_class(card, "card");
    if (title != NULL) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_box_pack_start(GTK_BOX(row), ui_label(title, "card-title", 0), FALSE, FALSE, 0);
        GtkWidget *extra = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_box_pack_end(GTK_BOX(row), extra, FALSE, FALSE, 0);
        if (header_extra_box != NULL)
            *header_extra_box = extra;
        gtk_box_pack_start(GTK_BOX(card), row, FALSE, FALSE, 0);
    }
    return card;
}

GtkWidget *ui_stat_card(const char *icon, const char *caption, GtkWidget **value, GtkWidget **sub)
{
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    ui_add_class(card, "card");

    GtkWidget *img = gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_LARGE_TOOLBAR);
    ui_add_class(img, "stat-icon");
    gtk_widget_set_valign(img, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(card), img, FALSE, FALSE, 0);

    GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_pack_start(GTK_BOX(col), ui_label(caption, "stat-caption", 0), FALSE, FALSE, 0);
    *value = ui_label("—", "stat-value", 0);
    gtk_label_set_ellipsize(GTK_LABEL(*value), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(col), *value, FALSE, FALSE, 0);
    *sub = ui_label(" ", "stat-sub", 0);
    gtk_box_pack_start(GTK_BOX(col), *sub, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), col, TRUE, TRUE, 0);
    return card;
}

GtkWidget *ui_banner_new(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *icon = gtk_image_new();
    GtkWidget *label = ui_label("", NULL, 0);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_selectable(GTK_LABEL(label), TRUE);
    gtk_widget_set_valign(icon, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(box), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), label, TRUE, TRUE, 0);
    ui_add_class(box, "banner");
    /* remember the children so ui_banner_set can find them */
    g_object_set_data(G_OBJECT(box), "icon", icon);
    g_object_set_data(G_OBJECT(box), "label", label);
    return box;
}

void ui_banner_set(GtkWidget *banner, MsgKind kind, const char *text)
{
    static const char *classes[] = {"banner-info", "banner-ok", "banner-error"};
    static const char *icons[] = {"dialog-information-symbolic", "emblem-ok-symbolic",
                                  "dialog-error-symbolic"};
    for (int i = 0; i < 3; i++)
        ui_remove_class(banner, classes[i]);
    ui_add_class(banner, classes[kind]);
    gtk_image_set_from_icon_name(GTK_IMAGE(g_object_get_data(G_OBJECT(banner), "icon")),
                                 icons[kind], GTK_ICON_SIZE_BUTTON);
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(banner), "label")), text);
}

static void destroy_child(GtkWidget *child, gpointer unused)
{
    (void)unused;
    gtk_widget_destroy(child);
}

void ui_clear_container(GtkWidget *container)
{
    gtk_container_foreach(GTK_CONTAINER(container), destroy_child, NULL);
}

/* "1.2 kB" in the value label and "1234 bytes" in the sub label (real sizes). */
void ui_set_size(GtkWidget *value, GtkWidget *sub, size_t bytes)
{
    char *human = g_format_size((guint64)bytes);
    char exact[64];
    snprintf(exact, sizeof exact, "%zu bytes", bytes);
    gtk_label_set_text(GTK_LABEL(value), bytes < 1000 ? exact : human);
    gtk_label_set_text(GTK_LABEL(sub), exact);
    g_free(human);
}

/* ---------------- data tables (GtkTreeView + GtkListStore) ---------------- */

GtkWidget *ui_table_view(void)
{
    GtkWidget *view = gtk_tree_view_new();
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view), GTK_TREE_VIEW_GRID_LINES_HORIZONTAL);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(view), FALSE);
    return view;
}

/* Remove old columns, create ncols+1 text columns ("#" + data) and return a new
 * store. The caller adds rows, then calls ui_table_attach (filling a store that
 * is not yet attached to the view is much faster). */
GtkListStore *ui_table_store(GtkWidget *view, size_t ncols, char **titles)
{
    GtkTreeView *tv = GTK_TREE_VIEW(view);
    GList *old = gtk_tree_view_get_columns(tv);
    for (GList *l = old; l != NULL; l = l->next)
        gtk_tree_view_remove_column(tv, GTK_TREE_VIEW_COLUMN(l->data));
    g_list_free(old);
    gtk_tree_view_set_model(tv, NULL);

    GType *types = g_new(GType, ncols + 1);
    for (size_t i = 0; i <= ncols; i++)
        types[i] = G_TYPE_STRING;
    GtkListStore *store = gtk_list_store_newv((gint)(ncols + 1), types);
    g_free(types);

    for (size_t i = 0; i <= ncols; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        g_object_set(r, "ypad", 3, "xpad", 8, "single-paragraph-mode", TRUE, NULL);
        char *title = g_utf8_make_valid(i == 0 ? "#" : titles[i - 1], -1);
        GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(title, r, "text", (gint)i, NULL);
        g_free(title);
        gtk_tree_view_column_set_resizable(col, TRUE);
        if (i == 0) {
            g_object_set(r, "foreground", "#94A3B8", "xalign", 1.0, NULL);
        } else {
            /* columns are as wide as their text, up to 360 px (longer text is clipped) */
            gtk_tree_view_column_set_min_width(col, 80);
            gtk_tree_view_column_set_max_width(col, 360);
        }
        gtk_tree_view_append_column(tv, col);
    }
    return store;
}

void ui_table_add_row(GtkListStore *store, size_t number, size_t ncols, char **values)
{
    GtkTreeIter it;
    char num[32];
    snprintf(num, sizeof num, "%zu", number);
    gtk_list_store_append(store, &it);
    gtk_list_store_set(store, &it, 0, num, -1);
    for (size_t c = 0; c < ncols; c++) {
        /* GTK needs valid UTF-8; invalid bytes are shown as U+FFFD. */
        char *safe = g_utf8_make_valid(values[c], -1);
        gtk_list_store_set(store, &it, (gint)(c + 1), safe, -1);
        g_free(safe);
    }
}

void ui_table_attach(GtkWidget *view, GtkListStore *store)
{
    gtk_tree_view_set_model(GTK_TREE_VIEW(view), GTK_TREE_MODEL(store));
    g_object_unref(store); /* the view keeps its own reference */
}

/* Modal file dialog. Returns a g_malloc'd path (g_free it) or NULL if cancelled. */
char *ui_choose_file(App *app, const char *title, GtkFileChooserAction action,
                     const char *filter_name, const char *pattern, const char *suggested)
{
    gboolean save = (action == GTK_FILE_CHOOSER_ACTION_SAVE);
    GtkWidget *dlg = gtk_file_chooser_dialog_new(title, GTK_WINDOW(app->window), action,
                                                 "_Cancel", GTK_RESPONSE_CANCEL,
                                                 save ? "_Save" : "_Open", GTK_RESPONSE_ACCEPT,
                                                 NULL);
    GtkFileChooser *fc = GTK_FILE_CHOOSER(dlg);
    if (pattern != NULL) {
        GtkFileFilter *f = gtk_file_filter_new();
        gtk_file_filter_set_name(f, filter_name);
        gtk_file_filter_add_pattern(f, pattern);
        gtk_file_chooser_add_filter(fc, f);
        GtkFileFilter *all = gtk_file_filter_new();
        gtk_file_filter_set_name(all, "All files");
        gtk_file_filter_add_pattern(all, "*");
        gtk_file_chooser_add_filter(fc, all);
    }
    if (save) {
        gtk_file_chooser_set_do_overwrite_confirmation(fc, TRUE);
        if (suggested != NULL) {
            char *dir = g_path_get_dirname(suggested);
            char *base = g_path_get_basename(suggested);
            gtk_file_chooser_set_current_folder(fc, dir);
            gtk_file_chooser_set_current_name(fc, base);
            g_free(dir);
            g_free(base);
        }
    }
    char *path = NULL;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT)
        path = gtk_file_chooser_get_filename(fc);
    gtk_widget_destroy(dlg);
    return path;
}

/* ---------------- status bar and navigation ---------------- */

void app_status(App *app, MsgKind kind, const char *fmt, ...)
{
    static const char *classes[] = {"status-info", "status-ok", "status-error"};
    static const char *icons[] = {"dialog-information-symbolic", "emblem-ok-symbolic",
                                  "dialog-error-symbolic"};
    va_list args;
    va_start(args, fmt);
    char *text = g_strdup_vprintf(fmt, args);
    va_end(args);

    gtk_label_set_text(GTK_LABEL(app->status_label), text);
    gtk_image_set_from_icon_name(GTK_IMAGE(app->status_icon), icons[kind], GTK_ICON_SIZE_MENU);
    for (int i = 0; i < 3; i++)
        ui_remove_class(app->status_bar, classes[i]);
    ui_add_class(app->status_bar, classes[kind]);
    g_free(text);
}

static const char *PAGE_NAMES[PAGE_COUNT] = {"import", "schema", "convert", "reader", "hex"};

void app_show_page(App *app, int page)
{
    gtk_stack_set_visible_child_name(GTK_STACK(app->stack), PAGE_NAMES[page]);
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (i == page)
            ui_add_class(app->nav[i], "active");
        else
            ui_remove_class(app->nav[i], "active");
    }
}

static void on_nav_clicked(GtkWidget *button, gpointer data)
{
    App *app = data;
    app_show_page(app, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "page")));
}

static GtkWidget *nav_item(App *app, int page, const char *icon, const char *text)
{
    GtkWidget *b = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start(GTK_BOX(box), gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_MENU),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui_label(text, NULL, 0), TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(b), box);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    ui_add_class(b, "nav-item");
    g_object_set_data(G_OBJECT(b), "page", GINT_TO_POINTER(page));
    g_signal_connect(b, "clicked", G_CALLBACK(on_nav_clicked), app);
    app->nav[page] = b;
    return b;
}

static GtkWidget *build_sidebar(App *app)
{
    GtkWidget *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(side, "sidebar");
    gtk_widget_set_size_request(side, 236, -1);

    GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *logo = gtk_label_new("BT");
    ui_add_class(logo, "brand-logo");
    gtk_box_pack_start(GTK_BOX(brand), logo, FALSE, FALSE, 0);
    GtkWidget *names = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_box_pack_start(GTK_BOX(names), ui_label("ByteTable", "brand-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(names), ui_label("CSV → binary tables", "brand-sub", 0), FALSE, FALSE, 0);
    gtk_widget_set_valign(names, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(brand), names, FALSE, FALSE, 0);
    gtk_widget_set_margin_start(brand, 6);
    gtk_box_pack_start(GTK_BOX(side), brand, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(side), ui_label("WORKFLOW", "nav-section", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), nav_item(app, PAGE_IMPORT, "document-open-symbolic", "Import CSV"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), nav_item(app, PAGE_SCHEMA, "view-list-symbolic", "Schema & Validation"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), nav_item(app, PAGE_CONVERT, "emblem-synchronizing-symbolic", "Convert"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), ui_label("INSPECT", "nav-section", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), nav_item(app, PAGE_READER, "x-office-spreadsheet-symbolic", "Binary Reader"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(side), nav_item(app, PAGE_HEX, "utilities-terminal-symbolic", "Hex Viewer"), FALSE, FALSE, 0);

    char foot[96];
    snprintf(foot, sizeof foot, "Engine %s  ·  BTBL v%d\nC17 · POSIX I/O · GTK 3", bt_version(), BTBL_VERSION);
    GtkWidget *f = ui_label(foot, "sidebar-foot", 0);
    gtk_widget_set_margin_start(f, 10);
    gtk_box_pack_end(GTK_BOX(side), f, FALSE, FALSE, 0);
    return side;
}

static void on_destroy(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;
    gtk_main_quit();
}

int main(int argc, char *argv[])
{
    gtk_init(&argc, &argv);
    load_css();

    App *app = g_new0(App, 1); /* zeroed: every pointer NULL, every flag FALSE */

    app->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(app->window), "ByteTable");
    gtk_window_set_default_size(GTK_WINDOW(app->window), 1280, 820);
    ui_add_class(app->window, "bytetable");
    g_signal_connect(app->window, "destroy", G_CALLBACK(on_destroy), NULL);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(app->window), root);
    gtk_box_pack_start(GTK_BOX(root), build_sidebar(app), FALSE, FALSE, 0);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(content, "content");
    gtk_box_pack_start(GTK_BOX(root), content, TRUE, TRUE, 0);

    app->stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(app->stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(app->stack), 120);
    gtk_box_pack_start(GTK_BOX(content), app->stack, TRUE, TRUE, 0);

    /* status bar must exist before pages may report status */
    app->status_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ui_add_class(app->status_bar, "statusbar");
    app->status_icon = gtk_image_new();
    app->status_label = ui_label("", NULL, 0);
    gtk_label_set_ellipsize(GTK_LABEL(app->status_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(app->status_bar), app->status_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(app->status_bar), app->status_label, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(content), app->status_bar, FALSE, FALSE, 0);

    gtk_stack_add_named(GTK_STACK(app->stack), page_import_new(app), PAGE_NAMES[PAGE_IMPORT]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_schema_new(app), PAGE_NAMES[PAGE_SCHEMA]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_convert_new(app), PAGE_NAMES[PAGE_CONVERT]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_reader_new(app), PAGE_NAMES[PAGE_READER]);
    gtk_stack_add_named(GTK_STACK(app->stack), page_hex_new(app), PAGE_NAMES[PAGE_HEX]);

    gtk_widget_show_all(app->window);
    app_show_page(app, PAGE_IMPORT);
    app_status(app, MSG_INFO, "Ready. Open a CSV file to start, or open a .btbl file in the Binary Reader.");

    /* Optional: "bytetable-gui file.csv" or "bytetable-gui file.btbl" opens it directly. */
    if (argc > 1) {
        if (g_str_has_suffix(argv[1], ".btbl")) {
            app_open_binary(app, argv[1]);
            app_show_page(app, PAGE_READER);
        } else {
            app_load_csv(app, argv[1]);
        }
    }
    /* Optional automated walkthrough for testing (see tour.c). */
    const char *tour_dir = g_getenv("BYTETABLE_TOUR");
    if (tour_dir != NULL && app->csv_loaded)
        tour_start(app, tour_dir);

    gtk_main();

    csv_state_free(app);
    bin_state_free(app);
    g_free(app);
    return 0;
}
