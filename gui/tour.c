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
 * Steps 15-30 also print [check] lines (corrupted file, same-file refusal,
 * missing folder, keyboard shortcuts, problem click, non-UTF-8 input, column
 * checks without a usable schema or with a short row, stale conversion results,
 * reader reload after an overwrite, long UTF-8 names in the hex byte info,
 * F5 / Ctrl+Enter from any page, drops reaching the window, a record past the
 * 16 KiB of the hex view, 256 / 257 columns) that the test script counts.
 * (File chooser dialogs and drag and drop are not driven; files come from argv.) */
#include <stdio.h>
#include <string.h>

#include "app.h"

typedef struct {
    App *app;
    char *dir;
    char *csv;
    char *csv_before;   /* contents of the CSV before the same-file attempt */
    gsize csv_before_len;
    int step;
    int failed;         /* number of failed [check] lines */
    int waits;          /* extra ticks spent waiting in the current step */
    double last_upper;  /* hex scroll height at the previous tick */
} Tour;

/* One verifiable fact about the real GUI state, printed as a [check] line. */
static void check(Tour *t, const char *name, gboolean ok, const char *detail)
{
    printf("[check] %-28s %s  %s\n", name, ok ? "PASS" : "FAIL", detail != NULL ? detail : "");
    fflush(stdout);
    if (!ok)
        t->failed++;
}

static const char *banner_text(App *app)
{
    return gtk_label_get_text(GTK_LABEL(g_object_get_data(G_OBJECT(app->conv_banner), "label")));
}

static gboolean press(App *app, guint key, GdkModifierType mods)
{
    return gtk_accel_groups_activate(G_OBJECT(app->window), key, mods);
}

/* Write a small test CSV into the tour folder and return its path (g_free it). */
static char *tour_file(Tour *t, const char *name, const char *text)
{
    char *path = g_build_filename(t->dir, name, NULL);
    g_file_set_contents(path, text, -1, NULL);
    return path;
}

/* Write a CSV with COLUMNS columns (header c1,c2,... and one row of numbers); g_free the path. */
static char *wide_csv(Tour *t, int columns)
{
    GString *text = g_string_new(NULL);
    for (int row = 0; row < 2; row++)
        for (int c = 1; c <= columns; c++)
            g_string_append_printf(text, row == 0 ? "c%d%s" : "%d%s", c, c < columns ? "," : "\n");
    char *name = g_strdup_printf("%d-columns.csv", columns);
    char *path = tour_file(t, name, text->str);
    g_free(name);
    g_string_free(text, TRUE);
    return path;
}

/* Load a CSV and convert it to OUT_NAME in the tour folder with the suggested types. */
static void load_and_convert(Tour *t, const char *csv, const char *out_name)
{
    App *app = t->app;
    char *out = g_build_filename(t->dir, out_name, NULL);
    app_load_csv(app, csv);
    gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
    gtk_button_clicked(GTK_BUTTON(app->btn_convert));
    g_free(out);
}

/* TRUE if no column of the schema editor says "Valid". */
static gboolean no_column_valid(App *app)
{
    for (size_t c = 0; c < app->sch_count; c++)
        if (g_strcmp0(gtk_label_get_text(GTK_LABEL(app->sch_check[c])), "Valid") == 0)
            return FALSE;
    return TRUE;
}

/* TRUE if the Convert page shows no result: nothing to open, no size, no "done" steps. */
static gboolean no_convert_result(App *app)
{
    GtkStyleContext *enc = gtk_widget_get_style_context(app->step_box[STEP_ENCODE]);
    GtkStyleContext *file = gtk_widget_get_style_context(app->step_box[STEP_FILE]);
    return !app->conv_done && app->conv_out_path == NULL && !gtk_widget_get_sensitive(app->conv_open_btn) &&
           g_strcmp0(gtk_label_get_text(GTK_LABEL(app->conv_m_bin)), "—") == 0 &&
           !gtk_style_context_has_class(enc, "done") && !gtk_style_context_has_class(file, "done");
}

static const char *byte_info(App *app)
{
    return gtk_label_get_text(GTK_LABEL(app->hex_byte_info));
}

static const char *visible_page(App *app)
{
    return gtk_stack_get_visible_child_name(GTK_STACK(app->stack));
}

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

/* Last step: report, free the tour state and close the window (ends gtk_main()). */
static gboolean tour_finish(Tour *t)
{
    printf("[tour] checks failed: %d\n", t->failed);
    if (t->failed > 0)
        fprintf(stderr, "GUI checks failed: %d\n", t->failed);
    GtkWidget *window = t->app->window;
    g_free(t->csv_before);
    g_free(t->dir);
    g_free(t->csv);
    g_free(t);
    gtk_widget_destroy(window);
    return G_SOURCE_REMOVE;
}

/* One step per timer tick; the pause lets GTK draw the page before the snapshot. */
/* Find the actual Studio button without exporting a test-only widget pointer. */
static GtkWidget *find_button(GtkWidget *widget, const char *label)
{
    if (GTK_IS_BUTTON(widget) && !g_strcmp0(gtk_button_get_label(GTK_BUTTON(widget)), label))
        return widget;
    if (!GTK_IS_CONTAINER(widget))
        return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(widget));
    GtkWidget *result = NULL;
    for (GList *child = children; child && !result; child = child->next)
        result = find_button(child->data, label);
    g_list_free(children);
    return result;
}

static gboolean tour_tick(gpointer data)
{
    Tour *t = data;
    App *app = t->app;
    char *out;

    Studio *s = &app->studio;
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
        check(t, "corrupted file rejected", !app->bin_ok && strstr(app->bin_error, "truncated") != NULL,
              app->bin_error);
        /* same-file protection: the output path is the loaded CSV itself */
        app_load_csv(app, t->csv);
        g_file_get_contents(t->csv, &t->csv_before, &t->csv_before_len, NULL);
        app_show_page(app, PAGE_CONVERT);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), t->csv);
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    case 16: {
        snapshot(t, "16-same-file-refused.png");
        char *after = NULL;
        gsize after_len = 0;
        g_file_get_contents(t->csv, &after, &after_len, NULL);
        check(t, "same-file convert refused", strstr(banner_text(app), "must not be the input") != NULL,
              banner_text(app));
        check(t, "input CSV unchanged", t->csv_before != NULL && after != NULL && after_len == t->csv_before_len &&
              memcmp(after, t->csv_before, after_len) == 0, NULL);
        g_free(after);
        /* a destination folder that does not exist */
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), "/nonexistent-bytetable-dir/out.btbl");
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    }
    case 17:
        snapshot(t, "17-missing-folder.png");
        check(t, "missing folder reported", strstr(banner_text(app), "Write failed") != NULL &&
              strstr(banner_text(app), "left unchanged") != NULL, banner_text(app));
        check(t, "no file in missing folder", !g_file_test("/nonexistent-bytetable-dir/out.btbl", G_FILE_TEST_EXISTS), NULL);
        /* keyboard shortcuts through the window's real accelerator group */
        press(app, GDK_KEY_5, GDK_CONTROL_MASK);
        check(t, "Ctrl+5 shows Hex", g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(app->stack)), "hex") == 0, NULL);
        press(app, GDK_KEY_4, GDK_CONTROL_MASK);
        check(t, "Ctrl+4 shows Reader", g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(app->stack)), "reader") == 0, NULL);
        press(app, GDK_KEY_1, GDK_CONTROL_MASK);
        check(t, "Ctrl+1 shows Import", g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(app->stack)), "import") == 0, NULL);
        press(app, GDK_KEY_2, GDK_CONTROL_MASK);
        check(t, "Ctrl+2 shows Schema", g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(app->stack)), "schema") == 0, NULL);
        press(app, GDK_KEY_F5, 0);
        check(t, "F5 validates", app->val_state == VAL_OK, NULL);
        press(app, GDK_KEY_3, GDK_CONTROL_MASK);
        check(t, "Ctrl+3 shows Convert", g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(app->stack)), "convert") == 0, NULL);
        out = g_build_filename(t->dir, "shortcut-output.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        press(app, GDK_KEY_Return, GDK_CONTROL_MASK);
        check(t, "Ctrl+Enter converts", app->conv_done && g_file_test(out, G_FILE_TEST_EXISTS), NULL);
        g_free(out);
        break;
    case 18: {
        snapshot(t, "18-shortcuts.png");
        /* clicking a problem moves focus to the type box of its column */
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[2])); /* demo: students_invalid.csv */
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        GtkListBoxRow *row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app->val_list), 0);
        int col = row != NULL ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "column")) : -1;
        if (row != NULL)
            g_signal_emit_by_name(app->val_list, "row-activated", row);
        GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(app->window));
        check(t, "problem click focuses column", col >= 0 && focus != NULL &&
              (focus == app->sch_combo[col] || gtk_widget_is_ancestor(focus, app->sch_combo[col])), NULL);
        break;
    }
    case 19: {
        snapshot(t, "19-problem-jump.png");
        /* a Latin-1 CSV (not UTF-8) with a non-UTF-8 file name and a duplicate
         * header: every text GTK shows must still be valid UTF-8 (no warnings) */
        char *name = g_build_filename(t->dir, "caf\xe9.csv", NULL); /* 0xE9 = Latin-1 e-acute */
        g_file_set_contents(name, "caf\xe9,caf\xe9\n1,2\n", -1, NULL);
        app_load_csv(app, name);
        app_show_page(app, PAGE_SCHEMA);
        g_free(name);
        break;
    }
    case 20: {
        snapshot(t, "20-not-utf8.png");
        const char *verdict = gtk_label_get_text(GTK_LABEL(app->val_text));
        check(t, "Latin-1 header reported", strstr(verdict, "duplicate column name") != NULL, verdict);
        check(t, "labels are valid UTF-8", g_utf8_validate(verdict, -1, NULL) &&
              g_utf8_validate(gtk_label_get_text(GTK_LABEL(app->imp_name)), -1, NULL) &&
              g_utf8_validate(gtk_label_get_text(GTK_LABEL(app->status_label)), -1, NULL), NULL);
        /* a duplicate header: the schema cannot be built, so no value is checked */
        char *path = tour_file(t, "duplicate.csv", "id,id,name\n1,2,x\n");
        app_load_csv(app, path);
        g_free(path);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    }
    case 21: {
        snapshot(t, "21-duplicate-header.png");
        check(t, "no Valid without a schema", app->val_state == VAL_FAIL && no_column_valid(app), NULL);
        /* line 3 has one field: its row is skipped, so column a is not fully checked */
        char *path = tour_file(t, "short-row.csv", "a,b\n1,x\nabc\n3,y\n");
        app_load_csv(app, path);
        g_free(path);
        gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[0]), 0); /* a: int32 */
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    }
    case 22:
        snapshot(t, "22-short-row.png");
        check(t, "no Valid after a short row", app->val_state == VAL_FAIL && no_column_valid(app),
              gtk_label_get_text(GTK_LABEL(app->sch_check[0])));
        /* convert successfully, then change a column type: the result is out of date */
        app_show_page(app, PAGE_CONVERT);
        load_and_convert(t, t->csv, "stale.btbl");
        gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[1]), 0);
        break;
    case 23:
        snapshot(t, "23-schema-changed.png");
        check(t, "schema change clears result", no_convert_result(app), NULL);
        /* convert successfully, then fail a write: the old result must not stay */
        load_and_convert(t, t->csv, "stale.btbl");
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), "/nonexistent-bytetable-dir/out.btbl");
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        break;
    case 24: {
        snapshot(t, "24-write-failed.png");
        check(t, "failed write clears result", no_convert_result(app), banner_text(app));
        /* the reader shows a file; Convert then overwrites that same file */
        char *out = g_build_filename(t->dir, "reloaded.btbl", NULL);
        load_and_convert(t, t->csv, "reloaded.btbl");
        app_open_binary(app, out);
        g_free(out);
        char *path = tour_file(t, "one-row.csv", "a,b\n1,x\n");
        load_and_convert(t, path, "reloaded.btbl");
        g_free(path);
        app_show_page(app, PAGE_READER);
        break;
    }
    case 25: {
        snapshot(t, "25-reader-reloaded.png");
        check(t, "reader shows the new file", app->bin_ok && app->bin.row_count == 1, NULL);
        /* a 41-byte column name (a + 20 Arabic letters of 2 bytes): byte info cut it at 40 bytes */
        GString *csv = g_string_new("a");
        for (int i = 0; i < 20; i++)
            g_string_append(csv, "\xd8\xa8"); /* U+0628 ARABIC LETTER BEH */
        g_string_append(csv, ",b\n1,x\n2,y\n");
        char *path = tour_file(t, "long-name.csv", csv->str);
        g_string_free(csv, TRUE);
        load_and_convert(t, path, "long-name.btbl");
        g_free(path);
        if (app->conv_out_path != NULL)
            app_open_binary(app, app->conv_out_path);
        app_show_page(app, PAGE_HEX);
        hex_select_byte(app, BTBL_HEADER_SIZE + 2 + 5); /* inside the long name in the schema */
        break;
    }
    case 26:
        snapshot(t, "26-hex-long-name.png");
        check(t, "schema byte info is UTF-8", g_utf8_validate(byte_info(app), -1, NULL), NULL);
        if (app->bin_ok)
            hex_select_byte(app, hex_record_offset(app, 0) + 1); /* record 1, long-name column */
        check(t, "record byte info is UTF-8", app->bin_ok && g_utf8_validate(byte_info(app), -1, NULL), NULL);
        /* F5 and Ctrl+Enter from a page that does not hold their button */
        app_load_csv(app, t->csv);
        app_show_page(app, PAGE_IMPORT);
        press(app, GDK_KEY_F5, 0);
        check(t, "F5 works from Import", app->val_state == VAL_OK && g_strcmp0(visible_page(app), "schema") == 0,
              visible_page(app));
        out = g_build_filename(t->dir, "shortcut-anywhere.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        app_show_page(app, PAGE_IMPORT);
        press(app, GDK_KEY_Return, GDK_CONTROL_MASK);
        check(t, "Ctrl+Enter works from Import", app->conv_done && g_file_test(out, G_FILE_TEST_EXISTS) &&
              g_strcmp0(visible_page(app), "convert") == 0, visible_page(app));
        g_free(out);
        break;
    case 27: {
        snapshot(t, "27-shortcuts-anywhere.png");
        /* a text widget is a drop target of its own and would keep a dropped file from the window */
        check(t, "drops reach the window", gtk_drag_dest_get_target_list(app->conv_entry) == NULL &&
              gtk_drag_dest_get_target_list(app->hex_spin) == NULL &&
              gtk_drag_dest_get_target_list(app->hex_view) == NULL, NULL);
        /* 2000 records (about 27 KB): the last one is past the 16 KiB the hex view shows */
        GString *csv = g_string_new("n,s\n");
        for (int i = 1; i <= 2000; i++)
            g_string_append_printf(csv, "%d,row-%d\n", i, i);
        char *path = tour_file(t, "past-16k.csv", csv->str);
        g_string_free(csv, TRUE);
        load_and_convert(t, path, "past-16k.btbl");
        g_free(path);
        if (app->conv_out_path != NULL)
            app_open_binary(app, app->conv_out_path);
        app_show_page(app, PAGE_HEX);
        if (app->bin_ok)
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->hex_spin), (double)app->bin.row_count);
        break;
    }
    case 28: {
        /* GTK measures the 1024 lines of the dump in the background (over a second
         * in a large window) and scrolls when it is done: wait until the scroll
         * height stops changing, at most 5 more ticks */
        GtkAdjustment *adj = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(app->hex_view));
        double upper = gtk_adjustment_get_upper(adj);
        if (upper != t->last_upper && t->waits < 5) {
            t->last_upper = upper;
            t->waits++;
            t->step--; /* run this step again at the next tick */
            break;
        }
        snapshot(t, "28-hex-past-16k.png");
        const char *title = gtk_label_get_text(GTK_LABEL(app->hex_rec_title));
        check(t, "record past 16 KiB explained", app->bin_ok && app->bin.row_count == 2000 &&
              strstr(title, "not shown") != NULL, title);
        double bottom = upper - gtk_adjustment_get_page_size(adj);
        char detail[64];
        snprintf(detail, sizeof detail, "scroll %.0f of %.0f", gtk_adjustment_get_value(adj), bottom);
        check(t, "hex scrolled to the end", bottom > 0 && gtk_adjustment_get_value(adj) >= bottom - 1, detail);
        /* the widest table: 256 columns fill the schema editor's arrays exactly */
        char *path = wide_csv(t, 256);
        app_load_csv(app, path);
        g_free(path);
        app_show_page(app, PAGE_SCHEMA);
        gtk_button_clicked(GTK_BUTTON(app->btn_validate));
        break;
    }
    case 29: {
        snapshot(t, "29-256-columns.png");
        check(t, "256 columns load", app->sch_count == 256 && app->val_state == VAL_OK, NULL);
        char *path = wide_csv(t, 257);
        app_load_csv(app, path);
        g_free(path);
        break;
    }
    case 30: {
        snapshot(t, "30-257-columns.png");
        const char *status = gtk_label_get_text(GTK_LABEL(app->status_label));
        check(t, "257 columns refused", app->sch_count == 256 && strstr(status, "more than 256") != NULL, status);
        char *path = tour_file(t, "class.csv",
            "id,name,grade\n101,Kenzy,95\n-2147483648,\"Kenzy, Amir\",+7\n0,كنزي,0\n2147483647,,100\n");
        app_load_csv(app, path);
        g_free(path);
        path = g_build_filename(t->dir, "class.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), path);
        g_free(path);
        app_show_page(app, PAGE_CONVERT);
        gtk_button_clicked(GTK_BUTTON(s->explain));
        break;
    }
    case 31:
        snapshot(t, "31-source.png");
        check(t, "preview before saving", s->step == SOURCE && !app->conv_done && !s->saved, NULL);
        gtk_button_clicked(GTK_BUTTON(s->next));
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 2);
        break;
    case 32:
        snapshot(t, "32-parsing.png");
        check(t, "quoted comma retained", s->step == PARSE && app->csv.rows[2].count == 3 &&
              !strcmp(app->csv.rows[2].fields[1], "Kenzy, Amir"), NULL);
        gtk_button_clicked(GTK_BUTTON(s->prev));
        check(t, "previous step", s->step == SOURCE, NULL);
        gtk_button_clicked(GTK_BUTTON(s->jump[CHECK_TYPES]));
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 1);
        break;
    case 33:
        snapshot(t, "33-schema.png");
        gtk_button_clicked(GTK_BUTTON(s->next));
        break;
    case 34:
        snapshot(t, "34-integer.png");
        gtk_button_clicked(GTK_BUTTON(s->next));
        check(t, "verified save from lesson", app->conv_done && s->step == ENCODE && s->saved, NULL);
        if (!app->conv_done)
            return tour_finish(t);
        break;
    case 35:
        snapshot(t, "35-binary.png");
        check(t, "101 shown from offset 29", s->offset == 29 && s->length == 4 && s->bits &&
              strstr(gtk_label_get_text(GTK_LABEL(s->bits)), "01100101"), NULL);
        gtk_combo_box_set_active(GTK_COMBO_BOX(s->field), 1);
        break;
    case 36:
        snapshot(t, "36-string.png");
        check(t, "string prefix and bytes", s->offset == 33 && s->length == 7 &&
              !memcmp(s->saved + s->offset, "\005\000Kenzy", 7), NULL);
        gtk_button_clicked(GTK_BUTTON(s->cells[2]));
        check(t, "click byte K", s->bits && strstr(gtk_label_get_text(GTK_LABEL(s->bits)), "01001011"), NULL);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 3);
        check(t, "Arabic bytes", s->length == 10 && s->saved[s->offset] == 8, NULL);
        gtk_combo_box_set_active(GTK_COMBO_BOX(s->field), 0);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 2);
        check(t, "INT32_MIN sign byte", s->length == 4 && s->saved[s->offset + 3] == 128, NULL);
        gtk_combo_box_set_active(GTK_COMBO_BOX(s->field), 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 4);
        check(t, "last record empty string", s->length == 2 && s->offset + 6 == app->conv_bin_size, NULL);
        gtk_button_clicked(GTK_BUTTON(s->next));
        break;
    case 37:
        snapshot(t, "37-layout.png");
        gtk_button_clicked(GTK_BUTTON(s->next));
        break;
    case 38:
        snapshot(t, "38-save.png");
        gtk_button_clicked(GTK_BUTTON(s->next));
        break;
    case 39: {
        snapshot(t, "39-verify.png");
        uint8_t *saved = s->saved;
        gtk_button_clicked(GTK_BUTTON(s->restart));
        gtk_button_clicked(GTK_BUTTON(s->jump[ENCODE]));
        check(t, "restart reuses snapshot", s->step == ENCODE && s->saved == saved, NULL);
        gtk_button_clicked(GTK_BUTTON(s->jump[VERIFY]));
        gtk_button_clicked(GTK_BUTTON(s->next));
        gtk_button_clicked(GTK_BUTTON(s->explain));
        check(t, "repeat without writing", s->step == SOURCE && s->saved == saved, NULL);
        gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[1]), 0);
        check(t, "edit clears lesson", !s->saved && !app->conv_done, NULL);
        gtk_button_clicked(GTK_BUTTON(s->explain));
        gtk_button_clicked(GTK_BUTTON(s->jump[CHECK_TYPES]));
        break;
    }
    case 40:
        snapshot(t, "40-invalid.png");
        check(t, "invalid stops before typing", !app->table_ready && !gtk_widget_get_sensitive(s->next), NULL);
        app_load_csv(app, t->csv);
        check(t, "new input closes lesson", !s->saved &&
              !strcmp(gtk_stack_get_visible_child_name(GTK_STACK(s->stack)), "normal"), NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), t->csv);
        gtk_button_clicked(GTK_BUTTON(s->explain));
        gtk_button_clicked(GTK_BUTTON(s->jump[TYPED]));
        gtk_button_clicked(GTK_BUTTON(s->next));
        check(t, "lesson refuses same file", !s->saved && !app->conv_done &&
              strstr(banner_text(app), "must not be"), NULL);
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[1]));
        gtk_button_clicked(GTK_BUTTON(s->explain));
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 10000);
        check(t, "sales last record", app->table.row_count == 10000 &&
              gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(s->record)) == 10000, NULL);
        /* Follow the second student's name from the on-disk demo into Hex. */
        gtk_button_clicked(GTK_BUTTON(app->demo_btn[0]));
        app_show_page(app, PAGE_CONVERT);
        out = g_build_filename(t->dir, "students-replay.btbl", NULL);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
        g_free(out);
        gtk_button_clicked(GTK_BUTTON(app->btn_convert));
        check(t, "student demo verified", app->conv_done && app->table.row_count == 12, NULL);
        if (!app->conv_done || app->table.row_count < 2 || app->sch_count < 2)
            return tour_finish(t);
        gtk_button_clicked(GTK_BUTTON(s->explain));
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 2);
        gtk_combo_box_set_active(GTK_COMBO_BOX(s->field), 1);
        gtk_button_clicked(GTK_BUTTON(s->jump[ENCODE]));
        break;
    case 41: {
        snapshot(t, "41-student-field.png");
        const char *name = app->csv.rows[2].fields[1];
        size_t n = strlen(name);
        check(t, "CSV name matches disk payload", s->length == n + 2 &&
              s->offset + s->length <= app->conv_bin_size &&
              !memcmp(s->saved + s->offset + 2, name, n), name);
        GtkWidget *inspect = find_button(s->body, "Inspect field in Hex");
        if (inspect)
            gtk_button_clicked(GTK_BUTTON(inspect));
        check(t, "Hex selects field prefix", inspect && !g_strcmp0(visible_page(app), "hex") &&
              app->bin_ok && app->hex_sel == s->offset &&
              app->hex_sel == hex_record_offset(app, 1) + 4, NULL);
        break;
    }
    case 42:
        snapshot(t, "42-student-hex.png");
        return tour_finish(t);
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
