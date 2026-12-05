/* Automated GUI walkthrough (GUI smoke test).
 *
 *   BYTETABLE_TOUR=/tmp/tour ./build/bytetable-gui tests/fixtures/students.csv
 *   BYTETABLE_TOUR_SIZE=1024x768 (optional window size)
 *   Run it with GDK_BACKEND=x11: on Wayland a covered window stops repainting.
 *
 * Every step uses the REAL widgets: it presses the real buttons with
 * gtk_button_clicked(), so the real signal handlers and the real engine run.
 * After each step the window content is saved as a PNG file and the status bar text
 * is printed, so the result can be checked without clicking by hand.
 * (File chooser dialogs and drag and drop are not driven; files come from argv.) */
#include <stdio.h>

#include "app.h"

typedef struct {
    App *app;
    char *dir;
    char *csv;
    int step;
} Tour;

static void snapshot(Tour *t, const char *name)
{
    GtkWidget *w = t->app->window;
    int width = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    char *path = g_build_filename(t->dir, name, NULL);
    /* Preferred: the pixels the window really shows (works on X11). */
    GdkPixbuf *pb = gdk_pixbuf_get_from_window(gtk_widget_get_window(w), 0, 0, width, height);
    if (pb != NULL) {
        gdk_pixbuf_save(pb, path, "png", NULL, NULL);
        g_object_unref(pb);
    } else {
        /* Fallback: let GTK draw the window into an image. */
        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
        cairo_t *cr = cairo_create(surface);
        gtk_widget_draw(w, cr);
        cairo_destroy(cr);
        cairo_surface_write_to_png(surface, path);
        cairo_surface_destroy(surface);
    }
    printf("[tour] %-24s %dx%d  status: %s\n", name, width, height,
           gtk_label_get_text(GTK_LABEL(t->app->status_label)));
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
        snapshot(t, "01-import-empty.png");
        app_load_csv(app, t->csv);
        break;
    case 2:
        snapshot(t, "02-import.png");
        app_show_page(app, PAGE_READER);
        break;
    case 3:
        snapshot(t, "03-reader-empty.png");
        app_show_page(app, PAGE_SCHEMA);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    case 4:
        snapshot(t, "04-schema-valid.png");
        /* make column 2 an int32 on purpose: validation must now fail */
        if (app->sch_count > 1)
            gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[1]), 0);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    case 5:
        snapshot(t, "05-schema-errors.png");
        app_show_page(app, PAGE_CONVERT);
        out = g_build_filename(t->dir, "tour-output.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        g_free(out);
        gtk_button_clicked(GTK_BUTTON(app->btn_convert)); /* must refuse: invalid */
        break;
    case 6:
        snapshot(t, "06-convert-refused.png");
        gtk_button_clicked(GTK_BUTTON(app->btn_suggest)); /* restore good types */
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    case 7:
        snapshot(t, "07-convert-ok.png");
        gtk_button_clicked(GTK_BUTTON(app->conv_open_btn));
        break;
    case 8:
        snapshot(t, "08-reader.png");
        app_show_page(app, PAGE_HEX);
        if (app->bin_ok && app->bin.row_count > 1) {
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->hex_spin), 2);
            /* select a byte inside record 2 the same way a click does */
            hex_select_byte(app, hex_record_offset(app, 1) + 7);
        }
        break;
    case 9:
        snapshot(t, "09-hex.png");
        app_open_binary(app, t->csv); /* a CSV is not a BTBL file */
        app_show_page(app, PAGE_READER);
        break;
    case 10:
        snapshot(t, "10-reader-invalid.png");
        app_show_page(app, PAGE_HEX);
        break;
    case 11:
        snapshot(t, "11-hex-invalid.png");
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[1])); /* demo: sales_large.csv */
        break;
    case 12:
        snapshot(t, "12-demo-sales-import.png");
        app_show_page(app, PAGE_CONVERT);
        out = g_build_filename(t->dir, "sales_large.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        g_free(out);
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    case 13:
        snapshot(t, "13-demo-sales-convert.png");
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[2])); /* demo: students_invalid.csv */
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    case 14:
        snapshot(t, "14-demo-invalid.png");
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[4])); /* demo: students_corrupted.btbl */
        break;
    case 15:
        snapshot(t, "15-demo-corrupted.png");
        g_free(t->dir);
        g_free(t->csv);
        g_free(t);
        gtk_widget_destroy(app->window); /* ends gtk_main() */
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

void tour_start(App *app, const char *out_dir, const char *csv_path)
{
    Tour *t = g_new0(Tour, 1);
    t->app = app;
    t->dir = g_strdup(out_dir);
    t->csv = g_strdup(csv_path);
    g_mkdir_with_parents(out_dir, 0755);
    int w, h;
    const char *size = g_getenv("BYTETABLE_TOUR_SIZE");
    if (size != NULL && sscanf(size, "%dx%d", &w, &h) == 2)
        gtk_window_resize(GTK_WINDOW(app->window), w, h);
    g_timeout_add(900, tour_tick, t);
}
