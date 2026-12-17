/* ByteTable GUI — small reusable widgets.
 * These helpers only build widgets and attach CSS classes; how they look is
 * decided in resources/theme.css. */
#include <stdio.h>
#include <string.h>

#include "app.h"

/* ---------------- CSS classes ---------------- */

void ui_add_class(GtkWidget *w, const char *cls)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

void ui_remove_class(GtkWidget *w, const char *cls)
{
    gtk_style_context_remove_class(gtk_widget_get_style_context(w), cls);
}

void ui_set_class(GtkWidget *w, const char *cls, gboolean on)
{
    if (on)
        ui_add_class(w, cls);
    else
        ui_remove_class(w, cls);
}

/* ---------------- basic widgets ---------------- */

GtkWidget *ui_label(const char *text, const char *cls, float xalign)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(l), xalign);
    if (cls != NULL)
        ui_add_class(l, cls);
    return l;
}

/* Icons are our own SVGs (resources/icons); "-symbolic" icons take the CSS text color. */
GtkWidget *ui_icon(const char *name, int pixels)
{
    GtkWidget *img = gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_BUTTON);
    gtk_image_set_pixel_size(GTK_IMAGE(img), pixels);
    return img;
}

GtkWidget *ui_button(const char *icon, const char *text, const char *cls, const char *tooltip)
{
    GtkWidget *b = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    if (icon != NULL)
        gtk_box_pack_start(GTK_BOX(box), ui_icon(icon, 16), FALSE, FALSE, 0);
    if (text != NULL)
        gtk_box_pack_start(GTK_BOX(box), gtk_label_new(text), FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b), box);
    if (cls != NULL)
        ui_add_class(b, cls);
    if (tooltip != NULL)
        gtk_widget_set_tooltip_text(b, tooltip);
    return b;
}

/* A page = header (title, one-line description, actions on the right) + body. */
GtkWidget *ui_page(const char *title, const char *subtitle, GtkWidget *actions, GtkWidget **body)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    ui_add_class(head, "page-head");
    GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_pack_start(GTK_BOX(text), ui_label(title, "page-title", 0), FALSE, FALSE, 0);
    GtkWidget *sub = ui_label(subtitle, "page-subtitle", 0);
    gtk_label_set_ellipsize(GTK_LABEL(sub), PANGO_ELLIPSIZE_END);
    gtk_widget_set_tooltip_text(sub, subtitle);
    gtk_box_pack_start(GTK_BOX(text), sub, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(head), text, TRUE, TRUE, 0);
    if (actions != NULL) {
        gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);
        gtk_box_pack_end(GTK_BOX(head), actions, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(page), head, FALSE, FALSE, 0);

    *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    ui_add_class(*body, "page-body");
    gtk_box_pack_start(GTK_BOX(page), *body, TRUE, TRUE, 0);
    return page;
}

/* A bordered panel with an optional header row. head_extra (may be NULL)
 * receives a box on the right of the header for extra widgets. */
GtkWidget *ui_panel(const char *title, GtkWidget **head_extra, GtkWidget **body, gboolean padded)
{
    GtkWidget *panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(panel, "panel");
    if (title != NULL) {
        GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        ui_add_class(head, "panel-head");
        GtkWidget *t = ui_label(title, "panel-title", 0);
        gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(head), t, FALSE, FALSE, 0);
        GtkWidget *extra = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_valign(extra, GTK_ALIGN_CENTER);
        gtk_box_pack_end(GTK_BOX(head), extra, FALSE, FALSE, 0);
        if (head_extra != NULL)
            *head_extra = extra;
        gtk_box_pack_start(GTK_BOX(panel), head, FALSE, FALSE, 0);
    }
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    if (padded)
        ui_add_class(b, "panel-body");
    gtk_box_pack_start(GTK_BOX(panel), b, TRUE, TRUE, 0);
    *body = b;
    return panel;
}

/* A bento tile: a rounded surface whose colour comes from cls (theme.css). */
GtkWidget *ui_tile(const char *cls, int spacing)
{
    GtkWidget *t = gtk_box_new(GTK_ORIENTATION_VERTICAL, spacing);
    ui_add_class(t, "tile");
    if (cls != NULL)
        ui_add_class(t, cls);
    return t;
}

/* Grid for tiles: equal columns, the same gap everywhere. */
GtkWidget *ui_bento(void)
{
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g), 14);
    gtk_grid_set_column_spacing(GTK_GRID(g), 14);
    gtk_grid_set_column_homogeneous(GTK_GRID(g), TRUE);
    return g;
}

/* Key / big value / small caption, separated from its neighbour by a hairline. */
GtkWidget *ui_metric(const char *key, GtkWidget **value, GtkWidget **sub)
{
    GtkWidget *m = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    ui_add_class(m, "metric");
    gtk_box_pack_start(GTK_BOX(m), ui_label(key, "kv-key", 0), FALSE, FALSE, 0);
    *value = ui_label("—", "kv-value", 0);
    gtk_label_set_ellipsize(GTK_LABEL(*value), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(m), *value, FALSE, FALSE, 0);
    if (sub != NULL) {
        *sub = ui_label(" ", "kv-sub", 0);
        gtk_label_set_ellipsize(GTK_LABEL(*sub), PANGO_ELLIPSIZE_END);
        gtk_box_pack_start(GTK_BOX(m), *sub, FALSE, FALSE, 0);
    }
    return m;
}

/* ---------------- notices (inline messages) ---------------- */

GtkWidget *ui_notice_new(void)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *icon = ui_icon("bt-info-symbolic", 16);
    GtkWidget *label = ui_label("", NULL, 0);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 90);
    gtk_label_set_selectable(GTK_LABEL(label), TRUE);
    gtk_widget_set_valign(icon, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(box), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), label, TRUE, TRUE, 0);
    ui_add_class(box, "notice");
    /* remember the children so ui_notice_set can find them */
    g_object_set_data(G_OBJECT(box), "icon", icon);
    g_object_set_data(G_OBJECT(box), "label", label);
    return box;
}

void ui_notice_set(GtkWidget *notice, MsgKind kind, const char *text)
{
    static const char *classes[] = {"notice-info", "notice-ok", "notice-error"};
    static const char *icons[] = {"bt-info-symbolic", "bt-check-symbolic", "bt-error-symbolic"};
    for (int i = 0; i < 3; i++)
        ui_set_class(notice, classes[i], i == (int)kind);
    gtk_image_set_from_icon_name(GTK_IMAGE(g_object_get_data(G_OBJECT(notice), "icon")),
                                 icons[kind], GTK_ICON_SIZE_BUTTON);
    char *safe = g_utf8_make_valid(text, -1); /* messages may quote non-UTF-8 file bytes */
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(notice), "label")), safe);
    g_free(safe);
}

/* Centered icon + title + explanation + one action: shown before there is data. */
GtkWidget *ui_empty_state(const char *icon, const char *title, const char *text, GtkWidget *button)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    ui_add_class(box, "empty");
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    GtkWidget *img = ui_icon(icon, 40);
    ui_add_class(img, "empty-icon");
    gtk_widget_set_halign(img, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_bottom(img, 6);
    gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui_label(title, "empty-title", 0.5), FALSE, FALSE, 0);
    GtkWidget *t = ui_label(text, "empty-text", 0.5);
    gtk_label_set_line_wrap(GTK_LABEL(t), TRUE);
    gtk_label_set_justify(GTK_LABEL(t), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(t), 54);
    gtk_box_pack_start(GTK_BOX(box), t, FALSE, FALSE, 0);
    if (button != NULL) {
        gtk_widget_set_halign(button, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_top(button, 10);
        gtk_box_pack_start(GTK_BOX(box), button, FALSE, FALSE, 0);
    }
    return box;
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

/* "130 B" below 1000 bytes, otherwise "2.7 MB" (g_free the result). */
char *ui_size_text(size_t bytes)
{
    if (bytes < 1000)
        return g_strdup_printf("%zu B", bytes);
    return g_format_size((guint64)bytes);
}

/* Short size in the value label, exact byte count in the caption (real sizes). */
void ui_set_size(GtkWidget *value, GtkWidget *sub, size_t bytes)
{
    char *human = ui_size_text(bytes);
    char exact[64];
    snprintf(exact, sizeof exact, "%zu bytes", bytes);
    gtk_label_set_text(GTK_LABEL(value), human);
    if (sub != NULL)
        gtk_label_set_text(GTK_LABEL(sub), exact);
    g_free(human);
}

/* ---------------- colors from theme.css ---------------- */

/* Look up a @define-color token, so code-drawn things use the same palette. */
gboolean ui_color(GtkWidget *w, const char *token, GdkRGBA *out)
{
    if (gtk_style_context_lookup_color(gtk_widget_get_style_context(w), token, out))
        return TRUE;
    gdk_rgba_parse(out, "#A1AEC0"); /* only if the theme failed to load */
    return FALSE;
}

/* The same token as "#RRGGBB" text (for Pango markup). */
void ui_color_hex(GtkWidget *w, const char *token, char out[8])
{
    GdkRGBA c;
    ui_color(w, token, &c);
    snprintf(out, 8, "#%02X%02X%02X", (unsigned)(c.red * 255 + 0.5) & 0xFF,
             (unsigned)(c.green * 255 + 0.5) & 0xFF, (unsigned)(c.blue * 255 + 0.5) & 0xFF);
}

void ui_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (w < 2 * r)
        r = w / 2;
    if (h < 2 * r)
        r = h / 2;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

/* ---------------- BTBL layout bar (header | schema | records) ---------------- */

static gboolean layout_bar_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    const BtFileLayout *l = data;
    double width = gtk_widget_get_allocated_width(w);
    double height = gtk_widget_get_allocated_height(w);
    GdkRGBA c;

    double r = height / 2;
    ui_color(w, "bt_raised", &c);
    gdk_cairo_set_source_rgba(cr, &c);
    ui_rounded_rect(cr, 0, 0, width, height, r);
    cairo_fill(cr);
    if (l->file_size == 0)
        return FALSE; /* no valid BTBL file: empty track */

    size_t parts[3] = {l->header_size, l->schema_size, l->records_size};
    const char *tokens[3] = {"region_header", "region_schema", "region_records"};
    double x = 0;
    cairo_save(cr);
    ui_rounded_rect(cr, 0, 0, width, height, r);
    cairo_clip(cr);
    for (int i = 0; i < 3; i++) {
        double pw = width * (double)parts[i] / (double)l->file_size;
        if (parts[i] > 0 && pw < 3)
            pw = 3; /* keep tiny regions visible */
        ui_color(w, tokens[i], &c);
        gdk_cairo_set_source_rgba(cr, &c);
        cairo_rectangle(cr, x, 0, pw > 2 ? pw - 2 : pw, height); /* 2 px gap between regions */
        cairo_fill(cr);
        x += pw;
    }
    cairo_restore(cr);
    return FALSE;
}

/* The bar reads the layout through the pointer, so it always shows the current file. */
GtkWidget *ui_layout_bar_new(const BtFileLayout *layout)
{
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, -1, 8);
    g_signal_connect(area, "draw", G_CALLBACK(layout_bar_draw), (gpointer)layout);
    gtk_widget_set_tooltip_text(area, "Real proportions of the file: header, schema, records");
    return area;
}

/* Fill a box (or flow box) with "■ Header 12 B" style items for the three regions. */
void ui_layout_legend_set(GtkWidget *box, const BtFileLayout *l)
{
    static const char *names[3] = {"Header", "Schema", "Records"};
    static const char *swatches[3] = {"sw-header", "sw-schema", "sw-records"};
    size_t parts[3] = {l->header_size, l->schema_size, l->records_size};
    ui_clear_container(box);
    if (l->file_size == 0)
        return;
    for (int i = 0; i < 3; i++) {
        GtkWidget *item = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        GtkWidget *sw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        ui_add_class(sw, "swatch");
        ui_add_class(sw, swatches[i]);
        gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(item), sw, FALSE, FALSE, 0);
        char text[64];
        snprintf(text, sizeof text, "%s %zu B", names[i], parts[i]);
        gtk_box_pack_start(GTK_BOX(item), ui_label(text, "legend-text", 0), FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(box), item); /* works for a GtkBox and a GtkFlowBox */
    }
    gtk_widget_show_all(box);
}

/* A legend row with a live value, and a reusable typed column row. */
GtkWidget *ui_key(const char *title, const char *swatch, GtkWidget **value)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    ui_add_class(dot, "swatch");
    ui_add_class(dot, swatch);
    gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(row), dot, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), ui_label(title, "text2", 0), TRUE, TRUE, 0);
    *value = ui_label("—", "key-value", 1);
    gtk_box_pack_end(GTK_BOX(row), *value, FALSE, FALSE, 0);
    return row;
}

GtkWidget *ui_column(const char *name, size_t index, gboolean integer)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui_add_class(row, "column-info");
    char number[16];
    g_snprintf(number, sizeof number, "%02zu", index + 1);
    gtk_box_pack_start(GTK_BOX(row), ui_label(number, "col-pos", 0), FALSE, FALSE, 0);
    char *safe = g_utf8_make_valid(name, -1);
    GtkWidget *title = ui_label(safe, "col-name", 0);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_widget_set_tooltip_text(title, safe);
    g_free(safe);
    gtk_box_pack_start(GTK_BOX(row), title, TRUE, TRUE, 0);
    GtkWidget *type = ui_label(integer ? "int32" : "string", "tag", 0.5);
    ui_add_class(type, integer ? "tag-int" : "tag-str");
    gtk_box_pack_end(GTK_BOX(row), type, FALSE, FALSE, 0);
    return row;
}

/* ---------------- data tables (GtkTreeView + GtkListStore) ---------------- */

GtkWidget *ui_table_view(void)
{
    GtkWidget *view = gtk_tree_view_new();
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view), GTK_TREE_VIEW_GRID_LINES_NONE);
    gtk_tree_view_set_headers_clickable(GTK_TREE_VIEW(view), FALSE);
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

    /* A single extra boolean controls the stripe across an entire row. */
    GType *types = g_new(GType, ncols + 2);
    for (size_t i = 0; i <= ncols; i++)
        types[i] = G_TYPE_STRING;
    types[ncols + 1] = G_TYPE_BOOLEAN;
    GtkListStore *store = gtk_list_store_newv((gint)(ncols + 2), types);
    g_free(types);

    GdkRGBA muted, stripe;
    ui_color(view, "bt_muted", &muted);
    ui_color(view, "bt_text", &stripe);
    stripe.alpha = 0.035;
    for (size_t i = 0; i <= ncols; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        g_object_set(r, "ypad", 9, "xpad", 14, "single-paragraph-mode", TRUE, "cell-background-rgba", &stripe, NULL);
        char *title = g_utf8_make_valid(i == 0 ? "#" : titles[i - 1], -1);
        GtkTreeViewColumn *col = gtk_tree_view_column_new_with_attributes(title, r, "text", (gint)i, NULL);
        gtk_tree_view_column_add_attribute(col, r, "cell-background-set", (gint)ncols + 1);
        /* Plain labels keep underscores in CSV names literal. */
        GtkWidget *label = ui_label(title, NULL, 0);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_widget_set_tooltip_text(label, title);
        gtk_widget_show(label);
        gtk_tree_view_column_set_widget(col, label);
        g_free(title);
        gtk_tree_view_column_set_resizable(col, TRUE);
        if (i == 0) {
            /* row numbers: muted, monospace, right-aligned */
            g_object_set(r, "foreground-rgba", &muted, "family", "monospace", "xalign", 1.0, NULL);
            gtk_tree_view_column_set_min_width(col, 48);
        } else {
            /* columns are as wide as their text, sharing spare width */
            gtk_tree_view_column_set_expand(col, TRUE);
            gtk_tree_view_column_set_min_width(col, 88);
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
    gtk_list_store_set(store, &it, 0, num, (gint)ncols + 1, number % 2 == 0, -1);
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

/* ---------------- file dialogs ---------------- */

/* Modal file dialog. Returns a g_malloc'd path (g_free it) or NULL if cancelled. */
char *ui_choose_file(App *app, const char *title, GtkFileChooserAction action,
                     const char *filter_name, const char *pattern, const char *suggested)
{
    gboolean save = (action == GTK_FILE_CHOOSER_ACTION_SAVE);
    GtkWidget *dlg = gtk_file_chooser_dialog_new(title, GTK_WINDOW(app->window), action,
                                                 "_Cancel", GTK_RESPONSE_CANCEL,
                                                 save ? "_Save" : "_Open", GTK_RESPONSE_ACCEPT,
                                                 NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_ACCEPT);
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
            char *base = g_filename_display_basename(suggested);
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
