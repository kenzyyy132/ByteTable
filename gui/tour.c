/* Automated GUI walkthrough (GUI smoke test).
 *
 *   BYTETABLE_TOUR=/tmp/tour ./build/bytetable-gui tests/fixtures/students.csv
 *
 * Every step uses the REAL widgets: it presses the real buttons with
 * gtk_button_clicked(), so the real signal handlers and the real engine run.
 * After each step the window is drawn into a PNG file and the status bar text
 * is printed, so the result can be checked without clicking by hand.
 * (The file chooser dialogs are not driven; the CSV comes from argv.) */
#include <stdio.h>

#include "app.h"

typedef struct {
    App *app;
    char *dir;
    int step;
} Tour;

static void snapshot(Tour *t, const char *name)
{
    GtkWidget *w = t->app->window;
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t *cr = cairo_create(surface);
    gtk_widget_draw(w, cr);
    cairo_destroy(cr);
    char *path = g_build_filename(t->dir, name, NULL);
    cairo_surface_write_to_png(surface, path);
    cairo_surface_destroy(surface);
    printf("[tour] %-24s status: %s\n", name, gtk_label_get_text(GTK_LABEL(t->app->status_label)));
    fflush(stdout);
    g_free(path);
}

/* One step per timer tick; the pause lets GTK draw the page before the snapshot. */
static gboolean tour_tick(gpointer data)
{
    Tour *t = data;
    App *app = t->app;
    char *out;

    switch (t->step++) {
    case 0:
        app_show_page(app, PAGE_IMPORT);
        break;
    case 1:
        snapshot(t, "1-import.png");
        app_show_page(app, PAGE_SCHEMA);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    case 2:
        snapshot(t, "2-schema-valid.png");
        /* make column 2 an int32 on purpose: validation must now fail */
        if (app->sch_count > 1)
            gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[1]), 0);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    case 3:
        snapshot(t, "3-schema-errors.png");
        app_show_page(app, PAGE_CONVERT);
        out = g_build_filename(t->dir, "tour-output.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        g_free(out);
        gtk_button_clicked(GTK_BUTTON(app->btn_convert)); /* must refuse: invalid */
        break;
    case 4:
        snapshot(t, "4-convert-refused.png");
        gtk_button_clicked(GTK_BUTTON(app->btn_suggest)); /* restore good types */
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    case 5:
        snapshot(t, "5-convert-ok.png");
        gtk_button_clicked(GTK_BUTTON(app->conv_open_btn));
        break;
    case 6:
        snapshot(t, "6-reader.png");
        app_show_page(app, PAGE_HEX);
        if (app->bin_ok && app->bin.row_count > 1)
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->hex_spin), 2);
        break;
    case 7:
        snapshot(t, "7-hex.png");
        app_open_binary(app, app->csv_path); /* a CSV is not a BTBL file */
        app_show_page(app, PAGE_READER);
        break;
    case 8:
        snapshot(t, "8-reader-invalid.png");
        app_show_page(app, PAGE_HEX);
        break;
    case 9:
        snapshot(t, "9-hex-invalid.png");
        g_free(t->dir);
        g_free(t);
        gtk_widget_destroy(app->window); /* ends gtk_main() */
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

void tour_start(App *app, const char *out_dir)
{
    Tour *t = g_new0(Tour, 1);
    t->app = app;
    t->dir = g_strdup(out_dir);
    g_mkdir_with_parents(out_dir, 0755);
    g_timeout_add(900, tour_tick, t);
}
