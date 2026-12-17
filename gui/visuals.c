/* Small Cairo drawings used by more than one page. The file layout is
 * owned by App. No files are opened or decoded by these drawing callbacks. */
#include "app.h"

static void caption(GtkWidget *w, cairo_t *cr, const char *text, double x, double y,
                    int size, gboolean right, const char *color)
{
    PangoLayout *layout = gtk_widget_create_pango_layout(w, text);
    PangoFontDescription *font = pango_font_description_new();
    pango_font_description_set_absolute_size(font, size * PANGO_SCALE);
    pango_font_description_set_weight(font, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(layout, font);
    int width;
    pango_layout_get_pixel_size(layout, &width, NULL);
    GdkRGBA ink;
    ui_color(w, color, &ink);
    gdk_cairo_set_source_rgba(cr, &ink);
    cairo_move_to(cr, right ? x - width : x, y);
    pango_cairo_show_layout(cr, layout);
    pango_font_description_free(font);
    g_object_unref(layout);
}

/* Each layer labels one region. These are file sections in order, not a
 * scale drawing. The ring and byte map show proportions separately. */
static gboolean draw_layers(GtkWidget *w, cairo_t *cr, gpointer data)
{
    const BtFileLayout *layout = data;
    const char *names[] = {"Header", "Schema", "Records"};
    const char *hints[] = {"BTBL", "Types", "Values"};
    const char *start[] = {"region_header", "region_schema", "region_records"};
    const char *end[] = {"bt_rose", "bt_teal", "bt_violet"};
    size_t bytes[] = {layout->header_size, layout->schema_size, layout->records_size};
    double width = gtk_widget_get_allocated_width(w);
    double h = gtk_widget_get_allocated_height(w);
    double step = MIN((h - 68) / 2, 47);
    for (int i = 0; i < 3; i++) {
        double x = (2 - i) * 12, y = i * step;
        double cw = width - 2 * x;
        GdkRGBA a, b;
        ui_color(w, start[i], &a);
        ui_color(w, end[i], &b);
        cairo_pattern_t *gradient = cairo_pattern_create_linear(x, y, x + cw, y + 40);
        cairo_pattern_add_color_stop_rgb(gradient, 0, a.red, a.green, a.blue);
        cairo_pattern_add_color_stop_rgb(gradient, 1, b.red, b.green, b.blue);
        cairo_set_source_rgba(cr, 0, 0, 0.14, 0.12);
        ui_rounded_rect(cr, x + 1, y - 3, cw - 2, h - y, 16);
        cairo_fill(cr);
        ui_rounded_rect(cr, x, y, cw, h - y, 16);
        cairo_set_source(cr, gradient);
        cairo_fill(cr);
        cairo_pattern_destroy(gradient);
        /* A soft diagonal reflection on each rounded sheet. */
        cairo_save(cr);
        ui_rounded_rect(cr, x, y, cw, h - y, 16);
        cairo_clip(cr);
        cairo_move_to(cr, .54 * width, y);
        cairo_line_to(cr, .82 * width, y);
        cairo_line_to(cr, .82 * width - (h - y), h);
        cairo_line_to(cr, .54 * width - (h - y), h);
        cairo_set_source_rgba(cr, 1, 1, 1, .12);
        cairo_fill(cr);
        cairo_restore(cr);
        char value[48];
        if (layout->file_size)
            g_snprintf(value, sizeof value, "%zu B", bytes[i]);
        else
            g_strlcpy(value, hints[i], sizeof value);
        caption(w, cr, names[i], x + 16, y + 9, 13, FALSE, "bt_ink");
        caption(w, cr, value, width - x - 16, y + 9, 13, TRUE, "bt_ink");
    }
    /* Decorative parallel traces on the front sheet. */
    ui_rounded_rect(cr, 0, 2 * step, width, h - 2 * step, 16);
    cairo_clip(cr);
    for (int i = 0; i < 9; i++) {
        cairo_move_to(cr, 0, h - 9 - i * 3);
        cairo_curve_to(cr, width * .4, h + 34, width * .62, h - 51 - i * 2, width, h - 18 - i * 2);
        cairo_set_source_rgba(cr, 1, 1, 1, .40);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
    }
    return FALSE;
}

GtkWidget *ui_layers(const BtFileLayout *layout)
{
    GtkWidget *w = gtk_drawing_area_new();
    gtk_widget_set_size_request(w, 234, 144);
    g_signal_connect(w, "draw", G_CALLBACK(draw_layers), (gpointer)layout);
    return w;
}

/* Three adjacent arcs with a common scale. Keep small and empty parts
 * honest. The accompanying text labels always give the exact counts. */
static gboolean draw_ring(GtkWidget *w, cairo_t *cr, gpointer data)
{
    const size_t *parts = data;
    const char *colors[] = {"bt_mint", "bt_peach", "bt_lavender"};
    size_t total = parts[0] + parts[1] + parts[2];
    double x = gtk_widget_get_allocated_width(w) / 2.0;
    double y = gtk_widget_get_allocated_height(w) / 2.0;
    double r = MIN(x, y) - 9;
    GdkRGBA color;
    ui_color(w, "bt_raised", &color);
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_set_line_width(cr, 13);
    cairo_arc(cr, x, y, r, 0, 2 * G_PI);
    cairo_stroke(cr);
    double angle = -G_PI / 2;
    for (int i = 0; total && i < 3; i++) {
        double arc = 2 * G_PI * (double)parts[i] / (double)total;
        ui_color(w, colors[i], &color);
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_arc(cr, x, y, r, angle, angle + arc);
        cairo_stroke(cr);
        angle += arc;
    }
    return FALSE;
}

GtkWidget *ui_ring(size_t parts[3], GtkWidget **center)
{
    GtkWidget *overlay = gtk_overlay_new();
    GtkWidget *circle = gtk_drawing_area_new();
    gtk_widget_set_size_request(circle, 106, 106);
    g_signal_connect(circle, "draw", G_CALLBACK(draw_ring), parts);
    gtk_container_add(GTK_CONTAINER(overlay), circle);
    *center = ui_label("—", "ring-value", 0.5);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), *center);
    return overlay;
}
