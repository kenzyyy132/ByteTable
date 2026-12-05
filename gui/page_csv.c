/* ByteTable GUI — CSV side: Import, Schema & Validation, Convert.
 * Every number shown here comes from the engine or from the real files. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

/* ======================= state ======================= */

void csv_state_free(App *app)
{
    csv_free(&app->csv);
    bt_table_free(&app->table);
    g_free(app->csv_path);
    g_free(app->conv_out_path);
    app->csv_path = NULL;
    app->conv_out_path = NULL;
    app->csv_loaded = FALSE;
    app->table_ready = FALSE;
    app->conv_done = FALSE;
}

/* Forget the last validation result (schema or data changed). */
static void invalidate_table(App *app)
{
    bt_table_free(&app->table);
    app->table_ready = FALSE;
}

/* ======================= Import page ======================= */

static void refresh_import(App *app)
{
    const CsvTable *csv = &app->csv;
    const CsvRow *header = &csv->rows[0];
    size_t ncols = header->count;
    size_t records = csv->row_count - 1;

    gtk_label_set_text(GTK_LABEL(app->imp_path), app->csv_path);
    ui_set_size(app->imp_size, app->imp_size_sub, app->csv_size);

    char buf[64];
    snprintf(buf, sizeof buf, "%zu", records);
    gtk_label_set_text(GTK_LABEL(app->imp_rows), buf);
    snprintf(buf, sizeof buf, "%zu", ncols);
    gtk_label_set_text(GTK_LABEL(app->imp_cols), buf);

    GtkListStore *store = ui_table_store(app->imp_preview, ncols, header->fields);
    char **values = g_new(char *, ncols);
    char empty[] = "";
    size_t shown = records < PREVIEW_MAX_ROWS ? records : PREVIEW_MAX_ROWS;
    for (size_t r = 1; r <= shown; r++) {
        const CsvRow *row = &csv->rows[r];
        /* rows with too few fields are shown padded; validation reports them */
        for (size_t c = 0; c < ncols; c++)
            values[c] = c < row->count ? row->fields[c] : empty;
        ui_table_add_row(store, r, ncols, values);
    }
    g_free(values);
    ui_table_attach(app->imp_preview, store);

    snprintf(buf, sizeof buf, "Showing %zu of %zu records", shown, records);
    gtk_label_set_text(GTK_LABEL(app->imp_note), buf);
}

static void on_open_csv(GtkWidget *button, gpointer data)
{
    (void)button;
    App *app = data;
    char *path = ui_choose_file(app, "Open CSV file", GTK_FILE_CHOOSER_ACTION_OPEN,
                                "CSV files (*.csv)", "*.csv", NULL);
    if (path != NULL) {
        app_load_csv(app, path);
        g_free(path);
    }
}

GtkWidget *page_import_new(App *app)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    ui_add_class(page, "page");

    GtkWidget *open = ui_button("document-open-symbolic", "Open CSV…", "primary");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_csv), app);
    gtk_box_pack_start(GTK_BOX(page),
                       ui_page_header("Import CSV",
                                      "Load a comma-separated file with a header row. The file is only read, never changed.",
                                      open),
                       FALSE, FALSE, 0);

    GtkWidget *path_card = ui_card(NULL, NULL);
    GtkWidget *path_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(path_row),
                       gtk_image_new_from_icon_name("text-x-generic-symbolic", GTK_ICON_SIZE_BUTTON),
                       FALSE, FALSE, 0);
    app->imp_path = ui_label("No file loaded", "mono", 0);
    ui_add_class(app->imp_path, "path");
    gtk_label_set_ellipsize(GTK_LABEL(app->imp_path), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_selectable(GTK_LABEL(app->imp_path), TRUE);
    gtk_box_pack_start(GTK_BOX(path_row), app->imp_path, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(path_card), path_row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), path_card, FALSE, FALSE, 0);

    GtkWidget *stats = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(stats), 14);
    gtk_grid_set_column_homogeneous(GTK_GRID(stats), TRUE);
    GtkWidget *unused;
    gtk_grid_attach(GTK_GRID(stats),
                    ui_stat_card("drive-harddisk-symbolic", "FILE SIZE", &app->imp_size, &app->imp_size_sub),
                    0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(stats),
                    ui_stat_card("view-list-symbolic", "RECORDS", &app->imp_rows, &unused), 1, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(unused), "data rows after the header");
    gtk_grid_attach(GTK_GRID(stats),
                    ui_stat_card("view-grid-symbolic", "COLUMNS", &app->imp_cols, &unused), 2, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(unused), "fields in the header row");
    gtk_box_pack_start(GTK_BOX(page), stats, FALSE, FALSE, 0);

    GtkWidget *extra;
    GtkWidget *preview_card = ui_card("Data preview", &extra);
    app->imp_note = ui_label("", "muted", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->imp_note, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    ui_add_class(scroll, "table-frame");
    app->imp_preview = ui_table_view();
    gtk_container_add(GTK_CONTAINER(scroll), app->imp_preview);
    gtk_box_pack_start(GTK_BOX(preview_card), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(page), preview_card, TRUE, TRUE, 0);
    return page;
}

/* ======================= Schema & Validation page ======================= */

static void set_combos_from_schema(App *app, const BtSchema *s)
{
    for (size_t c = 0; c < app->sch_count && c < s->column_count; c++)
        gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[c]),
                                 s->columns[c].type == BT_TYPE_INT32 ? 0 : 1);
}

/* Build a BtSchema from the CSV header names + the type chosen in each combo. */
static int schema_from_ui(App *app, BtSchema *s, BtError *err)
{
    const CsvRow *header = &app->csv.rows[0];
    bt_schema_init(s);
    for (size_t c = 0; c < app->sch_count; c++) {
        BtType type = gtk_combo_box_get_active(GTK_COMBO_BOX(app->sch_combo[c])) == 0
                          ? BT_TYPE_INT32 : BT_TYPE_STRING;
        const char *name = header->fields[c];
        if (bt_schema_add_column(s, name, strlen(name), type, err) < 0)
            return -1;
    }
    return 0;
}

static void on_schema_changed(GtkComboBox *combo, gpointer data)
{
    (void)combo;
    App *app = data;
    if (app->table_ready || app->errors.total > 0) {
        invalidate_table(app);
        ui_banner_set(app->val_banner, MSG_INFO, "Schema changed. Press Validate to check all records again.");
    }
}

static void show_errors(App *app)
{
    ui_clear_container(app->val_list);
    for (size_t i = 0; i < app->errors.count; i++) {
        const BtError *e = &app->errors.items[i];
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        char badge[32];
        if (e->line > 0)
            snprintf(badge, sizeof badge, "Line %zu", e->line);
        else
            snprintf(badge, sizeof badge, "File");
        GtkWidget *b = ui_label(badge, "line-badge", 0.5);
        gtk_widget_set_valign(b, GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(row), b, FALSE, FALSE, 0);
        char *safe = g_utf8_make_valid(e->message, -1);
        GtkWidget *msg = ui_label(safe, NULL, 0);
        g_free(safe);
        gtk_label_set_line_wrap(GTK_LABEL(msg), TRUE);
        gtk_label_set_selectable(GTK_LABEL(msg), TRUE);
        gtk_box_pack_start(GTK_BOX(row), msg, TRUE, TRUE, 0);
        gtk_list_box_insert(GTK_LIST_BOX(app->val_list), row, -1);
        ui_add_class(gtk_widget_get_parent(row), "error-row");
    }
    char buf[32];
    snprintf(buf, sizeof buf, "%zu", app->errors.total);
    gtk_label_set_text(GTK_LABEL(app->val_count), buf);
    gtk_widget_show_all(app->val_list);
}

/* Validate the loaded CSV with the schema from the UI. Returns TRUE if valid. */
static gboolean app_validate(App *app)
{
    char msg[320]; /* room for a prefix + a full BtError message (256) */
    if (!app->csv_loaded) {
        app_status(app, MSG_ERROR, "Load a CSV file first.");
        return FALSE;
    }
    invalidate_table(app);
    bt_error_list_clear(&app->errors);

    BtSchema schema;
    BtError err;
    if (schema_from_ui(app, &schema, &err) < 0) {
        snprintf(msg, sizeof msg, "Invalid schema: %s", err.message);
        bt_error_list_add(&app->errors, &err);
        show_errors(app);
        ui_banner_set(app->val_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        return FALSE;
    }

    int rc = bt_validate_csv(&app->csv, &schema, &app->table, &app->errors);
    show_errors(app);
    if (rc == 0) {
        app->table_ready = TRUE;
        snprintf(msg, sizeof msg, "All %zu records match the schema (%zu columns). Ready to convert.",
                 app->table.row_count, schema.column_count);
        ui_banner_set(app->val_banner, MSG_OK, msg);
        app_status(app, MSG_OK, "Validation passed: %zu records.", app->table.row_count);
        return TRUE;
    }
    if (app->errors.total > app->errors.count)
        snprintf(msg, sizeof msg, "%zu problems found. The first %zu are listed below.",
                 app->errors.total, app->errors.count);
    else
        snprintf(msg, sizeof msg, "%zu problem(s) found. Fix the CSV or change the column types.",
                 app->errors.total);
    ui_banner_set(app->val_banner, MSG_ERROR, msg);
    app_status(app, MSG_ERROR, "Validation failed: %zu problem(s).", app->errors.total);
    return FALSE;
}

static void on_validate(GtkWidget *b, gpointer data)
{
    (void)b;
    app_validate(data);
}

static void on_suggest(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    BtSchema s;
    BtError err;
    if (!app->csv_loaded) {
        app_status(app, MSG_ERROR, "Load a CSV file first.");
        return;
    }
    if (bt_suggest_schema(&app->csv, &s, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot suggest a schema: %s", err.message);
        return;
    }
    set_combos_from_schema(app, &s);
    app_status(app, MSG_INFO, "Types suggested: int32 where every value is a whole number, else string.");
}

static void rebuild_schema(App *app)
{
    const CsvRow *header = &app->csv.rows[0];
    ui_clear_container(app->sch_list);
    app->sch_count = header->count;

    for (size_t c = 0; c < header->count; c++) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        char idx[24];   /* room for any size_t value */
        snprintf(idx, sizeof idx, "%zu", c + 1);
        GtkWidget *badge = ui_label(idx, "col-index", 0.5);
        gtk_widget_set_valign(badge, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(row), badge, FALSE, FALSE, 0);

        GtkWidget *names = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        char *safe = g_utf8_make_valid(header->fields[c], -1);
        GtkWidget *name = ui_label(safe, "col-name", 0);
        g_free(safe);
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
        gtk_box_pack_start(GTK_BOX(names), name, FALSE, FALSE, 0);
        if (app->csv.row_count > 1 && c < app->csv.rows[1].count) {
            char *sample = g_strdup_printf("e.g. %.40s", app->csv.rows[1].fields[c]);
            char *safe_sample = g_utf8_make_valid(sample, -1);
            gtk_box_pack_start(GTK_BOX(names), ui_label(safe_sample, "muted", 0), FALSE, FALSE, 0);
            g_free(safe_sample);
            g_free(sample);
        }
        gtk_box_pack_start(GTK_BOX(row), names, TRUE, TRUE, 0);

        GtkWidget *combo = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "int32");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "string");
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 1);
        gtk_widget_set_size_request(combo, 120, -1);
        gtk_widget_set_valign(combo, GTK_ALIGN_CENTER);
        g_signal_connect(combo, "changed", G_CALLBACK(on_schema_changed), app);
        app->sch_combo[c] = combo;
        gtk_box_pack_end(GTK_BOX(row), combo, FALSE, FALSE, 0);

        gtk_list_box_insert(GTK_LIST_BOX(app->sch_list), row, -1);
        ui_add_class(gtk_widget_get_parent(row), "schema-row");
    }
    gtk_widget_show_all(app->sch_list);

    bt_error_list_clear(&app->errors);
    show_errors(app);

    BtSchema s;
    BtError err;
    if (bt_suggest_schema(&app->csv, &s, &err) == 0) {
        set_combos_from_schema(app, &s);
        ui_banner_set(app->val_banner, MSG_INFO,
                      "Types were suggested from the data. Check them, then press Validate.");
    } else {
        char msg[300];
        snprintf(msg, sizeof msg, "The header cannot be used as a schema: %s", err.message);
        ui_banner_set(app->val_banner, MSG_ERROR, msg);
    }
}

GtkWidget *page_schema_new(App *app)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    ui_add_class(page, "page");

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *suggest = ui_button("edit-find-symbolic", "Suggest types", "secondary");
    GtkWidget *validate = ui_button("emblem-ok-symbolic", "Validate", "primary");
    g_signal_connect(suggest, "clicked", G_CALLBACK(on_suggest), app);
    g_signal_connect(validate, "clicked", G_CALLBACK(on_validate), app);
    gtk_box_pack_start(GTK_BOX(actions), suggest, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(actions), validate, FALSE, FALSE, 0);
    app->btn_suggest = suggest;
    app->btn_validate = validate;
    gtk_box_pack_start(GTK_BOX(page),
                       ui_page_header("Schema & Validation",
                                      "Column names come from the CSV header. Pick a type for each column, then validate every record.",
                                      actions),
                       FALSE, FALSE, 0);

    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_set_homogeneous(GTK_BOX(cols), TRUE);

    GtkWidget *left = ui_card("Columns", NULL);
    GtkWidget *ls = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(ls), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->sch_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->sch_list), GTK_SELECTION_NONE);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(app->sch_list),
                                 ui_label("Open a CSV file on the Import page first.", "muted", 0.5));
    gtk_container_add(GTK_CONTAINER(ls), app->sch_list);
    gtk_box_pack_start(GTK_BOX(left), ls, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), left, TRUE, TRUE, 0);

    GtkWidget *extra;
    GtkWidget *right = ui_card("Validation results", &extra);
    app->val_count = ui_label("0", "count-badge", 0.5);
    gtk_box_pack_end(GTK_BOX(extra), app->val_count, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(extra), ui_label("problems", "muted", 1), FALSE, FALSE, 0);
    app->val_banner = ui_banner_new();
    ui_banner_set(app->val_banner, MSG_INFO, "No CSV loaded yet.");
    gtk_box_pack_start(GTK_BOX(right), app->val_banner, FALSE, FALSE, 0);
    GtkWidget *rs = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(rs), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->val_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->val_list), GTK_SELECTION_NONE);
    gtk_container_add(GTK_CONTAINER(rs), app->val_list);
    gtk_box_pack_start(GTK_BOX(right), rs, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), right, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(page), cols, TRUE, TRUE, 0);
    return page;
}

/* ======================= Convert page ======================= */

static void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (w < 2 * r)
        r = w / 2;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static void set_rgb(cairo_t *cr, unsigned hex)
{
    cairo_set_source_rgb(cr, ((hex >> 16) & 0xFF) / 255.0, ((hex >> 8) & 0xFF) / 255.0,
                         (hex & 0xFF) / 255.0);
}

/* Bar chart of the REAL sizes measured after the last conversion. */
static gboolean on_chart_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    App *app = data;
    double width = gtk_widget_get_allocated_width(w);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12);

    if (!app->conv_done) {
        set_rgb(cr, 0x94A3B8);
        cairo_move_to(cr, 4, 30);
        cairo_show_text(cr, "Convert a file to compare the real file sizes here.");
        return FALSE;
    }

    const double label_w = 60, right_w = 130, bar_h = 28;
    double avail = width - label_w - right_w;
    if (avail < 50)
        avail = 50;
    double maxv = (double)(app->conv_csv_size > app->conv_bin_size ? app->conv_csv_size : app->conv_bin_size);
    if (maxv <= 0)
        maxv = 1;
    char text[64];

    /* CSV bar */
    double y = 8;
    set_rgb(cr, 0x334155);
    cairo_move_to(cr, 0, y + 19);
    cairo_show_text(cr, "CSV");
    double cw = avail * (double)app->conv_csv_size / maxv;
    set_rgb(cr, 0x94A3B8);
    rounded_rect(cr, label_w, y, cw > 3 ? cw : 3, bar_h, 6);
    cairo_fill(cr);
    set_rgb(cr, 0x334155);
    snprintf(text, sizeof text, "%zu bytes", app->conv_csv_size);
    cairo_move_to(cr, label_w + cw + 10, y + 19);
    cairo_show_text(cr, text);

    /* BTBL bar split into header / schema / records (same colors as the hex viewer) */
    y += bar_h + 16;
    set_rgb(cr, 0x334155);
    cairo_move_to(cr, 0, y + 19);
    cairo_show_text(cr, "BTBL");
    size_t parts[3] = {app->conv_layout.header_size, app->conv_layout.schema_size,
                       app->conv_layout.records_size};
    unsigned colors[3] = {0x1F6F66, 0xD69E2E, 0x2A9D8F};
    const char *names[3] = {"Header", "Schema", "Records"};
    double x = label_w;
    cairo_save(cr);
    rounded_rect(cr, label_w, y, avail * (double)app->conv_bin_size / maxv, bar_h, 6);
    cairo_clip(cr);
    for (int i = 0; i < 3; i++) {
        double pw = avail * (double)parts[i] / maxv;
        if (parts[i] > 0 && pw < 2)
            pw = 2;
        set_rgb(cr, colors[i]);
        cairo_rectangle(cr, x, y, pw, bar_h);
        cairo_fill(cr);
        x += pw;
    }
    cairo_restore(cr);
    set_rgb(cr, 0x334155);
    snprintf(text, sizeof text, "%zu bytes", app->conv_bin_size);
    cairo_move_to(cr, label_w + avail * (double)app->conv_bin_size / maxv + 10, y + 19);
    cairo_show_text(cr, text);

    /* legend */
    y += bar_h + 22;
    x = label_w;
    cairo_set_font_size(cr, 11);
    for (int i = 0; i < 3; i++) {
        set_rgb(cr, colors[i]);
        rounded_rect(cr, x, y, 11, 11, 3);
        cairo_fill(cr);
        set_rgb(cr, 0x475569);
        snprintf(text, sizeof text, "%s %zu B", names[i], parts[i]);
        cairo_move_to(cr, x + 16, y + 10);
        cairo_show_text(cr, text);
        cairo_text_extents_t ext;
        cairo_text_extents(cr, text, &ext);
        x += 16 + ext.x_advance + 22;
    }
    return FALSE;
}

static void reset_convert(App *app)
{
    char *out;
    if (g_str_has_suffix(app->csv_path, ".csv"))
        out = g_strdup_printf("%.*s.btbl", (int)(strlen(app->csv_path) - 4), app->csv_path);
    else
        out = g_strdup_printf("%s.btbl", app->csv_path);
    gtk_entry_set_text(GTK_ENTRY(app->conv_entry), out);
    g_free(out);

    app->conv_done = FALSE;
    GtkWidget *labels[] = {app->conv_csv, app->conv_bin, app->conv_diff, app->conv_shape};
    for (size_t i = 0; i < G_N_ELEMENTS(labels); i++)
        gtk_label_set_text(GTK_LABEL(labels[i]), "—");
    ui_set_size(app->conv_csv, app->conv_csv_sub, app->csv_size);
    gtk_label_set_text(GTK_LABEL(app->conv_bin_sub), " ");
    gtk_label_set_text(GTK_LABEL(app->conv_diff_sub), " ");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    ui_banner_set(app->conv_banner, MSG_INFO,
                  "Choose where to save the .btbl file and press Convert. The CSV is validated first.");
    gtk_widget_queue_draw(app->conv_chart);
}

static void on_browse_output(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    const char *current = gtk_entry_get_text(GTK_ENTRY(app->conv_entry));
    char *path = ui_choose_file(app, "Save binary table", GTK_FILE_CHOOSER_ACTION_SAVE,
                                "ByteTable files (*.btbl)", "*.btbl",
                                current[0] != '\0' ? current : NULL);
    if (path != NULL) {
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), path);
        g_free(path);
    }
}

static void on_convert(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    char msg[512];
    BtError err;

    if (!app->csv_loaded) {
        app_status(app, MSG_ERROR, "Load a CSV file first (Import CSV).");
        return;
    }
    char *out = g_strdup(gtk_entry_get_text(GTK_ENTRY(app->conv_entry)));
    if (out[0] == '\0') {
        g_free(out);
        ui_banner_set(app->conv_banner, MSG_ERROR, "Choose an output file first.");
        return;
    }
    if (g_strcmp0(out, app->csv_path) == 0) {
        g_free(out);
        ui_banner_set(app->conv_banner, MSG_ERROR, "The output file must not be the input CSV.");
        return;
    }
    if (!app->table_ready && !app_validate(app)) {
        g_free(out);
        snprintf(msg, sizeof msg, "Not converted: validation found %zu problem(s). "
                 "See Schema & Validation. No file was written.", app->errors.total);
        ui_banner_set(app->conv_banner, MSG_ERROR, msg);
        return;
    }

    size_t written;
    if (btbl_save(&app->table, out, &written, &err) < 0) {
        snprintf(msg, sizeof msg, "Write failed: %s. Any existing file was left unchanged.", err.message);
        ui_banner_set(app->conv_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        g_free(out);
        return;
    }

    /* Verify: measure the real file and decode it again from disk. */
    size_t disk_size;
    BtTable check;
    BtFileLayout layout;
    if (bt_file_size(out, &disk_size, &err) < 0 || btbl_load(out, &check, &layout, &err) < 0) {
        snprintf(msg, sizeof msg, "File written, but reading it back failed: %s", err.message);
        ui_banner_set(app->conv_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        g_free(out);
        return;
    }
    gboolean same_shape = check.row_count == app->table.row_count &&
                          check.schema.column_count == app->table.schema.column_count;
    bt_table_free(&check);

    app->conv_done = TRUE;
    app->conv_csv_size = app->csv_size;
    app->conv_bin_size = disk_size;
    app->conv_layout = layout;
    g_free(app->conv_out_path);
    app->conv_out_path = out; /* the app now owns the string */

    ui_set_size(app->conv_csv, app->conv_csv_sub, app->csv_size);
    ui_set_size(app->conv_bin, app->conv_bin_sub, disk_size);
    long long diff = (long long)disk_size - (long long)app->csv_size;
    char buf[96];
    snprintf(buf, sizeof buf, "%+lld B", diff);
    gtk_label_set_text(GTK_LABEL(app->conv_diff), buf);
    if (app->csv_size > 0)
        snprintf(buf, sizeof buf, "BTBL is %.1f%% of the CSV size",
                 100.0 * (double)disk_size / (double)app->csv_size);
    else
        snprintf(buf, sizeof buf, "CSV is empty");
    gtk_label_set_text(GTK_LABEL(app->conv_diff_sub), buf);
    snprintf(buf, sizeof buf, "%zu × %zu", app->table.row_count, app->table.schema.column_count);
    gtk_label_set_text(GTK_LABEL(app->conv_shape), buf);

    char *base = g_path_get_basename(out);
    snprintf(msg, sizeof msg,
             "Saved %s (%zu bytes) and verified by reading it back: %zu records%s. "
             "The binary file is %s than the CSV by %lld bytes for this data.",
             base, written, app->table.row_count, same_shape ? "" : " (SHAPE MISMATCH!)",
             diff > 0 ? "larger" : "smaller", diff > 0 ? diff : -diff);
    g_free(base);
    ui_banner_set(app->conv_banner, same_shape ? MSG_OK : MSG_ERROR, msg);
    app_status(app, same_shape ? MSG_OK : MSG_ERROR, "Converted %zu records → %s", app->table.row_count,
               app->conv_out_path);
    gtk_widget_set_sensitive(app->conv_open_btn, TRUE);
    gtk_widget_queue_draw(app->conv_chart);
}

static void on_open_in_reader(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    if (app->conv_out_path != NULL) {
        app_open_binary(app, app->conv_out_path);
        app_show_page(app, PAGE_READER);
    }
}

GtkWidget *page_convert_new(App *app)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    ui_add_class(page, "page");
    gtk_box_pack_start(GTK_BOX(page),
                       ui_page_header("Convert to BTBL",
                                      "Validate, encode every value in little-endian binary, and save safely.",
                                      NULL),
                       FALSE, FALSE, 0);

    GtkWidget *out_card = ui_card("Output file", NULL);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    app->conv_entry = gtk_entry_new();
    ui_add_class(app->conv_entry, "mono");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app->conv_entry), "/path/to/output.btbl");
    gtk_box_pack_start(GTK_BOX(row), app->conv_entry, TRUE, TRUE, 0);
    GtkWidget *browse = ui_button("document-save-as-symbolic", "Browse…", "secondary");
    g_signal_connect(browse, "clicked", G_CALLBACK(on_browse_output), app);
    gtk_box_pack_start(GTK_BOX(row), browse, FALSE, FALSE, 0);
    GtkWidget *convert = ui_button("emblem-synchronizing-symbolic", "Convert", "primary");
    g_signal_connect(convert, "clicked", G_CALLBACK(on_convert), app);
    app->btn_convert = convert;
    gtk_box_pack_start(GTK_BOX(row), convert, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(out_card), row, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(out_card),
                       ui_label("Written to a temporary file, flushed with fsync(), then renamed over the target. "
                                "If anything fails, an existing file is never damaged.", "muted", 0),
                       FALSE, FALSE, 0);
    app->conv_banner = ui_banner_new();
    ui_banner_set(app->conv_banner, MSG_INFO, "Load and validate a CSV file, then convert it here.");
    gtk_box_pack_start(GTK_BOX(out_card), app->conv_banner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), out_card, FALSE, FALSE, 0);

    GtkWidget *stats = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(stats), 14);
    gtk_grid_set_column_homogeneous(GTK_GRID(stats), TRUE);
    GtkWidget *shape_sub;
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("text-x-generic-symbolic", "CSV SIZE", &app->conv_csv, &app->conv_csv_sub), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("drive-harddisk-symbolic", "BTBL SIZE", &app->conv_bin, &app->conv_bin_sub), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("view-sort-ascending-symbolic", "DIFFERENCE", &app->conv_diff, &app->conv_diff_sub), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("view-grid-symbolic", "RECORDS × COLUMNS", &app->conv_shape, &shape_sub), 3, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(shape_sub), "written to the binary file");
    gtk_box_pack_start(GTK_BOX(page), stats, FALSE, FALSE, 0);

    GtkWidget *extra;
    GtkWidget *chart_card = ui_card("Size comparison (measured on disk)", &extra);
    app->conv_open_btn = ui_button("x-office-spreadsheet-symbolic", "Open in Binary Reader", "secondary");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    g_signal_connect(app->conv_open_btn, "clicked", G_CALLBACK(on_open_in_reader), app);
    gtk_box_pack_end(GTK_BOX(extra), app->conv_open_btn, FALSE, FALSE, 0);
    app->conv_chart = gtk_drawing_area_new();
    gtk_widget_set_size_request(app->conv_chart, -1, 130);
    g_signal_connect(app->conv_chart, "draw", G_CALLBACK(on_chart_draw), app);
    gtk_box_pack_start(GTK_BOX(chart_card), app->conv_chart, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(chart_card),
                       ui_label("Binary size depends on the data: an int32 always takes 4 bytes, a string takes "
                                "2 bytes of length plus its text. Small numbers and short strings can make the "
                                "binary file larger than the CSV.", "muted", 0),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), chart_card, FALSE, FALSE, 0);
    return page;
}

/* ======================= loading a CSV ======================= */

void app_load_csv(App *app, const char *path)
{
    uint8_t *data;
    size_t len;
    BtError err;
    CsvTable csv;

    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot open CSV: %s", err.message);
        return;
    }
    int rc = csv_parse((const char *)data, len, &csv, &err);
    free(data); /* malloc'd by bt_read_file; the parser copied every field */
    if (rc < 0) {
        app_status(app, MSG_ERROR, "Cannot load CSV: %s", err.message);
        return; /* the previously loaded file stays loaded */
    }
    if (csv.row_count == 0) {
        csv_free(&csv);
        app_status(app, MSG_ERROR, "Cannot load CSV: the file is empty (no header row).");
        return;
    }

    csv_state_free(app);
    app->csv = csv; /* struct copy: the app now owns the rows */
    app->csv_loaded = TRUE;
    app->csv_path = g_strdup(path);
    app->csv_size = len;

    refresh_import(app);
    rebuild_schema(app);
    reset_convert(app);
    app_status(app, MSG_OK, "Loaded %s: %zu records × %zu columns.", path, app->csv.row_count - 1,
               app->csv.rows[0].count);
}
